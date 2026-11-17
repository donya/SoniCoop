#pragma once

#include <JuceHeader.h>
#include <array>

class BawkBawkAudioProcessor : public juce::AudioProcessor
{
public:
    BawkBawkAudioProcessor();
    ~BawkBawkAudioProcessor() override = default;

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
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;
    bool savePreset(const juce::File& file, juce::String& errorMessage);
    bool loadPreset(const juce::File& file, juce::String& errorMessage);
    void randomizeParameters();

    juce::AudioProcessorValueTreeState parameters;
    float getCurrentTempoBpm() const noexcept;
    bool isHostTempoActive() const noexcept;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioBuffer<float> delayBuffer;
    std::array<juce::SmoothedValue<float>, 2> initialDelaySamples;
    std::array<juce::SmoothedValue<float>, 2> repeatDelaySamples;
    std::array<juce::SmoothedValue<float>, 2> feedback;
    std::array<juce::SmoothedValue<float>, 2> pan;
    juce::SmoothedValue<float> mix;
    juce::SmoothedValue<float> masterGain;
    int writePosition = 0;
    double currentSampleRate = 44100.0;
    std::atomic<float> currentTempoBpm { 120.0f };
    std::atomic<bool> hostTempoActive { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BawkBawkAudioProcessor)
};
