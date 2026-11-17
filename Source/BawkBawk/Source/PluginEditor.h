#pragma once

#include <JuceHeader.h>
#include <array>
#include "PluginProcessor.h"
#include "../../gui_resources/Source/SvgRotarySlider.h"

class BawkBawkAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     private juce::Timer
{
public:
    explicit BawkBawkAudioProcessorEditor(BawkBawkAudioProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void configureKnob(juce::Label& label, SvgRotarySlider& slider,
                       const juce::String& text, juce::Colour colour,
                       const juce::String& suffix, const juce::String& knobSvg,
                       const juce::String& scaleSvg);
    void choosePresetFile(bool save);
    void timerCallback() override;

    BawkBawkAudioProcessor& audioProcessor;
    juce::Typeface::Ptr titleTypeface;
    juce::Image henDelayImage;
    juce::TextButton loadPresetButton { "LOAD PRESET" };
    juce::TextButton savePresetButton { "SAVE PRESET" };
    juce::TextButton randomizeButton { "RANDOMIZE" };
    juce::ToggleButton lockStereoButton { "LOCK STEREO" };
    juce::ToggleButton useHostTempoButton { "USE DAW TEMPO" };
    juce::Label manualTempoLabel, tempoStatusLabel;
    juce::Slider manualTempoSlider;
    std::array<juce::Label, 2> initialDivisionLabels, repeatDivisionLabels;
    std::array<juce::Label, 2> feedbackLabels, panLabels;
    std::array<juce::ComboBox, 2> initialDivisionBoxes, repeatDivisionBoxes;
    std::array<SvgRotarySlider, 2> feedbackSliders, panSliders;
    juce::Label mixLabel, masterVolumeLabel;
    SvgRotarySlider mixSlider, masterVolumeSlider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        lockStereoAttachment, useHostTempoAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        manualTempoAttachment, mixAttachment, masterVolumeAttachment;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>, 2>
        initialDivisionAttachments, repeatDivisionAttachments;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 2>
        feedbackAttachments, panAttachments;
    std::unique_ptr<juce::FileChooser> presetFileChooser;
    bool previousLockStereoState = false;
    bool lockStereoStateInitialized = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BawkBawkAudioProcessorEditor)
};
