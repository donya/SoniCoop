#pragma once

#include <JuceHeader.h>
#include <array>
#include "../../Effects/Source/BitcrushingEffect.h"
#include "../../Effects/Source/ChorusEffect.h"
#include "../../Effects/Source/FuzzEffect.h"

class ClucKeyAudioProcessor final : public juce::AudioProcessor
{
public:
    ClucKeyAudioProcessor();
    ~ClucKeyAudioProcessor() override = default;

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

    void enqueueKeyboardMidiMessage(const juce::MidiMessage& message);
    std::array<bool, 128> getActiveMidiNotes() const noexcept;
    bool consumeMidiActivity() noexcept;
    void stopAllNotes() noexcept;
    void randomizeParameters();
    void randomizeOscillatorsAndFm();
    void randomizeAdsr();
    void randomizeEffects();
    void resetParameters();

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

    struct BiquadCoefficients
    {
        double b0 = 1.0;
        double b1 = 0.0;
        double b2 = 0.0;
        double a1 = 0.0;
        double a2 = 0.0;
    };

    struct BiquadState
    {
        double input1 = 0.0;
        double input2 = 0.0;
        double output1 = 0.0;
        double output2 = 0.0;
    };

    struct Voice
    {
        double bodyCarrierPhase = 0.0;
        double bodyModulatorPhase = 0.0;
        double tineCarrierPhase = 0.0;
        double tineModulatorPhase = 0.0;
        double noteFrequency = 0.0;
        double targetFrequency = 0.0;
        double glideRatio = 1.0;
        double bodyFeedbackFilterState = 0.0;
        double tineFeedbackFilterState = 0.0;
        std::array<BiquadState, 2> lowpassFilterStates {};
        std::array<BiquadState, 2> highpassFilterStates {};
        float velocity = 0.0f;
        float envelopeLevel = 0.0f;
        float segmentStartLevel = 0.0f;
        float segmentTargetLevel = 0.0f;
        float segmentCurve = 1.0f;
        float sustainLevel = 0.8f;
        float sustainDecayShape = 1.0f;
        int segmentLengthSamples = 0;
        int segmentPositionSamples = 0;
        int attackSamples = 0;
        int decaySamples = 0;
        int sustainDecaySamples = 0;
        int releaseSamples = 0;
        int glideSamplesRemaining = 0;
        int note = -1;
        int channel = 1;
        int ageSamples = 0;
        double vibratoPhase = 0.0;
        bool held = false;
        bool sustainHeld = false;
        EnvelopeStage stage = EnvelopeStage::idle;
        juce::uint64 age = 0;
    };

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    static int secondsToSamples(float seconds, double sampleRate) noexcept;
    static float trajectory(float start, float end, float timeSeconds,
                            int ageSamples, double sampleRate) noexcept;
    static BiquadCoefficients makeBiquadCoefficients(
        double cutoff, double sampleRate, bool lowpass) noexcept;
    static double processBiquad(
        double input, BiquadState&, const BiquadCoefficients&) noexcept;
    void beginSegment(Voice&, EnvelopeStage, float target, int length,
                      float curve = 1.0f) noexcept;
    void advanceEnvelopeStage(Voice&) noexcept;
    float getNextEnvelopeSample(Voice&) noexcept;
    void startRelease(Voice&) noexcept;

    static constexpr size_t maxVoices = 16;
    std::array<Voice, maxVoices> voices {};
    std::array<std::array<std::atomic<int>, 128>, 16> midiNoteCounts {};
    std::array<float, 16> pitchBendValues {};
    std::array<float, 16> modWheelValues {};
    std::array<bool, 16> sustainPedalDown {};
    bool sustainProcessingWasEnabled = false;
    juce::MidiMessageCollector keyboardMidiCollector;
    std::atomic<bool> stopAllNotesRequested { false };
    std::atomic<bool> midiActivityRequested { false };
    juce::uint64 nextVoiceAge = 0;
    double currentSampleRate = 44100.0;
    juce::Random random;
    BitcrushingEffect bitcrushing;
    FuzzEffect fuzz;
    ChorusEffect chorus;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ClucKeyAudioProcessor)
};
