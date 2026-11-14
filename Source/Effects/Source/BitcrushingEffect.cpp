#include "BitcrushingEffect.h"

#include <cmath>

void BitcrushingEffect::prepare(double sampleRate, int maximumBlockSize, int numberOfChannels)
{
    juce::ignoreUnused(sampleRate, maximumBlockSize);
    heldSamples.setSize(numberOfChannels, 1);
    reset();
}

void BitcrushingEffect::reset()
{
    heldSamples.clear();
    sampleHoldCounter = 0;
}

void BitcrushingEffect::setParameters(float bitDepth, int newDownsampleFactor,
                                      float wetAmount) noexcept
{
    const int boundedBitDepth = juce::jlimit(1, 16, juce::roundToInt(bitDepth));
    quantizationLevels = static_cast<float>((1 << boundedBitDepth) - 1);
    downsampleFactor = juce::jlimit(1, 64, newDownsampleFactor);
    if (wetMix <= 0.0f && wetAmount > 0.0f)
        sampleHoldCounter = 0;
    wetMix = juce::jlimit(0.0f, 1.0f, wetAmount);
    sampleHoldCounter = juce::jmin(sampleHoldCounter, downsampleFactor);
}

void BitcrushingEffect::process(juce::AudioBuffer<float>& buffer)
{
    if (wetMix <= 0.0f)
        return;

    const int numChannels = juce::jmin(buffer.getNumChannels(), heldSamples.getNumChannels());
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        if (sampleHoldCounter == 0)
        {
            for (int channel = 0; channel < numChannels; ++channel)
            {
                const float input = buffer.getSample(channel, sample);
                const float normalized = (juce::jlimit(-1.0f, 1.0f, input) + 1.0f) * 0.5f;
                const float quantized = input == 0.0f
                    ? 0.0f
                    : std::round(normalized * quantizationLevels)
                        * (2.0f / quantizationLevels) - 1.0f;
                heldSamples.setSample(channel, 0, quantized);
            }
            sampleHoldCounter = downsampleFactor;
        }

        for (int channel = 0; channel < numChannels; ++channel)
        {
            const float dry = buffer.getSample(channel, sample);
            const float wet = heldSamples.getSample(channel, 0);
            buffer.setSample(channel, sample, dry + (wet - dry) * wetMix);
        }

        --sampleHoldCounter;
    }
}
