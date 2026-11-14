#include "ChorusEffect.h"

#include <cmath>

void ChorusEffect::prepare(double sampleRate, int maximumBlockSize, int numberOfChannels)
{
    juce::ignoreUnused(maximumBlockSize);
    currentSampleRate = sampleRate;
    delayBuffer.setSize(numberOfChannels,
                        juce::jmax(2, juce::roundToInt(sampleRate * 0.06) + 2));
    reset();
}

void ChorusEffect::reset()
{
    delayBuffer.clear();
    writePosition = 0;
    lfoPhase = 0.0;
    voicePhases.fill(0.0);
}

void ChorusEffect::setParameters(float rateHz, float depthMs, float detune, float wetAmount) noexcept
{
    rate = juce::jlimit(0.1f, 5.0f, rateHz);
    depthMilliseconds = juce::jlimit(0.0f, 10.0f, depthMs);
    detuneCents = juce::jlimit(-50.0f, 50.0f, detune);
    wetMix = juce::jlimit(0.0f, 1.0f, wetAmount);
}

void ChorusEffect::process(juce::AudioBuffer<float>& buffer)
{
    if (wetMix <= 0.0f || delayBuffer.getNumSamples() < 2)
        return;

    const int numChannels = juce::jmin(buffer.getNumChannels(), delayBuffer.getNumChannels());
    const int delayBufferLength = delayBuffer.getNumSamples();
    const double baseDelaySamples = currentSampleRate * 0.020;
    const double modulationDepthSamples = currentSampleRate * depthMilliseconds / 1000.0;
    const double pitchSweepSamples = currentSampleRate * 0.030;
    const double phaseIncrement = juce::MathConstants<double>::twoPi * rate / currentSampleRate;
    std::array<double, numVoices> pitchRatios {};
    std::array<double, numVoices> voicePhaseIncrements {};
    std::array<double, numVoices> delayDirections {};

    for (size_t voice = 0; voice < numVoices; ++voice)
    {
        const double voiceMultiplier = static_cast<double>(voice + 1);
        const double voiceCents = (voice % 2 == 0 ? -voiceMultiplier : voiceMultiplier)
            * detuneCents;
        pitchRatios[voice] = std::pow(2.0, voiceCents / 1200.0);
        voicePhaseIncrements[voice] = std::abs(1.0 - pitchRatios[voice]) / pitchSweepSamples;
        delayDirections[voice] = pitchRatios[voice] > 1.0 ? -1.0 : 1.0;
    }

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        for (int channel = 0; channel < numChannels; ++channel)
            delayBuffer.setSample(channel, writePosition, buffer.getSample(channel, sample));

        for (int channel = 0; channel < numChannels; ++channel)
        {
            const float dry = buffer.getSample(channel, sample);
            const double channelPhase = lfoPhase
                + (numChannels > 1 && (channel % 2) != 0
                    ? juce::MathConstants<double>::pi : 0.0);
            const double modulation = 0.5 + 0.5 * std::sin(channelPhase);
            const double modulatedBaseDelay = baseDelaySamples + modulationDepthSamples * modulation;
            float wet = 0.0f;

            for (size_t voice = 0; voice < numVoices; ++voice)
            {
                const double voicePhase = voicePhases[voice];
                const double oppositePhase = voicePhase < 0.5
                    ? voicePhase + 0.5 : voicePhase - 0.5;

                const auto readTap = [this, channel, delayBufferLength,
                                      modulatedBaseDelay, delayDirection = delayDirections[voice],
                                      pitchSweepSamples]
                                     (double phase)
                {
                    const double delaySamples = modulatedBaseDelay
                        + delayDirection * (phase - 0.5) * pitchSweepSamples;
                    double readPosition = writePosition - delaySamples;
                    while (readPosition < 0.0)
                        readPosition += delayBufferLength;

                    const int firstIndex = static_cast<int>(readPosition);
                    const int secondIndex = (firstIndex + 1) % delayBufferLength;
                    const float fraction = static_cast<float>(readPosition - firstIndex);
                    const float firstSample = delayBuffer.getSample(channel, firstIndex);
                    const float secondSample = delayBuffer.getSample(channel, secondIndex);
                    return firstSample + fraction * (secondSample - firstSample);
                };

                const double firstWeight = 0.5
                    - 0.5 * std::cos(juce::MathConstants<double>::twoPi * voicePhase);
                const double secondWeight = 1.0 - firstWeight;
                wet += static_cast<float>((readTap(voicePhase) * firstWeight
                                           + readTap(oppositePhase) * secondWeight)
                                          / static_cast<double>(numVoices));
            }

            buffer.setSample(channel, sample, dry + (wet - dry) * wetMix);
        }

        for (size_t voice = 0; voice < numVoices; ++voice)
        {
            voicePhases[voice] += voicePhaseIncrements[voice];
            if (voicePhases[voice] >= 1.0)
                voicePhases[voice] -= std::floor(voicePhases[voice]);
        }

        if (++writePosition == delayBufferLength)
            writePosition = 0;

        lfoPhase += phaseIncrement;
        if (lfoPhase >= juce::MathConstants<double>::twoPi)
            lfoPhase -= juce::MathConstants<double>::twoPi;
    }
}
