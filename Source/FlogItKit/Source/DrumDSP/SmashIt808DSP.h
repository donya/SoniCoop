#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace drumdsp
{
class SmashIt808DSP
{
public:
    struct Parameters
    {
        float tonePercent = 50.0f;
        float tunePercent = 100.0f;
        double lowBandHz = 3440.0;
        double highBandHz = 7100.0;
        double lowBandDecayMs = 350.0;
        double overallDecaySeconds = 4.0;
        float decayShapePercent = 65.0f;
        float velocitySensitivityPercent = 100.0f;
        float randomnessPercent = 100.0f;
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
                noteOn(message, parameters);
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
        std::array<double, 6> phases {};
        std::array<double, 6> increments {};
        std::array<BiquadState, 2> bandStates {};
        std::array<BiquadState, 2> highPassStates {};
        double ageSeconds = 0.0;
        double lifetimeSeconds = 0.0;
        float hitStrength = 0.0f;
        float decayShape = 0.0f;
        int note = -1;
        int channel = 1;
        bool active = false;
    };

    static constexpr size_t maxVoices = 8;
    static constexpr double pi = 3.14159265358979323846;
    static constexpr double envelopeSilenceDb = 60.0;
    static constexpr std::array<double, 6> oscillatorFrequencies {
        800.0, 540.0, 522.7, 369.6, 304.4, 205.3
    };

    static BiquadCoefficients makeBandPass(
        double frequency, double q, double sampleRate)
    {
        const auto omega = 2.0 * pi * frequency / sampleRate;
        const auto cosine = std::cos(omega);
        const auto alpha = std::sin(omega) / (2.0 * q);
        const auto inverseA0 = 1.0 / (1.0 + alpha);
        return {
            static_cast<float>(alpha * inverseA0), 0.0f,
            static_cast<float>(-alpha * inverseA0),
            static_cast<float>(-2.0 * cosine * inverseA0),
            static_cast<float>((1.0 - alpha) * inverseA0)
        };
    }

    static BiquadCoefficients makeHighPass(double frequency, double sampleRate)
    {
        const auto omega = 2.0 * pi * frequency / sampleRate;
        const auto cosine = std::cos(omega);
        const auto alpha = std::sin(omega) / std::sqrt(2.0);
        const auto inverseA0 = 1.0 / (1.0 + alpha);
        return {
            static_cast<float>((1.0 + cosine) * 0.5 * inverseA0),
            static_cast<float>(-(1.0 + cosine) * inverseA0),
            static_cast<float>((1.0 + cosine) * 0.5 * inverseA0),
            static_cast<float>(-2.0 * cosine * inverseA0),
            static_cast<float>((1.0 - alpha) * inverseA0)
        };
    }

    template <typename State>
    static float processBiquad(float input, const BiquadCoefficients& coefficients,
                               State& state)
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

    static float polyBlepSquare(double phase, double increment)
    {
        auto value = phase < 0.5 ? 1.0f : -1.0f;
        if (phase < increment)
        {
            const auto t = phase / increment;
            value += static_cast<float>(t + t - t * t - 1.0);
        }
        else if (phase > 1.0 - increment)
        {
            const auto t = (phase - 1.0) / increment;
            value += static_cast<float>(t * t + t + t + 1.0);
        }
        const auto shiftedPhase = std::fmod(phase + 0.5, 1.0);
        if (shiftedPhase < increment)
        {
            const auto t = shiftedPhase / increment;
            value -= static_cast<float>(t + t - t * t - 1.0);
        }
        else if (shiftedPhase > 1.0 - increment)
        {
            const auto t = (shiftedPhase - 1.0) / increment;
            value -= static_cast<float>(t * t + t + t + 1.0);
        }
        return value;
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
        voice->active = true;
        const auto midiPitchRatio = std::exp2(
            (message.getNoteNumber() - parameters.homePitch) / 12.0);
        const auto randomness = parameters.randomnessPercent * 0.01;
        for (size_t oscillator = 0; oscillator < oscillatorFrequencies.size(); ++oscillator)
        {
            voice->phases[oscillator] = random.nextDouble() * randomness;
            voice->increments[oscillator] =
                oscillatorFrequencies[oscillator] * parameters.tunePercent
                * 0.01 * midiPitchRatio / currentSampleRate;
        }

        const auto sensitivity = parameters.velocitySensitivityPercent * 0.01;
        const auto velocityCurveExponent = 1.0 + (1.0 - sensitivity) * 2.0;
        voice->hitStrength = static_cast<float>(std::pow(
            static_cast<double>(message.getFloatVelocity()), velocityCurveExponent));
        voice->lifetimeSeconds = parameters.overallDecaySeconds;
        voice->decayShape = parameters.decayShapePercent * 0.05f;
    }

    void render(juce::AudioBuffer<float>& buffer, int firstSample, int endSample,
                const Parameters& parameters)
    {
        const auto tone = parameters.tonePercent * 0.01f;
        const auto lowDecay = parameters.lowBandDecayMs * 0.001;
        const auto lowFrequency = juce::jlimit(
            20.0, currentSampleRate * 0.45, parameters.lowBandHz);
        const auto highFrequency = juce::jlimit(
            20.0, currentSampleRate * 0.45, parameters.highBandHz);
        const auto lowBand = makeBandPass(lowFrequency, 2.0, currentSampleRate);
        const auto highBand = makeBandPass(highFrequency, 2.0, currentSampleRate);
        const auto lowHighPass = makeHighPass(1200.0, currentSampleRate);
        const auto highHighPass = makeHighPass(2500.0, currentSampleRate);
        const auto driveGain = juce::Decibels::decibelsToGain(parameters.driveDb);

        for (int sample = firstSample; sample < endSample; ++sample)
        {
            float mixed = 0.0f;
            for (auto& voice : voices)
            {
                if (!voice.active)
                    continue;

                float oscillatorMix = 0.0f;
                for (size_t oscillator = 0; oscillator < voice.phases.size(); ++oscillator)
                {
                    const auto increment = voice.increments[oscillator];
                    oscillatorMix += polyBlepSquare(voice.phases[oscillator], increment);
                    voice.phases[oscillator] += increment;
                    if (voice.phases[oscillator] >= 1.0)
                        voice.phases[oscillator] -= 1.0;
                }
                oscillatorMix *= 1.0f / std::sqrt(6.0f);
                const auto lowFiltered = processBiquad(
                    processBiquad(oscillatorMix, lowBand, voice.bandStates[0]),
                    lowHighPass, voice.highPassStates[0]);
                const auto highFiltered = processBiquad(
                    processBiquad(oscillatorMix, highBand, voice.bandStates[1]),
                    highHighPass, voice.highPassStates[1]);
                const auto highDecay = juce::jmax(0.03, lowDecay * 0.35);
                const auto lowEnvelope = exponentialEnvelope(voice.ageSeconds, lowDecay);
                const auto highEnvelope = exponentialEnvelope(voice.ageSeconds, highDecay);
                const auto attack = 0.5 - 0.5
                    * std::cos(pi * juce::jlimit(0.0, 1.0, voice.ageSeconds / 0.001));
                const auto source = static_cast<float>(attack)
                    * (lowFiltered * (1.0f - tone) * lowEnvelope
                       + highFiltered * tone * highEnvelope);

                const auto decayProgress = juce::jlimit(
                    0.0, 1.0, voice.ageSeconds / voice.lifetimeSeconds);
                const auto exponentialSlope = static_cast<double>(voice.decayShape);
                const auto decayEnvelope = exponentialSlope < 0.001
                    ? 1.0 - decayProgress
                    : (std::exp(-exponentialSlope * decayProgress)
                       - std::exp(-exponentialSlope))
                        / (1.0 - std::exp(-exponentialSlope));
                mixed += source * static_cast<float>(
                    static_cast<double>(voice.hitStrength) * decayEnvelope);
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
    juce::Random random;
    juce::SmoothedValue<float> outputGain;
    double currentSampleRate = 44100.0;
};
}
