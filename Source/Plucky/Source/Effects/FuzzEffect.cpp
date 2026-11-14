#include "FuzzEffect.h"

#include <cmath>

void FuzzEffect::prepare(double sampleRate, int maximumBlockSize, int numberOfChannels)
{
    juce::ignoreUnused(sampleRate, maximumBlockSize, numberOfChannels);
    reset();
}

void FuzzEffect::reset()
{
}

void FuzzEffect::setParameters(float driveDecibels, float biasAmount, float wetAmount) noexcept
{
    driveGain = std::pow(10.0f, juce::jlimit(0.0f, 36.0f, driveDecibels) / 20.0f);
    bias = juce::jlimit(-1.0f, 1.0f, biasAmount);
    wetMix = juce::jlimit(0.0f, 1.0f, wetAmount);
}

void FuzzEffect::process(juce::AudioBuffer<float>& buffer)
{
    if (wetMix <= 0.0f)
        return;

    const float positiveDrive = driveGain * (1.0f + bias);
    const float negativeDrive = driveGain * (1.0f - bias);
    const float positiveScale = positiveDrive > 0.0001f
        ? 1.0f / std::tanh(positiveDrive) : 1.0f;
    const float negativeScale = negativeDrive > 0.0001f
        ? 1.0f / std::tanh(negativeDrive) : 1.0f;

    for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
    {
        auto* samples = buffer.getWritePointer(channel);
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            const float dry = samples[sample];
            const float clipped = dry >= 0.0f
                ? std::tanh(dry * positiveDrive) * positiveScale
                : std::tanh(dry * negativeDrive) * negativeScale;
            samples[sample] = dry + (clipped - dry) * wetMix;
        }
    }
}
