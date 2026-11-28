#pragma once

#include <JuceHeader.h>
#include <array>
#include <vector>
#include "PluginProcessor.h"
#include "../../gui_resources/Source/NeonMidiKeyboard.h"
#include "../../gui_resources/Source/SvgRotarySlider.h"

class SineDistortionGraph final : public juce::Component
{
public:
    void setWaveColour(juce::Colour colour);
    void setDistortion(float percent);
    void paint(juce::Graphics&) override;

private:
    juce::Colour waveColour;
    float distortion = 0.0f;
};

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
    std::array<SvgRotarySlider, 44> sliders;
    std::array<juce::Label, 44> labels;
    std::array<SineDistortionGraph, 4> distortionGraphs;
    std::unique_ptr<juce::LookAndFeel> buttonLookAndFeel;
    juce::TextButton loadPresetButton { "LOAD PRESET" };
    juce::TextButton savePresetButton { "SAVE PRESET" };
    juce::TextButton randomizeAllButton { "RANDOMIZE" };
    juce::TextButton randomizeOscFmButton { "RANDOMIZE OSC&FM" };
    juce::TextButton randomizeAdsrButton { "RANDOMIZE ADSR+" };
    juce::TextButton randomizeEffectsButton { "RANDOMIZE EFFECTS" };
    juce::TextButton resetButton { "RESET" };
    juce::TextButton allNotesOffButton { "ALL NOTES OFF" };
    juce::ToggleButton chorusBeforeEffectsButton { "CHORUS BEFORE FX" };
    juce::ToggleButton processSustainButton { "Process Sustain" };
    std::unique_ptr<juce::FileChooser> presetFileChooser;
    NeonMidiKeyboard keyboard;
    juce::Typeface::Ptr titleTypeface;
    juce::Image cluckeyArtwork;
    int cluckeyFlashHoldTicks = 0;
    float cluckeyFlashLevel = 0.0f;
    std::vector<std::unique_ptr<
        juce::AudioProcessorValueTreeState::SliderAttachment>> attachments;
    std::unique_ptr<
        juce::AudioProcessorValueTreeState::ButtonAttachment> chorusOrderAttachment;
    std::unique_ptr<
        juce::AudioProcessorValueTreeState::ButtonAttachment> processSustainAttachment;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ClucKeyAudioProcessorEditor)
};
