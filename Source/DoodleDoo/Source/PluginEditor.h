#pragma once

#include <JuceHeader.h>
#include <array>
#include "PluginProcessor.h"
#include "../../gui_resources/Source/NeonMidiKeyboard.h"
#include "../../gui_resources/Source/SvgRotarySlider.h"

class DoodleDooAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit DoodleDooAudioProcessorEditor(DoodleDooAudioProcessor&);
    ~DoodleDooAudioProcessorEditor() override { setLookAndFeel(nullptr); }

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void timerCallback() override;

private:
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

        juce::Label* createSliderTextBox(juce::Slider& slider) override
        {
            auto* label = LookAndFeel_V4::createSliderTextBox(slider);
            label->setFont(juce::Font(juce::FontOptions(12.375f)));
            return label;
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
                juce::Justification::centredLeft, 10);
        }
    };

    void drawAt(juce::Point<float> position);
    void finishStroke();
    void updateProcessorWaveform();
    void updateModeButtonAvailability();
    void configureControl(juce::Label& label, SvgRotarySlider& slider,
                          const juce::String& text, juce::Colour colour,
                          const juce::String& knobSvg, const juce::String& scaleSvg);
    juce::Path makeWaveformPath(juce::Rectangle<float> bounds) const;
    juce::Path makeRawTracePath(juce::Rectangle<float> bounds) const;

    static constexpr size_t numEnvelopeControls = 4;
    static constexpr size_t numPitchControls = 5;
    static constexpr size_t numSubharmonicControls = 4;
    static constexpr size_t numEffectControls = 10;
    static constexpr size_t numSecondRowControls = 9;

    DoodleDooAudioProcessor& audioProcessor;
    juce::Typeface::Ptr titleTypeface;
    juce::Image roosterImage;
    DoodleDooAudioProcessor::WaveformSource waveformSource {};
    DoodleDooAudioProcessor::WaveformTrace waveformTrace;
    juce::Rectangle<float> waveformBounds;
    juce::Rectangle<float> adsrGraphBounds;
    std::array<juce::Label, numEnvelopeControls> envelopeLabels;
    std::array<SvgRotarySlider, numEnvelopeControls> envelopeSliders;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,
               numEnvelopeControls> envelopeAttachments;
    std::array<juce::Label, numPitchControls> pitchLabels;
    std::array<SvgRotarySlider, numPitchControls> pitchSliders;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,
               numPitchControls> pitchAttachments;
    std::array<juce::Label, numSubharmonicControls> subharmonicLabels;
    std::array<SvgRotarySlider, numSubharmonicControls> subharmonicSliders;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,
               numSubharmonicControls> subharmonicAttachments;
    std::array<juce::Label, numEffectControls> effectLabels;
    std::array<SvgRotarySlider, numEffectControls> effectSliders;
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>,
               numEffectControls> effectAttachments;
    juce::Slider splineDetailSlider;
    SvgRotarySlider masterVolumeSlider;
    juce::Label splineDetailLabel;
    juce::Label masterVolumeLabel;
    NeonMidiKeyboard keyboard;
    juce::TextButton clearButton { "CLEAR WAVE" };
    juce::TextButton loadPatchButton { "LOAD PRESET" };
    juce::TextButton savePatchButton { "SAVE PRESET" };
    juce::TextButton randomizeButton { "RANDOMIZE" };
    juce::TextButton allNotesOffButton { "ALL NOTES OFF" };
    TickBoxLookAndFeel tickBoxLookAndFeel;
    juce::ToggleButton chorusBeforeEffectsButton { "CHORUS BEFORE FX" };
    juce::ToggleButton monoModeButton { "MONO MODE" };
    juce::ToggleButton mpeModeButton { "MPE MODE" };
    juce::ToggleButton aftertouchToModWheelButton { "AFTERTOUCH TO MOD" };
    std::unique_ptr<juce::FileChooser> patchFileChooser;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> detailAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> volumeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        chorusBeforeEffectsAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> monoModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> mpeModeAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
        aftertouchToModWheelAttachment;
    int observedWaveformVersion = -1;
    int previousDrawIndex = -1;
    int roosterFlashHoldTicks = 0;
    float roosterFlashLevel = 0.0f;
    float previousDrawValue = 0.0f;
    bool drawing = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DoodleDooAudioProcessorEditor)
};
