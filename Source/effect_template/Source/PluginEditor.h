#pragma once

#include <JuceHeader.h>
#include <array>
#include "PluginProcessor.h"
#include "../../gui_resources/Source/SvgRotarySlider.h"

class EffectTemplateAudioProcessorEditor final
    : public juce::AudioProcessorEditor
{
public:
    explicit EffectTemplateAudioProcessorEditor(EffectTemplateAudioProcessor&);
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    // Shared helper keeps the two controls visually consistent and connects
    // each widget to the matching parameter ID.
    void configureControl(size_t index, const juce::String& name,
                          const juce::String& parameterID,
                          const juce::String& suffix);

    EffectTemplateAudioProcessor& audioProcessor;
    juce::Typeface::Ptr titleTypeface;
    std::array<juce::Label, 2> labels;
    std::array<SvgRotarySlider, 2> sliders;

    // Attachments relay slider changes to the host parameter tree and reflect
    // automation changes back into the controls.
    std::array<std::unique_ptr<
        juce::AudioProcessorValueTreeState::SliderAttachment>, 2> attachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(
        EffectTemplateAudioProcessorEditor)
};
