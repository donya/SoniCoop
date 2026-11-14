#pragma once

#include <JuceHeader.h>

class SvgRotarySliderLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    bool setSvgAssets(const juce::String& knobSvg, const juce::String& scaleSvg,
                      juce::Colour knobColour, juce::Colour indicatorColour,
                      juce::Colour scaleColour,
                      juce::Point<float> knobPivotProportion = { 0.5f, 0.5f });
    void setColourZeroAtCentre(bool zeroAtCentre) noexcept;
    void setTextBoxFontSize(float fontSize) noexcept;

    void drawRotarySlider(juce::Graphics& graphics, int x, int y, int width, int height,
                          float sliderPosition, float rotaryStartAngle,
                          float rotaryEndAngle, juce::Slider& slider) override;
    juce::Label* createSliderTextBox(juce::Slider& slider) override;

private:
    std::unique_ptr<juce::Drawable> knob;
    std::unique_ptr<juce::Drawable> scale;
    juce::Colour knobBaseColour;
    juce::Colour knobFillColour;
    juce::Colour knobEndColour;
    juce::Point<float> knobPivotProportion { 0.5f, 0.5f };
    float colourTransitionProportion = 0.1f;
    float textBoxFontSize = 15.0f;
    bool colourZeroAtCentre = false;
};

class SvgRotarySlider final : public juce::Slider
{
public:
    SvgRotarySlider();
    ~SvgRotarySlider() override;

    bool setSvgAssets(const juce::String& knobSvg, const juce::String& scaleSvg,
                      juce::Colour knobColour, juce::Colour indicatorColour,
                      juce::Colour scaleColour,
                      juce::Point<float> knobPivotProportion = { 0.5f, 0.5f });
    void setColourZeroAtCentre(bool zeroAtCentre) noexcept;
    void setTextBoxFontSize(float fontSize) noexcept;

private:
    SvgRotarySliderLookAndFeel svgLookAndFeel;
};
