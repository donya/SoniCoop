#pragma once

#include <JuceHeader.h>

#include <array>
#include <functional>

class NeonMidiKeyboard final : public juce::Component
{
public:
    static constexpr int numMidiNotes = 128;
    using MidiMessageCallback = std::function<void(const juce::MidiMessage&)>;

    NeonMidiKeyboard();

    void paint(juce::Graphics& graphics) override;
    void mouseDown(const juce::MouseEvent& event) override;
    void mouseDrag(const juce::MouseEvent& event) override;
    void mouseUp(const juce::MouseEvent& event) override;

    void handleMidiMessage(const juce::MidiMessage& message);
    void clearMidiNotes();
    void setActiveNotes(const std::array<bool, numMidiNotes>& activeNotes);
    void setMidiMessageCallback(MidiMessageCallback callback);
    void setOutputChannel(int channel) noexcept;
    void setKeyColours(juce::Colour naturalKey, juce::Colour accidentalKey,
                       juce::Colour activeKey, juce::Colour naturalOutline,
                       juce::Colour accidentalOutline) noexcept;
    void setHighlightedKeyColours(juce::Colour key, juce::Colour outline) noexcept;
    void setHighlightedNotes(const std::array<bool, numMidiNotes>& highlightedNotes);

private:
    static bool isAccidental(int noteNumber) noexcept;
    static int getVelocityForPosition(float y, float height) noexcept;
    int getNoteForPosition(float x) const noexcept;
    bool isNoteActive(int noteNumber) const noexcept;
    void startMouseNote(int noteNumber, int velocity);
    void stopMouseNote();
    void sendMidiMessage(const juce::MidiMessage& message);

    std::array<std::array<unsigned char, numMidiNotes>, 16> midiNoteCounts {};
    std::array<bool, numMidiNotes> externallyActiveNotes {};
    std::array<bool, numMidiNotes> highlightedNotes {};
    MidiMessageCallback midiMessageCallback;
    juce::Colour naturalKeyColour { 0xff172332 };
    juce::Colour accidentalKeyColour { 0xff102753 };
    juce::Colour activeKeyColour { 0xff00e5ff };
    juce::Colour naturalOutlineColour { 0xff007f99 };
    juce::Colour accidentalOutlineColour { 0xff23468f };
    juce::Colour highlightedKeyColour { 0xff274f62 };
    juce::Colour highlightedOutlineColour { 0xff5d9bb2 };
    int outputChannel = 1;
    int mouseNote = -1;
};
