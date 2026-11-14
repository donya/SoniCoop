#pragma once

#include <JuceHeader.h>
#include "Effects\BitcrushingEffect.h"
#include "Effects\ChorusEffect.h"
#include "Effects\FuzzEffect.h"
#include <array>
#include <atomic>

class PluckyAudioProcessor : public juce::AudioProcessor
{
public:
    PluckyAudioProcessor();
    ~PluckyAudioProcessor() override = default;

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

    void enqueueKeyboardMidiMessage(const juce::MidiMessage& message);
    std::array<bool, 128> getActiveMidiNotes() const noexcept;
    bool consumeMidiActivity() noexcept;
    void randomizeParameters();
    void randomizeOscillators();
    void randomizeAdsr();
    void randomizeEffects();
    void stopAllNotes() noexcept;
    bool savePreset(const juce::File& file, juce::String& errorMessage);
    bool loadPreset(const juce::File& file, juce::String& errorMessage);

    juce::AudioProcessorValueTreeState parameters;

private:
    enum class EnvelopeStage
    {
        idle,
        attack,
        decay,
        sustainDecay,
        release
    };

    struct Voice
    {
        std::array<double, 3> oscillatorPhases {};
        double frequency = 0.0;
        double targetFrequency = 0.0;
        double glideRatio = 1.0;
        double vibratoPhase = 0.0;
        double subOctavePhase = 0.0;
        double subTwoOctavesPhase = 0.0;
        float velocity = 0.0f;
        float envelopeLevel = 0.0f;
        float segmentStartLevel = 0.0f;
        float segmentTargetLevel = 0.0f;
        float segmentCurve = 1.0f;
        float sustainLevel = 0.8f;
        float sustainDecayShape = 1.0f;
        std::array<float, 3> oscillatorVolumeStart {};
        std::array<float, 3> oscillatorVolumeEnd {};
        std::array<int, 3> oscillatorVolumeRampSamples {};
        std::array<int, 3> oscillatorVolumeRampPosition {};
        int note = -1;
        int channel = 1;
        int segmentLengthSamples = 0;
        int segmentPositionSamples = 0;
        int glideSamplesRemaining = 0;
        int attackSamples = 0;
        int decaySamples = 0;
        int sustainDecaySamples = 0;
        bool held = false;
        EnvelopeStage stage = EnvelopeStage::idle;
        juce::uint64 age = 0;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static int secondsToSamples(float seconds, double sampleRate) noexcept;
    void beginSegment(Voice& voice, EnvelopeStage stage, float targetLevel,
                      int durationSamples, float curve = 1.0f) noexcept;
    void advanceEnvelopeStage(Voice& voice) noexcept;
    float getNextEnvelopeSample(Voice& voice) noexcept;
    void startRelease(Voice& voice, int releaseSamples) noexcept;

    static constexpr size_t maxVoices = 16;
    std::array<Voice, maxVoices> voices {};
    std::array<std::array<std::atomic<int>, 128>, 16> midiNoteCounts {};
    std::array<float, 16> pitchBendValues {};
    std::array<float, 16> modWheelValues {};
    std::atomic<bool> allNotesOffRequested { false };
    std::atomic<bool> midiActivityRequested { false };
    juce::MidiMessageCollector keyboardMidiCollector;
    juce::SmoothedValue<float> masterGain;
    juce::SmoothedValue<float> voiceMixGain;
    int peakActiveVoiceCount = 0;
    BitcrushingEffect bitcrushing;
    FuzzEffect fuzz;
    ChorusEffect chorus;
    juce::Random random;
    juce::uint64 nextVoiceAge = 0;
    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluckyAudioProcessor)
};
