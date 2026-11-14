#pragma once

#include <JuceHeader.h>

class AudioEffect
{
public:
    virtual ~AudioEffect() = default;

    virtual void prepare(double sampleRate, int maximumBlockSize, int numberOfChannels) = 0;
    virtual void reset() = 0;
    virtual void process(juce::AudioBuffer<float>& buffer) = 0;
};
