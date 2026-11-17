#pragma once

#include <JuceHeader.h>
#include <array>
#include "PluginProcessor.h"
#include "../../gui_resources/Source/SvgRotarySlider.h"

class RooVerbAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit RooVerbAudioProcessorEditor(RooVerbAudioProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void configureControl(size_t index, const juce::String& name,
                          const juce::String& parameterID, juce::Colour colour,
                          const juce::String& suffix, const juce::String& knobSvg,
                          const juce::String& scaleSvg);

    RooVerbAudioProcessor& audioProcessor;
    juce::Typeface::Ptr titleTypeface;
    juce::Image rooVerbImage;
    std::array<juce::Label, 12> labels;
    std::array<SvgRotarySlider, 12> sliders;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 12>
        attachments;
    juce::TextButton loadPresetButton { "LOAD PRESET" };
    juce::TextButton savePresetButton { "SAVE PRESET" };
    juce::TextButton randomizeButton { "RANDOMIZE" };
    std::unique_ptr<juce::FileChooser> presetFileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RooVerbAudioProcessorEditor)
};
