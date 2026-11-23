#pragma once

#include <JuceHeader.h>
#include <algorithm>
#include <array>
#include <cmath>

namespace drumdsp
{
class FlogItDSP
{
public:
    struct Parameters
    {
        double pitchStart = 160.0;
        double bodyPitch = 50.0;
        double sweepTimeMs = 45.0;
        double sweepCurvePercent = 35.0;
        double decaySeconds = 0.6;
        float clickAmountPercent = 20.0f;
        double clickToneHz = 6000.0;
        double clickDecayMs = 8.0;
        float driveDb = 6.0f;
        float outputPercent = 80.0f;
        int triggerPitch = 36;
        int homePitch = 36;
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
                noteOn(message, parameters.homePitch);
            renderedThrough = eventPosition;
        }
        render(buffer, renderedThrough, buffer.getNumSamples(), parameters);
        midi.clear();
    }

private:
    struct Voice
    {
        double phase = 0.0;
        double ageSeconds = 0.0;
        float velocity = 0.0f;
        float pitchRatio = 1.0f;
        float clickInput1 = 0.0f;
        float clickInput2 = 0.0f;
        float clickOutput1 = 0.0f;
        float clickOutput2 = 0.0f;
        int note = -1;
        int channel = 1;
        bool active = false;
    };

    static constexpr size_t maxVoices = 16;
    static constexpr double pi = 3.14159265358979323846;
    static constexpr double decaySilenceDb = 60.0;
    static constexpr double clickFilterQ = 0.707;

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
        voice->pitchRatio = static_cast<float>(
            std::exp2((message.getNoteNumber() - homePitch) / 12.0));
        voice->active = true;
    }

    void render(juce::AudioBuffer<float>& buffer, int firstSample, int endSample,
                const Parameters& parameters)
    {
        const auto sweepTime = parameters.sweepTimeMs * 0.001;
        const auto sweepCurve = 0.25 + 3.75 * parameters.sweepCurvePercent * 0.01;
        const auto clickAmount = parameters.clickAmountPercent * 0.01f;
        const auto clickDecay = parameters.clickDecayMs * 0.001;
        const auto driveGain = juce::Decibels::decibelsToGain(parameters.driveDb);
        const auto clickCentreFrequency = juce::jlimit(
            20.0, currentSampleRate * 0.45, parameters.clickToneHz);
        const auto clickOmega = 2.0 * pi * clickCentreFrequency / currentSampleRate;
        const auto clickAlpha = std::sin(clickOmega) / (2.0 * clickFilterQ);
        const auto clickNormalisation = 1.0 / (1.0 + clickAlpha);
        const auto clickB0 = static_cast<float>(clickAlpha * clickNormalisation);
        const auto clickB2 = -clickB0;
        const auto clickA1 = static_cast<float>(
            -2.0 * std::cos(clickOmega) * clickNormalisation);
        const auto clickA2 = static_cast<float>(
            (1.0 - clickAlpha) * clickNormalisation);
        const auto decayCoefficient = decaySilenceDb * std::log(10.0)
            / (20.0 * parameters.decaySeconds);
        const auto clickDecayCoefficient =
            decaySilenceDb * std::log(10.0) / (20.0 * clickDecay);
        const auto clickAttack = juce::jmin(0.0005, clickDecay * 0.25);

        for (int sample = firstSample; sample < endSample; ++sample)
        {
            float mixed = 0.0f;
            for (auto& voice : voices)
            {
                if (!voice.active)
                    continue;

                const auto sweepProgress = sweepTime > 0.0
                    ? juce::jlimit(0.0, 1.0, voice.ageSeconds / sweepTime) : 1.0;
                const auto pitchShape = std::pow(1.0 - sweepProgress, sweepCurve);
                const auto frequency = juce::jlimit(
                    20.0, currentSampleRate * 0.45,
                    (parameters.bodyPitch
                     + (parameters.pitchStart - parameters.bodyPitch) * pitchShape)
                        * voice.pitchRatio);
                voice.phase += 2.0 * pi * frequency / currentSampleRate;
                if (voice.phase >= 2.0 * pi)
                    voice.phase -= 2.0 * pi;

                const auto bodyEnvelope = static_cast<float>(
                    std::exp(-decayCoefficient * voice.ageSeconds));
                const auto body = static_cast<float>(std::sin(voice.phase))
                    * bodyEnvelope * voice.velocity;
                float click = 0.0f;
                if (clickAmount > 0.0f && voice.ageSeconds < clickDecay)
                {
                    const auto noise = random.nextFloat() * 2.0f - 1.0f;
                    const auto bandPass = clickB0 * noise
                        + clickB2 * voice.clickInput2
                        - clickA1 * voice.clickOutput1
                        - clickA2 * voice.clickOutput2;
                    voice.clickInput2 = voice.clickInput1;
                    voice.clickInput1 = noise;
                    voice.clickOutput2 = voice.clickOutput1;
                    voice.clickOutput1 = bandPass;
                    const auto attackProgress = clickAttack > 0.0
                        ? juce::jlimit(0.0, 1.0, voice.ageSeconds / clickAttack) : 1.0;
                    const auto attackEnvelope = static_cast<float>(
                        0.5 - 0.5 * std::cos(pi * attackProgress));
                    const auto transientEnvelope = attackEnvelope
                        * static_cast<float>(
                            std::exp(-clickDecayCoefficient * voice.ageSeconds));
                    click = bandPass * transientEnvelope
                        * clickAmount * voice.velocity;
                }
                mixed += body + click;
                voice.ageSeconds += 1.0 / currentSampleRate;
                if (voice.ageSeconds >= parameters.decaySeconds)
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
