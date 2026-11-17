#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "GUI\NeonMidiKeyboard.h"
#include "GUI\PluckyGraph.h"
#include "GUI\SvgRotarySlider.h"

#include <array>

class PluckyAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                         private juce::Timer
{
public:
    explicit PluckyAudioProcessorEditor(PluckyAudioProcessor&);
    ~PluckyAudioProcessorEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    class MixPreviewSliderLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        void drawLinearSliderThumb(juce::Graphics& graphics, int x, int y,
                                   int width, int height, float sliderPos,
                                   float minSliderPos, float maxSliderPos,
                                   juce::Slider::SliderStyle style,
                                   juce::Slider& slider) override
        {
            juce::ignoreUnused(x, width, minSliderPos, maxSliderPos, style);
            const auto thumbHeight = juce::jmin(16.0f, static_cast<float>(height));
            const auto thumbBounds = juce::Rectangle<float>(
                sliderPos - 12.0f, static_cast<float>(y)
                    + (static_cast<float>(height) - thumbHeight) * 0.5f,
                24.0f, thumbHeight);
            const auto thumbColour = slider.findColour(juce::Slider::thumbColourId);
            graphics.setColour(thumbColour);
            graphics.fillRoundedRectangle(thumbBounds, 2.0f);
            graphics.setColour(thumbColour.brighter(0.25f));
            graphics.drawRoundedRectangle(thumbBounds, 2.0f, 1.0f);
        }

        int getSliderThumbRadius(juce::Slider&) override
        {
            return 12;
        }
    };

    class ChorusOrderToggleLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        void drawToggleButton(juce::Graphics& graphics, juce::ToggleButton& button,
                              bool highlighted, bool pressed) override
        {
            juce::ignoreUnused(pressed);
            const auto boxSize = juce::jmin(
                14.0f, static_cast<float>(button.getHeight()) * 0.72f);
            drawTickBox(graphics, button, 4.0f,
                        (static_cast<float>(button.getHeight()) - boxSize) * 0.5f,
                        boxSize, boxSize, button.getToggleState(), button.isEnabled(),
                        highlighted, pressed);

            graphics.setColour(button.findColour(juce::ToggleButton::textColourId));
            graphics.setFont(juce::Font(juce::FontOptions(11.0f)));
            graphics.drawFittedText(
                button.getButtonText(),
                button.getLocalBounds().withTrimmedLeft(30).withTrimmedRight(2),
                juce::Justification::centredLeft, 1);
        }

        void drawTickBox(juce::Graphics& graphics, juce::Component& component,
                         float x, float y, float width, float height, bool ticked,
                         bool enabled, bool highlighted, bool pressed) override
        {
            juce::ignoreUnused(pressed);
            const juce::Rectangle<float> bounds(x, y, width, height);
            const auto colour = component.findColour(
                enabled ? juce::ToggleButton::tickColourId
                        : juce::ToggleButton::tickDisabledColourId);

            graphics.setColour(juce::Colour(0xff10141b));
            graphics.fillRoundedRectangle(bounds, 2.0f);
            graphics.setColour(highlighted ? colour.brighter(0.3f) : colour);
            graphics.drawRoundedRectangle(bounds.reduced(0.5f), 2.0f, 2.4f);

            if (ticked)
            {
                juce::Path tick;
                tick.startNewSubPath(bounds.getX() + 3.2f, bounds.getCentreY());
                tick.lineTo(bounds.getX() + 5.7f, bounds.getBottom() - 3.0f);
                tick.lineTo(bounds.getRight() - 2.5f, bounds.getY() + 3.0f);
                graphics.strokePath(
                    tick, juce::PathStrokeType(2.4f, juce::PathStrokeType::curved,
                                               juce::PathStrokeType::rounded));
            }
        }
    };

    void timerCallback() override;
    void showPresetChooser(bool save);

    static constexpr size_t numWaveformControls = 5;
    static constexpr size_t numVolumeControls = 9;
    static constexpr size_t numEnvelopeControls = 7;
    static constexpr size_t numEffectControls = 10;
    static constexpr size_t numPitchControls = 13;
    static constexpr size_t numControls =
        numWaveformControls + numVolumeControls + numEnvelopeControls
        + numEffectControls + numPitchControls;
    PluckyAudioProcessor& audioProcessor;
    juce::Typeface::Ptr titleTypeface;
    std::array<juce::Label, numControls> controlLabels;
    std::array<SvgRotarySlider, numControls> controlSliders;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,
               numControls> controlAttachments;
    std::array<PluckyGraph, 8> graphs {
        PluckyGraph(PluckyGraph::Type::mixed),
        PluckyGraph(PluckyGraph::Type::sine),
        PluckyGraph(PluckyGraph::Type::sawtooth),
        PluckyGraph(PluckyGraph::Type::square),
        PluckyGraph(PluckyGraph::Type::sineVolume),
        PluckyGraph(PluckyGraph::Type::sawVolume),
        PluckyGraph(PluckyGraph::Type::squareVolume),
        PluckyGraph(PluckyGraph::Type::envelope)
    };
    MixPreviewSliderLookAndFeel mixPreviewSliderLookAndFeel;
    juce::Slider mixPreviewTimeSlider;
    juce::Label mixPreviewTimeLabel;
    juce::ImageComponent roosterImageComponent;
    std::array<juce::Label, 3> effectGroupLabels;
    ChorusOrderToggleLookAndFeel chorusOrderToggleLookAndFeel;
    juce::ToggleButton chorusBeforeEffectsButton;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        chorusBeforeEffectsAttachment;
    juce::TextButton loadPresetButton { "LOAD PRESET" };
    juce::TextButton savePresetButton { "SAVE PRESET" };
    juce::TextButton randomizeAllButton { "RANDOMIZE ALL" };
    juce::TextButton randomizeOscillatorsButton { "RANDOMIZE OSCILLATORS" };
    juce::TextButton randomizeAdsrButton { "RANDOMIZE ADSR+" };
    juce::TextButton randomizeEffectsButton { "RANDOMIZE EFFECTS" };
    juce::TextButton allNotesOffButton { "ALL NOTES OFF" };
    std::unique_ptr<juce::FileChooser> presetFileChooser;
    NeonMidiKeyboard keyboard;
    float roosterFlashLevel = 0.0f;
    int roosterFlashHoldTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PluckyAudioProcessorEditor)
};
