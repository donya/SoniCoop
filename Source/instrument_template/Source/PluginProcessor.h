#pragma once

#include <JuceHeader.h>
#include <array>

// The processor owns the audio/MIDI work. JUCE calls its lifecycle methods when
// a host starts, stops, or renders this plug-in.
class InstrumentTemplateAudioProcessor final : public juce::AudioProcessor
{
public:
    InstrumentTemplateAudioProcessor();
    ~InstrumentTemplateAudioProcessor() override = default;

    // Allocate and initialize anything that depends on the host's sample rate
    // here, rather than doing setup from processBlock().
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

    // AudioProcessorValueTreeState (APVTS) is the central parameter store.
    // The editor attaches its sliders to this same object, and JUCE uses it
    // when the host saves/restores the plug-in state.
    juce::AudioProcessorValueTreeState parameters;

private:
    // An ASR envelope has no decay stage: attack rises to full level, sustain
    // holds there while the key is down, and release falls to silence.
    enum class EnvelopeStage
    {
        idle,
        attack,
        sustain,
        release
    };

    struct Voice
    {
        // A sine oscillator is represented by its phase and frequency. Keeping
        // phase per voice lets simultaneous MIDI notes play independently.
        double phase = 0.0;
        double frequency = 0.0;
        float velocity = 0.0f;

        // envelopeStart, envelopeLength, and envelopePosition describe the
        // current linear attack or release segment.
        float envelope = 0.0f;
        float envelopeStart = 0.0f;
        int envelopeLength = 0;
        int envelopePosition = 0;

        // MIDI note and channel are retained so a note-off only releases the
        // matching held voice. A release-stage voice is active but no longer
        // held, so it can ring out while another note uses a different voice.
        int note = -1;
        int channel = 1;
        bool held = false;
        EnvelopeStage stage = EnvelopeStage::idle;

        // Increasing ages make voice-stealing deterministic when all slots
        // are occupied: released voices are preferred, then the oldest voice.
        juce::uint64 age = 0;
    };

    // Keep host-facing parameter IDs stable: hosts serialize and automate them.
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // A fixed-size voice array avoids allocating memory in the audio callback.
    static constexpr size_t maxVoices = 32;
    std::array<Voice, maxVoices> voices {};
    juce::uint64 nextVoiceAge = 0;
    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InstrumentTemplateAudioProcessor)
};
