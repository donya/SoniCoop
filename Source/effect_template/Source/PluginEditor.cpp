#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    // Match the shared theme: near-black background, white labels, cyan title,
    // and the established pink accent for effects.
    const juce::Colour backgroundColour(0xff000000);
    const juce::Colour textColour(0xffe6e8ef);
    const juce::Colour accentColour(0xffff718a);
    const juce::Colour titleColour(0xff55c8e8);
}

EffectTemplateAudioProcessorEditor::EffectTemplateAudioProcessorEditor(
    EffectTemplateAudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor)
{
    // Embed the heading font with the project so this title does not depend on
    // which fonts happen to be installed on the user's system.
    titleTypeface = juce::Typeface::createSystemTypefaceFor(
        BinaryData::OrbitronBold_ttf, BinaryData::OrbitronBold_ttfSize);

    // Parameter IDs must match the IDs declared by the processor.
    configureControl(0, "TIME", "time", " s");
    configureControl(1, "FEEDBACK", "feedback", " %");
    sliders[0].setNumDecimalPlacesToDisplay(2);
    sliders[1].setNumDecimalPlacesToDisplay(1);
    setSize(400, 280);
}

void EffectTemplateAudioProcessorEditor::configureControl(
    size_t index, const juce::String& name, const juce::String& parameterID,
    const juce::String& suffix)
{
    // The label names the control; the slider shows and edits its value.
    auto& label = labels[index];
    label.setText(name, juce::dontSendNotification);
    label.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    label.setJustificationType(juce::Justification::centred);
    label.setColour(juce::Label::textColourId, textColour);
    addAndMakeVisible(label);

    // The .jucer resource declarations embed the shared SVG files in
    // BinaryData, so the control artwork is available in every build.
    const auto knobSvg = juce::String::fromUTF8(
        reinterpret_cast<const char*>(BinaryData::knob_slider_fixed_narrow_svg),
        BinaryData::knob_slider_fixed_narrow_svgSize);
    const auto scaleSvg = juce::String::fromUTF8(
        reinterpret_cast<const char*>(BinaryData::knob_scale_fixed_svg),
        BinaryData::knob_scale_fixed_svgSize);

    auto& slider = sliders[index];
    slider.setTextBoxFontSize(9.0f);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 16);
    slider.setColour(juce::Slider::textBoxTextColourId, textColour);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, backgroundColour);
    slider.setTextValueSuffix(suffix);
    // SvgRotarySlider paints the same reusable neon rotary used by the other
    // projects; only its accent color changes for this effect.
    if (!slider.setSvgAssets(knobSvg, scaleSvg, juce::Colours::black,
                             accentColour,
                             accentColour.withMultipliedBrightness(0.5f)))
        juce::Logger::writeToLog(
            "effect_template: failed to load SVG rotary slider artwork.");
    addAndMakeVisible(slider);

    attachments[index] = std::make_unique<
        juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, parameterID, slider);
}

void EffectTemplateAudioProcessorEditor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(backgroundColour);
    // Use the embedded Orbitron face for the heading, with a bold system-font
    // fallback if the resource cannot be loaded.
    const juce::Font titleFont = titleTypeface != nullptr
        ? juce::FontOptions(22.0f).withTypeface(titleTypeface)
        : juce::FontOptions(22.0f, juce::Font::bold);
    graphics.setFont(titleFont);
    graphics.setColour(titleColour);
    graphics.drawSingleLineText("EFFECT TEMPLATE", 24, 42);
    graphics.setColour(juce::Colour(0xff363d4a));
    graphics.drawLine(24.0f, 58.0f, 376.0f, 58.0f, 1.0f);

    // Draw the standard thin rounded group border and interrupt its top edge
    // under the "SINGLE DELAY" section title.
    const juce::Rectangle<float> groupBounds(24.0f, 78.0f, 352.0f, 176.0f);
    const juce::Font groupTitleFont(juce::FontOptions(10.0f, juce::Font::bold));
    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText(groupTitleFont, "SINGLE DELAY", 0.0f, 0.0f);
    const auto titleWidth =
        glyphs.getBoundingBox(0, glyphs.getNumGlyphs(), true).getWidth();

    graphics.setColour(accentColour.withAlpha(0.85f));
    graphics.drawRoundedRectangle(groupBounds, 8.0f, 1.2f);
    graphics.setColour(backgroundColour);
    graphics.fillRect(juce::Rectangle<float>(
        groupBounds.getX() + 10.0f, groupBounds.getY() - 7.0f,
        titleWidth + 12.0f, 14.0f));
    graphics.setColour(accentColour);
    graphics.setFont(groupTitleFont);
    graphics.drawText("SINGLE DELAY",
                      juce::Rectangle<float>(groupBounds.getX() + 16.0f,
                                             groupBounds.getY() - 8.0f,
                                             titleWidth, 16.0f),
                      juce::Justification::centredLeft);
}

void EffectTemplateAudioProcessorEditor::resized()
{
    // Keep the two controls balanced around the editor center. The slider
    // bounds include the rotary and the value-entry box underneath it.
    constexpr int controlWidth = 140;
    constexpr int sliderSize = 100;
    const auto centerX = getWidth() / 2;
    const std::array<int, 2> centers { centerX - 82, centerX + 82 };
    for (size_t index = 0; index < centers.size(); ++index)
    {
        labels[index].setBounds(centers[index] - controlWidth / 2, 98,
                                controlWidth, 18);
        sliders[index].setBounds(centers[index] - sliderSize / 2, 116,
                                 sliderSize, 124);
    }
}
