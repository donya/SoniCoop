#pragma once

#include "AudioEffect.h"

class FuzzEffect final : public AudioEffect
{
public:
    void prepare(double sampleRate, int maximumBlockSize, int numberOfChannels) override;
    void reset() override;
    void process(juce::AudioBuffer<float>& buffer) override;

    void setParameters(float driveDecibels, float biasAmount, float wetAmount) noexcept;

private:
    float driveGain = 1.0f;
    float bias = 0.0f;
    float wetMix = 0.0f;
};
