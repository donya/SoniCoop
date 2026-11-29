#pragma once

#include <JuceHeader.h>

// The effect processor receives audio from the host, maintains delay memory,
// and writes the processed signal back into the same block.
class EffectTemplateAudioProcessor final : public juce::AudioProcessor
{
public:
    EffectTemplateAudioProcessor();
    ~EffectTemplateAudioProcessor() override = default;

    // The delay buffer must be allocated here, before real-time processing.
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

#ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
#endif

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;
    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;
    void getStateInformation(juce::MemoryBlock& destination) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // The host and editor both use this parameter tree for automation and state.
    juce::AudioProcessorValueTreeState parameters;

private:
    // These limits are also used to size and bound the circular delay buffer.
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static constexpr float maximumDelaySeconds = 2.0f;
    // Keeping feedback below unity ensures each repeat is quieter than the
    // previous one, so a held input cannot make the loop grow without bound.
    static constexpr float maximumFeedback = 0.95f;

    // Each output channel has its own ring buffer. The algorithm is one delay
    // tap per channel, not a multi-tap or networked delay.
    juce::AudioBuffer<float> delayBuffer;

    // Smoothing reduces clicks when a control changes while audio is running.
    juce::SmoothedValue<float> delaySamples;
    juce::SmoothedValue<float> feedback;

    // The next location to write in every channel's circular buffer.
    int writePosition = 0;
    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EffectTemplateAudioProcessor)
};
