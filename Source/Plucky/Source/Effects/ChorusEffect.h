#pragma once

#include "AudioEffect.h"

#include <array>

class ChorusEffect final : public AudioEffect
{
public:
    void prepare(double sampleRate, int maximumBlockSize, int numberOfChannels) override;
    void reset() override;
    void process(juce::AudioBuffer<float>& buffer) override;

    void setParameters(float rateHz, float depthMilliseconds, float detuneCents,
                       float wetAmount) noexcept;

private:
    static constexpr size_t numVoices = 4;
    juce::AudioBuffer<float> delayBuffer;
    double currentSampleRate = 44100.0;
    double lfoPhase = 0.0;
    std::array<double, numVoices> voicePhases {};
    int writePosition = 0;
    float rate = 0.8f;
    float depthMilliseconds = 5.0f;
    float detuneCents = 0.0f;
    float wetMix = 0.0f;
};
