#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace drumdsp
{
class SmashItDSP
{
public:
    struct Parameters
    {
        int resonatorCount = 40;
        double frequencyLowHz = 300.0;
        double frequencyHighHz = 18000.0;
        double resonatorDecaySeconds = 4.0;
        float resonatorDecayMultiplier = 1.0f;
        float resonatorLevelPercent = 100.0f;
        double buildTimeMs = 120.0;
        double noiseDecaySeconds = 3.2;
        double overallDecaySeconds = 4.0;
        float decayShapePercent = 65.0f;
        double lowPassStartHz = 2000.0;
        double lowPassPeakHz = 16000.0;
        double lowPassEndHz = 3500.0;
        float shimmerPercent = 20.0f;
        float impactPercent = 60.0f;
        float velocitySensitivityPercent = 100.0f;
        float randomnessPercent = 100.0f;
        int noiseSeed = 1337;
        float driveDb = 2.0f;
        float outputPercent = 80.0f;
        int triggerPitch = 49;
        int homePitch = 49;
        bool respondToAllPitches = false;
    };

    void prepare(double sampleRate, float outputPercent)
    {
        currentSampleRate = sampleRate;
        voices = {};
        outputGain.reset(sampleRate, 0.02);
        outputGain.setCurrentAndTargetValue(outputPercent * 0.01f);
    }

    void reset() noexcept { voices = {}; }

    void process(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi,
                 const Parameters& parameters, bool stopRequested = false)
    {
        buffer.clear();
        if (stopRequested)
            reset();
        outputGain.setTargetValue(parameters.outputPercent * 0.01f);
        const auto triggerPitch = parameters.triggerPitch;
        int renderedThrough = 0;
        for (const auto metadata : midi)
        {
            const auto eventPosition = juce::jlimit(
                renderedThrough, buffer.getNumSamples(), metadata.samplePosition);
            render(buffer, renderedThrough, eventPosition, parameters);
            const auto message = metadata.getMessage();
            if (message.isAllSoundOff())
                reset();
            else if (message.isNoteOn() && message.getFloatVelocity() > 0.0f
                     && (parameters.respondToAllPitches
                         || message.getNoteNumber() == triggerPitch))
                noteOn(message, parameters);
            renderedThrough = eventPosition;
        }
        render(buffer, renderedThrough, buffer.getNumSamples(), parameters);
        midi.clear();
    }

private:
    struct Resonator
    {
        float coefficient = 0.0f;
        float radiusSquared = 0.0f;
        float excitationGain = 0.0f;
        float output1 = 0.0f;
        float output2 = 0.0f;
        float weight = 0.0f;
    };

    struct Voice
    {
        std::array<Resonator, 64> resonators {};
        double ageSeconds = 0.0;
        float velocity = 0.0f;
        float hitStrength = 0.0f;
        float decayShape = 0.0f;
        float randomness = 1.0f;
        float lowPassState = 0.0f;
        float shimmerLowPassState = 0.0f;
        juce::uint32 randomState = 0x6d2b79f5u;
        double lifetimeSeconds = 0.0;
        int note = -1;
        int channel = 1;
        int resonatorCount = 0;
        bool active = false;
    };

    static constexpr size_t maxVoices = 8;
    static constexpr size_t maxModes = 64;
    static constexpr double pi = 3.14159265358979323846;
    static constexpr double envelopeSilenceDb = 60.0;

    static float nextRandomUnit(Voice& voice) noexcept
    {
        auto value = voice.randomState;
        value ^= value << 13;
        value ^= value >> 17;
        value ^= value << 5;
        voice.randomState = value;
        return static_cast<float>(value & 0x00ffffffu) / 16777216.0f;
    }

    static float nextRandomBipolar(Voice& voice) noexcept
    {
        return nextRandomUnit(voice) * 2.0f - 1.0f;
    }

    static float exponentialEnvelope(double age, double duration)
    {
        return static_cast<float>(std::exp(
            -envelopeSilenceDb * std::log(10.0) * age / (20.0 * duration)));
    }

    void noteOn(const juce::MidiMessage& message, const Parameters& parameters)
    {
        Voice* voice = nullptr;
        for (auto& candidate : voices)
            if (candidate.active && candidate.note == message.getNoteNumber()
                && candidate.channel == message.getChannel())
            {
                voice = &candidate;
                break;
            }
        if (voice == nullptr)
            for (auto& candidate : voices)
                if (!candidate.active)
                {
                    voice = &candidate;
                    break;
                }
        if (voice == nullptr)
            voice = &*std::min_element(voices.begin(), voices.end(),
                [](const Voice& first, const Voice& second)
                {
                    return first.ageSeconds > second.ageSeconds;
                });

        *voice = Voice {};
        voice->note = message.getNoteNumber();
        voice->channel = message.getChannel();
        voice->velocity = message.getFloatVelocity();
        voice->active = true;
        voice->randomState =
            static_cast<juce::uint32>(parameters.noiseSeed) ^ 0x6d2b79f5u;
        const auto midiPitchRatio = std::exp2(
            (message.getNoteNumber() - parameters.homePitch) / 12.0);
        const auto requestedCount = parameters.resonatorCount;
        const auto count = juce::jlimit(8, static_cast<int>(maxModes), requestedCount);
        const auto maxFrequency = currentSampleRate * 0.45;
        const auto low = juce::jlimit(20.0, maxFrequency * 0.9,
            parameters.frequencyLowHz * midiPitchRatio);
        const auto high = juce::jlimit(low + 1.0, maxFrequency,
            parameters.frequencyHighHz * midiPitchRatio);
        const auto randomness = parameters.randomnessPercent * 0.01;
        voice->resonatorCount = count;
        voice->randomness = static_cast<float>(randomness);
        for (int mode = 0; mode < count; ++mode)
        {
            auto& resonator = voice->resonators[static_cast<size_t>(mode)];
            const auto regularPosition = (static_cast<double>(mode) + 0.5) / count;
            const auto frequencyPosition = regularPosition
                + (nextRandomUnit(*voice) - regularPosition) * randomness;
            const auto frequency = juce::jlimit(
                20.0, currentSampleRate * 0.45,
                low * std::exp(std::log(high / low) * frequencyPosition));
            const auto modeDecay = parameters.resonatorDecaySeconds
                * parameters.resonatorDecayMultiplier
                * std::pow(low / frequency, 0.28)
                * (1.0 + (nextRandomUnit(*voice) * 0.4 - 0.2) * randomness);
            const auto radius = std::exp(-1.0 / (modeDecay * currentSampleRate));
            const auto omega = 2.0 * pi * frequency / currentSampleRate;
            resonator.coefficient =
                static_cast<float>(2.0 * radius * std::cos(omega));
            resonator.radiusSquared = static_cast<float>(radius * radius);
            resonator.excitationGain = static_cast<float>(
                0.2 * std::sqrt(1.0 - radius * radius));
            resonator.weight = static_cast<float>(
                1.0 + (nextRandomUnit(*voice) * 0.7 - 0.35) * randomness);
        }

        const auto sensitivity = parameters.velocitySensitivityPercent * 0.01;
        const auto velocityCurveExponent = 1.0 + (1.0 - sensitivity) * 2.0;
        voice->hitStrength = static_cast<float>(
            std::pow(static_cast<double>(voice->velocity), velocityCurveExponent));
        voice->lifetimeSeconds = parameters.overallDecaySeconds;
        voice->decayShape = parameters.decayShapePercent * 0.05f;
    }

    void render(juce::AudioBuffer<float>& buffer, int firstSample, int endSample,
                const Parameters& parameters)
    {
        const auto buildTime = parameters.buildTimeMs * 0.001;
        const auto noiseDecay = parameters.noiseDecaySeconds;
        const auto lowPassStart = parameters.lowPassStartHz;
        const auto lowPassPeak = parameters.lowPassPeakHz;
        const auto lowPassEnd = parameters.lowPassEndHz;
        const auto shimmer = parameters.shimmerPercent * 0.01f;
        const auto impact = parameters.impactPercent * 0.01f;
        const auto resonatorLevel = parameters.resonatorLevelPercent * 0.01f;
        const auto driveGain = juce::Decibels::decibelsToGain(parameters.driveDb);

        for (int sample = firstSample; sample < endSample; ++sample)
        {
            float mixed = 0.0f;
            for (auto& voice : voices)
            {
                if (!voice.active)
                    continue;

                const auto age = voice.ageSeconds;
                const auto hitStrength = static_cast<double>(voice.hitStrength);
                const auto strikeDecay = noiseDecay * (0.25 + 0.75 * hitStrength);
                const auto buildProgress = buildTime > 0.0
                    ? juce::jlimit(0.0, 1.0, age / buildTime) : 1.0;
                const auto easedBuild = buildProgress * buildProgress
                    * (3.0 - 2.0 * buildProgress);
                const auto velocityPeak = lowPassStart
                    + (lowPassPeak - lowPassStart) * hitStrength;
                const auto fallingCutoff = lowPassEnd
                    + (velocityPeak - lowPassEnd)
                        * std::exp(-3.0 * juce::jmax(0.0, age - buildTime)
                                   / strikeDecay);
                const auto cutoff = lowPassStart
                    + (fallingCutoff - lowPassStart) * easedBuild;
                const auto safeCutoff = juce::jlimit(
                    20.0, currentSampleRate * 0.45, cutoff);
                const auto lowPassCoefficient = static_cast<float>(
                    std::exp(-2.0 * pi * safeCutoff / currentSampleRate));
                // The seed drives both the repeatable base noise and the
                // optional noise variation, keeping each setting deterministic.
                const auto randomness = juce::jlimit(0.0f, 1.0f, voice.randomness);
                const auto repeatableGain = std::sqrt(1.0f - randomness);
                const auto randomGain = std::sqrt(randomness);
                const auto repeatableNoise = nextRandomBipolar(voice);
                const auto randomNoise = nextRandomBipolar(voice);
                const auto whiteNoise =
                    repeatableNoise * repeatableGain + randomNoise * randomGain;
                voice.lowPassState = (1.0f - lowPassCoefficient) * whiteNoise
                    + lowPassCoefficient * voice.lowPassState;
                const auto filteredDriver =
                    voice.lowPassState * exponentialEnvelope(age, strikeDecay);

                const auto shimmerCutoff = juce::jlimit(
                    20.0, currentSampleRate * 0.45,
                    10000.0 + (2000.0 - 10000.0)
                        * juce::jlimit(0.0, 1.0, age / strikeDecay));
                const auto shimmerCoefficient = static_cast<float>(
                    std::exp(-2.0 * pi * shimmerCutoff / currentSampleRate));
                voice.shimmerLowPassState =
                    (1.0f - shimmerCoefficient) * whiteNoise
                    + shimmerCoefficient * voice.shimmerLowPassState;
                const auto highNoise = whiteNoise - voice.shimmerLowPassState;
                const auto shimmerEnvelope =
                    exponentialEnvelope(age, strikeDecay * 0.6);
                constexpr double impulseTime = 0.0015;
                const auto impactEnvelope = age < impulseTime
                    ? std::exp(-6.90775527898 * age / impulseTime) : 0.0;
                const auto directImpact = static_cast<float>(impactEnvelope)
                    * impact * static_cast<float>(hitStrength)
                    * (1.0f - voice.randomness
                       + nextRandomBipolar(voice) * voice.randomness);
                const auto excitation = filteredDriver
                    + highNoise * shimmer * shimmerEnvelope + directImpact;
                float resonatorOutput = 0.0f;
                for (int mode = 0; mode < voice.resonatorCount; ++mode)
                {
                    auto& resonator = voice.resonators[static_cast<size_t>(mode)];
                    const auto output = resonator.coefficient * resonator.output1
                        - resonator.radiusSquared * resonator.output2
                        + excitation * resonator.excitationGain;
                    resonator.output2 = resonator.output1;
                    resonator.output1 = output;
                    resonatorOutput += output * resonator.weight;
                }
                const auto resonatorScale = 4.0f
                    / std::sqrt(static_cast<float>(
                        juce::jmax(1, voice.resonatorCount)));
                const auto directNoise = filteredDriver * 0.35f;
                const auto resonatorSource = resonatorOutput * resonatorScale
                    * resonatorLevel + directNoise + directImpact;

                const auto decayProgress = juce::jlimit(
                    0.0, 1.0, age / voice.lifetimeSeconds);
                const auto exponentialSlope = static_cast<double>(voice.decayShape);
                const auto decayEnvelope = exponentialSlope < 0.001
                    ? 1.0 - decayProgress
                    : (std::exp(-exponentialSlope * decayProgress)
                       - std::exp(-exponentialSlope))
                        / (1.0 - std::exp(-exponentialSlope));
                // The noise driver and direct impact can both be non-zero on
                // the first sample. Fade the complete voice in over 1 ms to
                // prevent that abrupt start from sounding like a click.
                const auto attack = 0.5 - 0.5
                    * std::cos(pi * juce::jlimit(0.0, 1.0, age / 0.001));
                mixed += resonatorSource * static_cast<float>(attack)
                    * static_cast<float>(hitStrength * decayEnvelope);
                voice.ageSeconds += 1.0 / currentSampleRate;
                if (voice.ageSeconds >= voice.lifetimeSeconds)
                    voice.active = false;
            }

            if (parameters.driveDb > 0.001f)
                mixed = std::tanh(mixed * driveGain);
            const auto output = mixed * outputGain.getNextValue();
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                buffer.setSample(channel, sample, output);
        }
    }

    std::array<Voice, maxVoices> voices {};
    juce::SmoothedValue<float> outputGain;
    double currentSampleRate = 44100.0;
};
}
