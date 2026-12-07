#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include "DrumDSP/FlogItDSP.h"
#include "DrumDSP/PeckItDSP.h"
#include "DrumDSP/FlapItDSP.h"
#include "DrumDSP/SmashItDSP.h"

class FlogItKitAudioProcessor : public juce::AudioProcessor
{
public:
    FlogItKitAudioProcessor();
    ~FlogItKitAudioProcessor() override = default;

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
    void stopAllNotes() noexcept;
    void enqueueKeyboardMidiMessage(const juce::MidiMessage& message);
    std::array<bool, 128> getActiveMidiNotes() const noexcept;
    bool consumeMidiActivity() noexcept;

    juce::AudioProcessorValueTreeState parameters;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    drumdsp::FlogItDSP kickDsp;
    drumdsp::PeckItDSP snareDsp;
    drumdsp::FlapItDSP hatDsp;
    drumdsp::SmashItDSP cymbalDsp;
    juce::AudioBuffer<float> instrumentBuffer;
    std::array<juce::MidiBuffer, 4> instrumentMidi;
    std::atomic<bool> stopKickRequested { false };
    std::atomic<bool> stopSnareRequested { false };
    std::atomic<bool> stopHatsRequested { false };
    std::atomic<bool> stopCymbalRequested { false };
    std::atomic<bool> midiActivityRequested { false };
    juce::MidiMessageCollector keyboardMidiCollector;
    std::array<std::array<std::atomic<int>, 128>, 16> midiNoteCounts {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FlogItKitAudioProcessor)
};
