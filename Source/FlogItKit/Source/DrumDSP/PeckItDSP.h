#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace drumdsp
{
class PeckItDSP
{
public:
    struct Parameters
    {
        float bodyLevelPercent = 32.0f;
        double bodyPitchHz = 72.8;
        double pitchDropSemitones = 36.1;
        double pitchDropTimeMs = 8.3;
        double bodyAttackMs = 0.06;
        double bodyDecayMs = 20.6;
        float upperModeLevelPercent = 35.0f;
        float noiseLevelPercent = 10.0f;
        double noiseAttackMs = 0.15;
        double noiseDecayMs = 65.0;
        float noiseSustainPercent = 0.5f;
        double noiseSustainTimeMs = 3.7;
        double noiseReleaseMs = 9.8;
        double filterOneFrequencyHz = 1131.0;
        double filterOneQ = 6.53;
        double filterTwoFrequencyHz = 1501.0;
        double filterTwoQ = 2.93;
        double noiseLowPassHz = 1685.0;
        float impactSensitivityPercent = 100.0f;
        float driveDb = 18.3f;
        float outputPercent = 80.0f;
        double masterPitchSemitones = 5.1;
        int triggerPitch = 38;
        int homePitch = 38;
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
                 const Parameters& parameters)
    {
        buffer.clear();
        outputGain.setTargetValue(parameters.outputPercent * 0.01f);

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
                         || message.getNoteNumber() == parameters.triggerPitch))
                noteOn(message, parameters.homePitch);
            renderedThrough = eventPosition;
        }
        render(buffer, renderedThrough, buffer.getNumSamples(), parameters);
        midi.clear();
    }

private:
    struct BiquadState
    {
        float input1 = 0.0f;
        float input2 = 0.0f;
        float output1 = 0.0f;
        float output2 = 0.0f;
    };

    struct BiquadCoefficients
    {
        float b0 = 0.0f;
        float b1 = 0.0f;
        float b2 = 0.0f;
        float a1 = 0.0f;
        float a2 = 0.0f;
    };

    struct Voice
    {
        std::array<BiquadState, 3> noiseFilterStates {};
        double ageSeconds = 0.0;
        std::array<double, 2> bodyPhases {};
        float velocity = 0.0f;
        double pitchRatio = 1.0;
        int note = -1;
        int channel = 1;
        bool active = false;
    };

    static constexpr size_t maxVoices = 16;
    static constexpr double pi = 3.14159265358979323846;
    static constexpr double envelopeSilenceDb = 60.0;

    static float noiseEnvelope(double age, double attack, double decay,
                               double sustain, double sustainTime, double release)
    {
        if (age < attack)
            return static_cast<float>(age / attack);
        const auto decayAge = age - attack;
        if (decayAge < decay)
        {
            const auto decayProgress = decayAge / decay;
            return static_cast<float>(sustain + (1.0 - sustain)
                * std::exp(-envelopeSilenceDb * std::log(10.0) / 20.0
                           * decayProgress));
        }
        const auto releaseStart = attack + decay + sustainTime;
        if (age < releaseStart)
            return static_cast<float>(sustain);
        const auto releaseCoefficient =
            envelopeSilenceDb * std::log(10.0) / (20.0 * release);
        return static_cast<float>(
            sustain * std::exp(-releaseCoefficient * (age - releaseStart)));
    }

    static BiquadCoefficients makeLowPass(double frequency, double sampleRate, double q)
    {
        const auto centre = juce::jlimit(20.0, sampleRate * 0.45, frequency);
        const auto omega = 2.0 * pi * centre / sampleRate;
        const auto alpha = std::sin(omega) / (2.0 * q);
        const auto cosine = std::cos(omega);
        const auto inverseA0 = 1.0 / (1.0 + alpha);
        return {
            static_cast<float>((1.0 - cosine) * 0.5 * inverseA0),
            static_cast<float>((1.0 - cosine) * inverseA0),
            static_cast<float>((1.0 - cosine) * 0.5 * inverseA0),
            static_cast<float>(-2.0 * cosine * inverseA0),
            static_cast<float>((1.0 - alpha) * inverseA0)
        };
    }

    static BiquadCoefficients makeNotch(double frequency, double sampleRate, double q)
    {
        const auto centre = juce::jlimit(20.0, sampleRate * 0.45, frequency);
        const auto omega = 2.0 * pi * centre / sampleRate;
        const auto alpha = std::sin(omega) / (2.0 * q);
        const auto inverseA0 = 1.0 / (1.0 + alpha);
        const auto b1 = static_cast<float>(-2.0 * std::cos(omega) * inverseA0);
        return {
            static_cast<float>(inverseA0), b1, static_cast<float>(inverseA0),
            b1, static_cast<float>((1.0 - alpha) * inverseA0)
        };
    }

    static float processBiquad(float input, const BiquadCoefficients& coefficients,
                               BiquadState& state)
    {
        const auto output = coefficients.b0 * input
            + coefficients.b1 * state.input1 + coefficients.b2 * state.input2
            - coefficients.a1 * state.output1 - coefficients.a2 * state.output2;
        state.input2 = state.input1;
        state.input1 = input;
        state.output2 = state.output1;
        state.output1 = output;
        return output;
    }

    void noteOn(const juce::MidiMessage& message, int homePitch)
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
        voice->pitchRatio = std::exp2(
            (message.getNoteNumber() - homePitch) / 12.0);
        voice->active = true;
    }

    void render(juce::AudioBuffer<float>& buffer, int firstSample, int endSample,
                const Parameters& parameters)
    {
        const auto bodyLevel = parameters.bodyLevelPercent * 0.01f;
        const auto pitchDropRatio = std::exp2(parameters.pitchDropSemitones / 12.0);
        const auto pitchDropTime = parameters.pitchDropTimeMs * 0.001;
        const auto bodyAttack = parameters.bodyAttackMs * 0.001;
        const auto bodyDecay = parameters.bodyDecayMs * 0.001;
        const auto upperModeLevel = parameters.upperModeLevelPercent * 0.01f;
        const auto noiseLevel = parameters.noiseLevelPercent * 0.01f;
        const auto noiseAttack = parameters.noiseAttackMs * 0.001;
        const auto noiseDecay = parameters.noiseDecayMs * 0.001;
        const auto noiseSustain = parameters.noiseSustainPercent * 0.01;
        const auto noiseSustainTime = parameters.noiseSustainTimeMs * 0.001;
        const auto noiseRelease = parameters.noiseReleaseMs * 0.001;
        const auto impactSensitivity = parameters.impactSensitivityPercent * 0.01;
        const auto driveGain = juce::Decibels::decibelsToGain(parameters.driveDb);
        const auto masterPitchRatio = std::exp2(
            parameters.masterPitchSemitones / 12.0);
        const auto bodyDecayCoefficient = envelopeSilenceDb * std::log(10.0)
            / (20.0 * bodyDecay);
        std::array<BiquadCoefficients, maxVoices> lowPassCoefficients {};
        std::array<std::array<BiquadCoefficients, 2>, maxVoices> notchCoefficients {};

        for (size_t voiceIndex = 0; voiceIndex < voices.size(); ++voiceIndex)
        {
            const auto& voice = voices[voiceIndex];
            if (!voice.active)
                continue;
            const auto impact = impactSensitivity
                * juce::jlimit(0.0, 1.0, static_cast<double>(voice.velocity));
            const auto cutoff = parameters.noiseLowPassHz
                + (currentSampleRate * 0.45 - parameters.noiseLowPassHz) * impact;
            lowPassCoefficients[voiceIndex] =
                makeLowPass(cutoff, currentSampleRate, 0.707);
            const auto notchShift = std::exp2(6.0 * impact / 12.0);
            const auto notchQScale = 1.0 + 0.75 * impact;
            notchCoefficients[voiceIndex] = {
                makeNotch(parameters.filterOneFrequencyHz * masterPitchRatio
                              * voice.pitchRatio * notchShift,
                          currentSampleRate, parameters.filterOneQ / notchQScale),
                makeNotch(parameters.filterTwoFrequencyHz * masterPitchRatio
                              * voice.pitchRatio * notchShift,
                          currentSampleRate, parameters.filterTwoQ / notchQScale)
            };
        }

        for (int sample = firstSample; sample < endSample; ++sample)
        {
            float mixed = 0.0f;
            for (size_t voiceIndex = 0; voiceIndex < voices.size(); ++voiceIndex)
            {
                auto& voice = voices[voiceIndex];
                if (!voice.active)
                    continue;

                const auto age = voice.ageSeconds;
                const auto bodyAttackProgress = juce::jlimit(0.0, 1.0, age / bodyAttack);
                const auto bodyAttackEnvelope = static_cast<float>(
                    0.5 - 0.5 * std::cos(pi * bodyAttackProgress));
                const auto bodyEnvelope = static_cast<float>(
                    std::exp(-bodyDecayCoefficient * age));
                const auto pitchProgress = juce::jlimit(0.0, 1.0, age / pitchDropTime);
                const auto pitchMultiplier = pitchDropRatio
                    * std::exp(-std::log(pitchDropRatio) * pitchProgress);
                const auto frequency = juce::jlimit(
                    20.0, currentSampleRate * 0.45,
                    parameters.bodyPitchHz * masterPitchRatio
                        * voice.pitchRatio * pitchMultiplier);
                const auto upperFrequency = juce::jmin(
                    frequency * 1.83, currentSampleRate * 0.45);
                const auto modalMixScale =
                    1.0f / std::sqrt(1.0f + upperModeLevel * upperModeLevel);
                const auto bodyModes = static_cast<float>(
                    std::sin(voice.bodyPhases[0])
                    + upperModeLevel * std::sin(voice.bodyPhases[1]));
                const auto body = bodyModes * modalMixScale
                    * bodyAttackEnvelope * bodyEnvelope * bodyLevel;
                voice.bodyPhases[0] += 2.0 * pi * frequency / currentSampleRate;
                voice.bodyPhases[1] += 2.0 * pi * upperFrequency / currentSampleRate;
                for (auto& phase : voice.bodyPhases)
                    if (phase >= 2.0 * pi)
                        phase -= 2.0 * pi;

                const auto envelope = noiseEnvelope(
                    age, noiseAttack, noiseDecay, noiseSustain,
                    noiseSustainTime, noiseRelease);
                const auto source = random.nextFloat() * 2.0f - 1.0f;
                auto filteredNoise = processBiquad(
                    source, lowPassCoefficients[voiceIndex], voice.noiseFilterStates[0]);
                filteredNoise = processBiquad(
                    filteredNoise, notchCoefficients[voiceIndex][0],
                    voice.noiseFilterStates[1]);
                filteredNoise = processBiquad(
                    filteredNoise, notchCoefficients[voiceIndex][1],
                    voice.noiseFilterStates[2]);
                const auto velocity = juce::jlimit(0.0f, 1.0f, voice.velocity);
                const auto impactNoiseGain = 1.0f
                    + static_cast<float>(impactSensitivity) * velocity;
                const auto noise = filteredNoise * envelope * noiseLevel
                    * velocity * impactNoiseGain;
                mixed += (body + noise) * voice.velocity;
                voice.ageSeconds += 1.0 / currentSampleRate;

                const auto bodyFinished = voice.ageSeconds >= bodyDecay * 1.2;
                const auto noiseFinished = voice.ageSeconds
                    >= noiseAttack + noiseDecay + noiseSustainTime + noiseRelease;
                if (bodyFinished && noiseFinished)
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
    juce::Random random;
    juce::SmoothedValue<float> outputGain;
    double currentSampleRate = 44100.0;
};
}
