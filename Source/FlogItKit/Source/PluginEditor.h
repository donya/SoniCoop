#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "../../gui_resources/Source/NeonMidiKeyboard.h"
#include "../../gui_resources/Source/SvgRotarySlider.h"

class FlogItKitAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit FlogItKitAudioProcessorEditor(FlogItKitAudioProcessor&);
    ~FlogItKitAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void enforceExclusiveRespondToAllPitches();
    std::array<bool, NeonMidiKeyboard::numMidiNotes> getHighlightedNotes() const;

    class TabLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        void drawTabButton(juce::TabBarButton&, juce::Graphics&,
                           bool isMouseOver, bool isMouseDown) override;
    };

    FlogItKitAudioProcessor& audioProcessor;
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
    juce::TextButton loadPresetButton { "LOAD KIT" };
    juce::TextButton savePresetButton { "SAVE KIT" };
    juce::TextButton loadTabPresetButton { "LOAD TAB" };
    juce::TextButton saveTabPresetButton { "SAVE TAB" };
    juce::TextButton allNotesOffButton { "ALL NOTES OFF" };
    NeonMidiKeyboard keyboard;
    juce::Typeface::Ptr titleTypeface;
    TabLookAndFeel tabLookAndFeel;
    std::unique_ptr<juce::FileChooser> presetFileChooser;

    void choosePreset(bool save, bool currentTab);
    void savePreset(const juce::File& file, bool currentTab);
    void loadPreset(const juce::File& file, bool currentTab);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(FlogItKitAudioProcessorEditor)
};
