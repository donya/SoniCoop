#pragma once

#include <JuceHeader.h>
#include <array>
#include <vector>
#include "PluginProcessor.h"
#include "../../gui_resources/Source/NeonMidiKeyboard.h"
#include "../../gui_resources/Source/SvgRotarySlider.h"

class ClucKeyAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                          private juce::Timer
{
public:
    explicit ClucKeyAudioProcessorEditor(ClucKeyAudioProcessor&);
    ~ClucKeyAudioProcessorEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void configureSlider(SvgRotarySlider&, const char*, const char*, const char*,
                         juce::Colour);
    void showPresetChooser(bool save);

    ClucKeyAudioProcessor& audioProcessor;
    std::array<SvgRotarySlider, 39> sliders;
    std::array<juce::Label, 39> labels;
    juce::TextButton loadPresetButton { "LOAD PRESET" };
    juce::TextButton savePresetButton { "SAVE PRESET" };
    juce::TextButton randomizeAllButton { "RANDOMIZE" };
    juce::TextButton randomizeOscFmButton { "RANDOMIZE OSC&FM" };
    juce::TextButton randomizeAdsrButton { "RANDOMIZE ADSR+" };
    juce::TextButton randomizeEffectsButton { "RANDOMIZE EFFECTS" };
    juce::TextButton resetButton { "RESET" };
    juce::TextButton allNotesOffButton { "ALL NOTES OFF" };
    juce::ToggleButton chorusBeforeEffectsButton { "CHORUS BEFORE FX" };
    std::unique_ptr<juce::FileChooser> presetFileChooser;
    NeonMidiKeyboard keyboard;
    juce::Typeface::Ptr titleTypeface;
    std::vector<std::unique_ptr<
        juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    std::unique_ptr<
        juce::AudioProcessorValueTreeState::ButtonAttachment> chorusOrderAttachment;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ClucKeyAudioProcessorEditor)
};
