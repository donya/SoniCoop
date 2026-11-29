#pragma once

#include <JuceHeader.h>
#include <array>
#include "PluginProcessor.h"
#include "../../gui_resources/Source/SvgRotarySlider.h"

class InstrumentTemplateAudioProcessorEditor final
    : public juce::AudioProcessorEditor
{
public:
    explicit InstrumentTemplateAudioProcessorEditor(
        InstrumentTemplateAudioProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    // Keep control creation in one helper so each slider receives the same
    // styling, parameter attachment, and layout setup.
    void configureControl(size_t index, const juce::String& name,
                          const juce::String& parameterID,
                          const juce::String& suffix);

    InstrumentTemplateAudioProcessor& audioProcessor;
    juce::Typeface::Ptr titleTypeface;
    std::array<juce::Label, 2> labels;
    std::array<SvgRotarySlider, 2> sliders;

    // Attachments bridge UI gestures and host automation to the APVTS.
    // They must outlive the controls they manage.
    std::array<std::unique_ptr<
        juce::AudioProcessorValueTreeState::SliderAttachment>, 2> attachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(
        InstrumentTemplateAudioProcessorEditor)
};
