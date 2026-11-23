#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include "../../Effects/Source/BitcrushingEffect.h"
#include "../../Effects/Source/ChorusEffect.h"
#include "../../Effects/Source/FuzzEffect.h"

class BroodyHenAudioProcessor : public juce::AudioProcessor
{
public:
    enum class RandomizationScope
    {
        all,
        oscillator,
        effects
    };

    BroodyHenAudioProcessor();
    ~BroodyHenAudioProcessor() override;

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

    bool savePatch(const juce::File& file, juce::String& errorMessage);
    bool loadPatch(const juce::File& file, juce::String& errorMessage);
    void randomizeParameters(RandomizationScope scope);
    void stopAllNotes() noexcept;
    bool consumeMidiActivity() noexcept;
    void enqueueKeyboardMidiMessage(const juce::MidiMessage& message);
    std::array<bool, 128> getActiveMidiNotes() const noexcept;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    struct Voice
    {
        juce::ADSR envelope;
        double phase = 0.0;
        double subOctavePhase = 0.0;
        double subTwoOctavesPhase = 0.0;
        double frequency = 0.0;
        double targetFrequency = 0.0;
        double glideRatio = 1.0;
        double vibratoPhase = 0.0;
        int glideSamplesRemaining = 0;
        juce::SmoothedValue<float> velocity;
        int note = -1;
        int channel = 1;
        bool held = false;
        juce::uint64 order = 0;
    };

    struct HeldNote
    {
        double frequency = 0.0;
        float velocity = 1.0f;
        int note = -1;
        int channel = 1;
        bool active = false;
        juce::uint64 order = 0;
    };

    static constexpr size_t maxPolyphony = 16;
    static constexpr size_t maxHeldNotes = 2048;
    std::array<Voice, maxPolyphony> voices;
    std::array<HeldNote, maxHeldNotes> heldNotes;
    std::array<float, 16> pitchBendValues {};
    std::array<float, 16> modWheelValues {};
    std::array<float, 16> channelAftertouchValues {};
    std::array<std::array<float, 128>, 16> polyAftertouchValues {};
    juce::MPEZoneLayout mpeZoneLayout;
    std::array<std::array<std::atomic<int>, 128>, 16> midiNoteCounts {};
    juce::uint64 nextNoteOrder = 0;
    bool currentMonoMode = true;
    std::atomic<bool> allNotesOffRequested { false };
    std::atomic<bool> midiActivityRequested { false };
    double sampleRate;
    juce::SmoothedValue<float> masterGain;
    juce::SmoothedValue<float> voiceMixGain;
    int peakActiveVoiceCount = 0;
    juce::Random random;
    juce::MidiMessageCollector keyboardMidiCollector;
    BitcrushingEffect bitcrushing;
    FuzzEffect fuzz;
    ChorusEffect chorus;

public:
    juce::AudioProcessorValueTreeState parameters;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BroodyHenAudioProcessor)
};