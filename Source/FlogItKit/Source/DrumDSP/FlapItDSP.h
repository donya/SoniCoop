#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace drumdsp
{
class FlapItDSP
{
public:
    struct Parameters
    {
        float noiseLevelPercent = 55.0f;
        double noiseToneHz = 8500.0;
        double closedDecayMs = 150.0;
        double openDecayMs = 1100.0;
        float driveDb = 4.0f;
        float outputPercent = 80.0f;
        int closedTriggerPitch = 42;
        int openTriggerPitch = 46;
        int homePitch = 42;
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
        const auto driveGain = juce::Decibels::decibelsToGain(parameters.driveDb);
        const auto chokeCoefficient = static_cast<float>(
            std::exp(-1.0 / (chokeTimeSeconds * currentSampleRate)));

        int renderedThrough = 0;
        for (const auto metadata : midi)
        {
            const auto eventPosition = juce::jlimit(
                renderedThrough, buffer.getNumSamples(), metadata.samplePosition);
            render(buffer, renderedThrough, eventPosition, parameters,
                   driveGain, chokeCoefficient);
            const auto message = metadata.getMessage();
            if (message.isAllSoundOff() || message.isAllNotesOff())
                reset();
            else if (message.isNoteOn() && message.getFloatVelocity() > 0.0f
                     && (parameters.respondToAllPitches
                         || message.getNoteNumber() == parameters.closedTriggerPitch
                         || message.getNoteNumber() == parameters.openTriggerPitch))
                noteOn(message, parameters);
            renderedThrough = eventPosition;
        }
        render(buffer, renderedThrough, buffer.getNumSamples(), parameters,
               driveGain, chokeCoefficient);
        midi.clear();
    }

private:
    struct Voice
    {
        float ageSeconds = 0.0f;
        float velocity = 0.0f;
        float noiseInputPrevious = 0.0f;
        float noiseOutputPrevious = 0.0f;
        float highPassCoefficient = 0.0f;
        float chokeGain = 1.0f;
        int note = -1;
        int channel = 1;
        bool active = false;
        bool open = false;
        bool choked = false;
    };

    static constexpr size_t maxVoices = 16;
    static constexpr double pi = 3.14159265358979323846;
    static constexpr double sixtyDecibels = 6.907755278982137;
    static constexpr double chokeTimeSeconds = 0.004;

    void noteOn(const juce::MidiMessage& message, const Parameters& parameters)
    {
        const auto isOpen = message.getNoteNumber() == parameters.openTriggerPitch;
        if (!isOpen)
            for (auto& voice : voices)
                if (voice.active && voice.open)
                    voice.choked = true;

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
            voice = &*std::max_element(voices.begin(), voices.end(),
                [](const Voice& first, const Voice& second)
                {
                    return first.ageSeconds < second.ageSeconds;
                });

        *voice = Voice {};
        voice->note = message.getNoteNumber();
        voice->channel = message.getChannel();
        voice->velocity = message.getFloatVelocity();
        voice->active = true;
        voice->open = isOpen;
        const auto voiceHomePitch = isOpen
            ? parameters.homePitch
                + parameters.openTriggerPitch - parameters.closedTriggerPitch
            : parameters.homePitch;
        const auto pitchRatio = std::exp2(
            (message.getNoteNumber() - voiceHomePitch) / 12.0);
        const auto noiseCutoff = juce::jlimit(
            20.0, currentSampleRate * 0.45, parameters.noiseToneHz * pitchRatio);
        voice->highPassCoefficient = static_cast<float>(
            std::exp(-2.0 * pi * noiseCutoff / currentSampleRate));
    }

    void render(juce::AudioBuffer<float>& buffer, int firstSample, int endSample,
                const Parameters& parameters, float driveGain,
                float chokeCoefficient)
    {
        const auto noiseLevel = parameters.noiseLevelPercent * 0.01f;
        const auto closedDecay = parameters.closedDecayMs * 0.001;
        const auto openDecay = parameters.openDecayMs * 0.001;
        for (int sample = firstSample; sample < endSample; ++sample)
        {
            float mixed = 0.0f;
            for (auto& voice : voices)
            {
                if (!voice.active)
                    continue;
                if (voice.choked)
                {
                    voice.chokeGain *= chokeCoefficient;
                    if (voice.chokeGain < 1.0e-5f)
                    {
                        voice.active = false;
                        continue;
                    }
                }

                const auto noteDecay = voice.open ? openDecay : closedDecay;
                const auto ageSeconds = static_cast<double>(voice.ageSeconds);
                const auto hatEnvelope = static_cast<float>(
                    std::exp(-sixtyDecibels * ageSeconds / noteDecay));
                const auto attack = juce::jlimit(0.0f, 1.0f,
                    static_cast<float>(ageSeconds / 0.0002));
                const auto noise = random.nextFloat() * 2.0f - 1.0f;
                const auto highPassedNoise = voice.highPassCoefficient
                    * (voice.noiseOutputPrevious + noise - voice.noiseInputPrevious);
                voice.noiseInputPrevious = noise;
                voice.noiseOutputPrevious = highPassedNoise;
                const auto sizzle = highPassedNoise * attack
                    * noiseLevel * voice.velocity * voice.chokeGain;
                mixed += sizzle * hatEnvelope;

                voice.ageSeconds += static_cast<float>(1.0 / currentSampleRate);
                if (voice.ageSeconds >= noteDecay)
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
