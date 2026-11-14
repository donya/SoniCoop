#pragma once

#include <JuceHeader.h>
#include <array>
#include <vector>

class RooVerbAudioProcessor : public juce::AudioProcessor
{
public:
    RooVerbAudioProcessor();
    ~RooVerbAudioProcessor() override = default;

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

private:
    static constexpr size_t fdnLineCount = 8;
    static constexpr size_t diffuserCount = 4;

    struct Diffuser
    {
        void prepare(int delaySamples);
        void reset();
        float process(float input, float coefficient) noexcept;

        std::vector<float> buffer;
        int writePosition = 0;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioBuffer<float> fdnBuffer;
    juce::AudioBuffer<float> preDelayBuffer;
    std::array<std::array<Diffuser, diffuserCount>, 2> diffusers;
    std::array<juce::SmoothedValue<float>, fdnLineCount> lineDelaySamples;
    std::array<juce::SmoothedValue<float>, fdnLineCount> feedbackGains;
    std::array<juce::SmoothedValue<float>, fdnLineCount> midFeedbackGains;
    std::array<juce::SmoothedValue<float>, fdnLineCount> highFeedbackGains;
    std::array<float, 2> inputHighPassPreviousInput {};
    std::array<float, 2> inputHighPassPreviousOutput {};
    std::array<float, fdnLineCount> feedbackHighPassPreviousInput {};
    std::array<float, fdnLineCount> feedbackHighPassPreviousOutput {};
    std::array<float, fdnLineCount> dampingState {};
    std::array<float, fdnLineCount> midCrossoverState {};
    std::array<float, fdnLineCount> highCrossoverState {};
    float midCrossoverCoefficient = 0.0f;
    float highCrossoverCoefficient = 0.0f;
    juce::SmoothedValue<float> preDelaySamples;
    juce::SmoothedValue<float> inputHighPassCutoff;
    juce::SmoothedValue<float> feedbackHighPassCutoff;
    juce::SmoothedValue<float> dampingCoefficient;
    juce::SmoothedValue<float> diffusion;
    juce::SmoothedValue<float> stereoWidth;
    juce::SmoothedValue<float> mix;
    juce::SmoothedValue<float> masterGain;
    int quietSamples = 0;
    bool tailStateCleared = false;
    int fdnWritePosition = 0;
    int preDelayWritePosition = 0;
    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RooVerbAudioProcessor)
};
