#pragma once

#include "AudioEffect.h"

class BitcrushingEffect final : public AudioEffect
{
public:
    void prepare(double sampleRate, int maximumBlockSize, int numberOfChannels) override;
    void reset() override;
    void process(juce::AudioBuffer<float>& buffer) override;

    void setParameters(float bitDepth, int downsampleFactor, float wetAmount) noexcept;

private:
    juce::AudioBuffer<float> heldSamples;
    int sampleHoldCounter = 0;
    int downsampleFactor = 1;
    float quantizationLevels = 32767.0f;
    float wetMix = 0.0f;
};
