#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include <vector>
#include "../../Effects/Source/BitcrushingEffect.h"
#include "../../Effects/Source/ChorusEffect.h"
#include "../../Effects/Source/FuzzEffect.h"

class DoodleDooAudioProcessor : public juce::AudioProcessor,
                                private juce::AsyncUpdater,
                                private juce::AudioProcessorValueTreeState::Listener
{
public:
    static constexpr int waveformSourceSize = 256;
    using WaveformSource = std::array<float, waveformSourceSize>;
    using WaveformTrace = std::vector<juce::Point<float>>;

    DoodleDooAudioProcessor();
    ~DoodleDooAudioProcessor() override;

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
    void randomizeParameters();
    void stopAllNotes() noexcept;
    bool consumeMidiActivity() noexcept;
    void enqueueKeyboardMidiMessage(const juce::MidiMessage& message);
    std::array<bool, 128> getActiveMidiNotes() const noexcept;

    void setWaveform(const WaveformSource& source, const WaveformTrace& trace, int detail);
    WaveformSource getWaveformSource() const;
    WaveformTrace getWaveformTrace() const;
    float getWaveformSample(double phase) const;
    int getWaveformVersion() const;

    juce::AudioProcessorValueTreeState parameters;

private:
    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void handleAsyncUpdate() override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static WaveformSource makeDefaultWaveform();
    juce::ValueTree createFullState();
    bool restoreFullState(const juce::ValueTree& state);
    void renderWaveform(const WaveformSource& source, int detail);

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
        float velocity = 0.0f;
        int note = -1;
        int channel = 0;
        bool held = false;
        juce::uint64 age = 0;
    };

    struct HeldNote
    {
        double frequency = 0.0;
        float velocity = 0.0f;
        int note = -1;
        int channel = 0;
        bool active = false;
        juce::uint64 order = 0;
    };

    static constexpr int wavetableSize = 2048;
    static constexpr int maxVoices = 16;
    static constexpr int maxHeldNotes = 2048;
    std::array<std::atomic<float>, wavetableSize> wavetable {};
    mutable juce::CriticalSection waveformStateLock;
    WaveformSource waveformSource {};
    WaveformTrace waveformTrace;
    std::atomic<int> waveformVersion { 0 };
    std::array<Voice, maxVoices> voices {};
    std::array<HeldNote, maxHeldNotes> heldNotes {};
    std::array<float, 16> pitchBendValues {};
    std::array<float, 16> modWheelValues {};
    std::array<float, 16> channelAftertouchValues {};
    std::array<std::array<float, 128>, 16> polyAftertouchValues {};
    juce::MPEZoneLayout mpeZoneLayout;
    std::array<std::array<std::atomic<int>, 128>, 16> midiNoteCounts {};
    juce::uint64 nextNoteOrder = 0;
    double currentSampleRate = 44100.0;
    bool currentMonoMode = true;
    std::atomic<bool> allNotesOffRequested { false };
    std::atomic<bool> midiActivityRequested { false };
    juce::SmoothedValue<float> masterGain;
    juce::SmoothedValue<float> voiceMixGain;
    int peakActiveVoiceCount = 0;
    juce::Random random;
    juce::MidiMessageCollector keyboardMidiCollector;
    BitcrushingEffect bitcrushing;
    FuzzEffect fuzz;
    ChorusEffect chorus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DoodleDooAudioProcessor)
};
