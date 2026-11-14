#include "SvgRotarySlider.h"

#include <cmath>

bool SvgRotarySliderLookAndFeel::setSvgAssets(
    const juce::String& knobSvg, const juce::String& scaleSvg,
    juce::Colour knobColour, juce::Colour indicatorColour, juce::Colour scaleColour,
    juce::Point<float> newKnobPivotProportion)
{
    auto newKnob = juce::Drawable::createFromSVGString(knobSvg);
    auto newScale = juce::Drawable::createFromSVGString(scaleSvg);
    if (newKnob == nullptr || newScale == nullptr)
        return false;

    newKnob->replaceColour(juce::Colours::black, indicatorColour);
    auto replacedKnobFill =
        newKnob->replaceColour(juce::Colour(0x524d4d4d), knobColour);
    if (! replacedKnobFill)
        replacedKnobFill =
            newKnob->replaceColour(juce::Colour(0xff4d4d4d), knobColour);
    if (! replacedKnobFill)
        return false;

    newScale->replaceColour(juce::Colour(0xffb3b3b3), scaleColour);

    knob = std::move(newKnob);
    scale = std::move(newScale);
    knobBaseColour = knobColour;
    knobFillColour = knobColour;
    knobEndColour = indicatorColour.withMultipliedBrightness(0.25f);
    knobPivotProportion = {
        juce::jlimit(0.0f, 1.0f, newKnobPivotProportion.x),
        juce::jlimit(0.0f, 1.0f, newKnobPivotProportion.y)
    };
    return true;
}

void SvgRotarySliderLookAndFeel::setColourZeroAtCentre(bool zeroAtCentre) noexcept
{
    colourZeroAtCentre = zeroAtCentre;
}

void SvgRotarySliderLookAndFeel::setTextBoxFontSize(float fontSize) noexcept
{
    textBoxFontSize = juce::jmax(1.0f, fontSize);
}

juce::Label* SvgRotarySliderLookAndFeel::createSliderTextBox(juce::Slider& slider)
{
    auto* label = LookAndFeel_V4::createSliderTextBox(slider);
    label->setFont(juce::Font(juce::FontOptions(textBoxFontSize)));
    return label;
}

void SvgRotarySliderLookAndFeel::drawRotarySlider(
    juce::Graphics& graphics, int x, int y, int width, int height,
    float sliderPosition, float rotaryStartAngle, float rotaryEndAngle,
    juce::Slider& slider)
{
    if (knob == nullptr || scale == nullptr)
    {
        LookAndFeel_V4::drawRotarySlider(graphics, x, y, width, height,
                                         sliderPosition, rotaryStartAngle,
                                         rotaryEndAngle, slider);
        return;
    }

    const auto side = static_cast<float>(juce::jmax(0, juce::jmin(width, height) - 4));
    if (side <= 0.0f)
        return;

    auto colourProgress = sliderPosition;
    if (colourZeroAtCentre)
    {
        const auto zeroPosition =
            static_cast<float>(slider.valueToProportionOfLength(0.0));
        const auto maximumDistance = juce::jmax(zeroPosition, 1.0f - zeroPosition);
        colourProgress = std::abs(sliderPosition - zeroPosition) / maximumDistance;
    }

    const auto fillProportion = juce::jlimit(
        0.0f, 1.0f, colourProgress / colourTransitionProportion);
    const auto targetKnobColour = knobBaseColour.interpolatedWith(
        knobEndColour, fillProportion);
    if (targetKnobColour != knobFillColour)
    {
        if (knob->replaceColour(knobFillColour, targetKnobColour))
            knobFillColour = targetKnobColour;
    }

    const juce::Rectangle<float> artwork(
        static_cast<float>(x) + (static_cast<float>(width) - side) * 0.5f,
        static_cast<float>(y) + (static_cast<float>(height) - side) * 0.5f,
        side, side);
    scale->drawWithin(graphics, artwork, juce::RectanglePlacement::centred, 1.0f);

    const auto angle = rotaryStartAngle
                     + sliderPosition * (rotaryEndAngle - rotaryStartAngle);
    const auto sourceBounds = knob->getDrawableBounds();
    if (sourceBounds.isEmpty())
    {
        LookAndFeel_V4::drawRotarySlider(graphics, x, y, width, height,
                                         sliderPosition, rotaryStartAngle,
                                         rotaryEndAngle, slider);
        return;
    }

    const auto sourceScale = juce::jmin(
        artwork.getWidth() / sourceBounds.getWidth(),
        artwork.getHeight() / sourceBounds.getHeight());
    const auto drawnWidth = sourceBounds.getWidth() * sourceScale;
    const auto drawnHeight = sourceBounds.getHeight() * sourceScale;
    const auto drawnX = artwork.getX() + (artwork.getWidth() - drawnWidth) * 0.5f;
    const auto drawnY = artwork.getY() + (artwork.getHeight() - drawnHeight) * 0.5f;
    const juce::Point<float> pivot(
        drawnX + knobPivotProportion.x * drawnWidth,
        drawnY + knobPivotProportion.y * drawnHeight);
    graphics.saveState();
    graphics.addTransform(juce::AffineTransform::rotation(angle, pivot.x, pivot.y));
    knob->drawWithin(graphics, artwork, juce::RectanglePlacement::centred, 1.0f);
    graphics.restoreState();
}

SvgRotarySlider::SvgRotarySlider()
{
    setLookAndFeel(&svgLookAndFeel);
    setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    setRotaryParameters(juce::degreesToRadians(225.0f),
                        juce::degreesToRadians(495.0f), true);
}

SvgRotarySlider::~SvgRotarySlider()
{
    setLookAndFeel(nullptr);
}

bool SvgRotarySlider::setSvgAssets(
    const juce::String& knobSvg, const juce::String& scaleSvg,
    juce::Colour knobColour, juce::Colour indicatorColour, juce::Colour scaleColour,
    juce::Point<float> knobPivotProportion)
{
    return svgLookAndFeel.setSvgAssets(knobSvg, scaleSvg,
                                       knobColour, indicatorColour, scaleColour,
                                       knobPivotProportion);
}

void SvgRotarySlider::setColourZeroAtCentre(bool zeroAtCentre) noexcept
{
    svgLookAndFeel.setColourZeroAtCentre(zeroAtCentre);
    repaint();
}

void SvgRotarySlider::setTextBoxFontSize(float fontSize) noexcept
{
    svgLookAndFeel.setTextBoxFontSize(fontSize);
}
