/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin editor.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "../../gui_resources/Source/NeonMidiKeyboard.h"
#include "../../gui_resources/Source/SvgRotarySlider.h"

//==============================================================================
/**
*/
class BroodyHenAudioProcessorEditor : public juce::AudioProcessorEditor,
                                          private juce::Timer
{
public:
    BroodyHenAudioProcessorEditor(BroodyHenAudioProcessor&);
    ~BroodyHenAudioProcessorEditor() override;

    //==============================================================================
    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    void updateModeButtonAvailability();

    class TickBoxLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        juce::Font getLabelFont(juce::Label&) override
        {
            return juce::Font(juce::FontOptions(12.375f));
        }

        juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override
        {
            return juce::Font(juce::FontOptions(
                juce::jmin(13.2f, static_cast<float>(buttonHeight) * 0.6f)));
        }

        void drawTickBox(juce::Graphics& graphics, juce::Component& component,
                         float x, float y, float width, float height, bool ticked,
                         bool isEnabled, bool, bool) override
        {
            const auto boxSize = juce::jmin(width, height, 19.8f);
            const auto box = juce::Rectangle<float>(
                x + (width - boxSize) * 0.5f, y + (height - boxSize) * 0.5f,
                boxSize, boxSize);
            auto colour = component.findColour(
                ticked ? juce::ToggleButton::tickColourId
                       : juce::ToggleButton::tickDisabledColourId);
            if (! isEnabled)
                colour = colour.withAlpha(0.45f);

            graphics.setColour(colour);
            graphics.drawRoundedRectangle(box, 2.0f, 2.475f);
            if (ticked)
            {
                graphics.drawLine(box.getX() + boxSize * 0.24f,
                                  box.getY() + boxSize * 0.52f,
                                  box.getX() + boxSize * 0.43f,
                                  box.getY() + boxSize * 0.72f, 2.75f);
                graphics.drawLine(box.getX() + boxSize * 0.43f,
                                  box.getY() + boxSize * 0.72f,
                                  box.getX() + boxSize * 0.79f,
                                  box.getY() + boxSize * 0.30f, 2.75f);
            }
        }

        void drawToggleButton(juce::Graphics& graphics, juce::ToggleButton& button,
                              bool highlighted, bool down) override
        {
            const auto fontSize = juce::jmin(
                12.375f, static_cast<float>(button.getHeight()) * 0.75f);
            const auto tickWidth = fontSize * 1.1f;
            drawTickBox(graphics, button, 4.0f,
                        (static_cast<float>(button.getHeight()) - tickWidth) * 0.5f,
                        tickWidth, tickWidth, button.getToggleState(),
                        button.isEnabled(), highlighted, down);
            graphics.setColour(button.findColour(juce::ToggleButton::textColourId));
            graphics.setFont(fontSize);
            if (! button.isEnabled())
                graphics.setOpacity(0.5f);
            graphics.drawFittedText(
                button.getButtonText(),
                button.getLocalBounds().withTrimmedLeft(
                    juce::roundToInt(tickWidth) + 10).withTrimmedRight(2),
                juce::Justification::centredLeft, 1);
        }
    };

    BroodyHenAudioProcessor& audioProcessor;

    juce::Label attackLabel, decayLabel, sustainLabel, releaseLabel;
    juce::Label fineTuneLabel, pulseWidthLabel, pitchRandomizationLabel, edgeRoundingLabel;
    juce::Label riseSlantLabel, fallSlantLabel, polyGlideLabel;
    juce::Label bendDepthLabel, modDepthLabel;
    juce::Label subOctaveLabel, subTwoOctavesLabel;
    juce::Label subOctavePhaseLabel, subTwoOctavesPhaseLabel;
    juce::Label masterVolumeLabel;
    juce::Label bitcrushDepthLabel, bitcrushRateLabel, bitcrushMixLabel;
    juce::Label fuzzDriveLabel, fuzzBiasLabel, fuzzMixLabel;
    juce::Label chorusRateLabel, chorusDepthLabel, chorusDetuneLabel, chorusMixLabel;
    SvgRotarySlider attackSlider, decaySlider, sustainSlider, releaseSlider;
    SvgRotarySlider fineTuneSlider, pulseWidthSlider, pitchRandomizationSlider, edgeRoundingSlider;
    SvgRotarySlider riseSlantSlider, fallSlantSlider, polyGlideSlider;
    SvgRotarySlider bendDepthSlider, modDepthSlider;
    SvgRotarySlider subOctaveSlider, subTwoOctavesSlider;
    SvgRotarySlider subOctavePhaseSlider, subTwoOctavesPhaseSlider;
    SvgRotarySlider masterVolumeSlider;
    SvgRotarySlider bitcrushDepthSlider, bitcrushRateSlider, bitcrushMixSlider;
    SvgRotarySlider fuzzDriveSlider, fuzzBiasSlider, fuzzMixSlider;
    SvgRotarySlider chorusRateSlider, chorusDepthSlider, chorusDetuneSlider, chorusMixSlider;
    juce::TextButton loadPatchButton { "LOAD PATCH" };
    juce::TextButton savePatchButton { "SAVE PATCH" };
    juce::TextButton randomizeAllButton { "RANDOMIZE ALL" };
    juce::TextButton randomizeOscButton { "RANDOMIZE OSC" };
    juce::TextButton randomizeEffectsButton { "RANDOMIZE EFFECTS" };
    juce::TextButton allNotesOffButton { "ALL NOTES OFF" };
    TickBoxLookAndFeel tickBoxLookAndFeel;
    juce::ToggleButton perfectSquareButton { "PERFECT SQUARE SUBS" };
    juce::ToggleButton monoModeButton { "MONO MODE" };
    juce::ToggleButton chorusBeforeEffectsButton { "CHORUS BEFORE FX" };
    juce::ToggleButton mpeModeButton { "MPE MODE" };
    juce::ToggleButton aftertouchToModWheelButton { "AFTERTOUCH TO MOD" };
    NeonMidiKeyboard keyboard;
    std::unique_ptr<juce::FileChooser> patchFileChooser;
    juce::Image henImage;
    juce::Typeface::Ptr titleTypeface;
    int henFlashHoldTicks = 0;
    float henFlashLevel = 0.0f;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attackAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> decayAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sustainAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> releaseAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> fineTuneAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pulseWidthAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> pitchRandomizationAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> edgeRoundingAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> riseSlantAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> fallSlantAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> subOctaveAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        subTwoOctavesAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        subOctavePhaseAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
        subTwoOctavesPhaseAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> polyGlideAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bendDepthAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> modDepthAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> masterVolumeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bitcrushDepthAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bitcrushRateAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bitcrushMixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> fuzzDriveAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> fuzzBiasAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> fuzzMixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> chorusRateAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> chorusDepthAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> chorusDetuneAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> chorusMixAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> perfectSquareAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> monoModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> chorusBeforeEffectsAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> mpeModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        aftertouchToModWheelAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(BroodyHenAudioProcessorEditor)
};
