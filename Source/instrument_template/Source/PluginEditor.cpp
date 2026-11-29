#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    // Shared semantic colors keep this minimal editor in the repo's visual
    // language: dark background, teal envelope controls, and cyan title.
    const juce::Colour backgroundColour(0xff000000);
    const juce::Colour textColour(0xffe6e8ef);
    const juce::Colour accentColour(0xff6bc5b4);
    const juce::Colour titleColour(0xff55c8e8);
}

InstrumentTemplateAudioProcessorEditor::InstrumentTemplateAudioProcessorEditor(
    InstrumentTemplateAudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor)
{
    // The font is embedded by the Projucer project, so the title looks the
    // same on machines that do not have Orbitron installed system-wide.
    titleTypeface = juce::Typeface::createSystemTypefaceFor(
        BinaryData::OrbitronBold_ttf, BinaryData::OrbitronBold_ttfSize);

    // These IDs must match createParameterLayout() in PluginProcessor.cpp.
    configureControl(0, "ATTACK", "attack", " s");
    configureControl(1, "RELEASE", "release", " s");
    sliders[0].setNumDecimalPlacesToDisplay(2);
    sliders[1].setNumDecimalPlacesToDisplay(2);
    setSize(400, 280);
}

void InstrumentTemplateAudioProcessorEditor::configureControl(
    size_t index, const juce::String& name, const juce::String& parameterID,
    const juce::String& suffix)
{
    // A Label provides the readable control name; the rotary slider provides
    // its editable value. The index selects the corresponding array members.
    auto& label = labels[index];
    label.setText(name, juce::dontSendNotification);
    label.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    label.setJustificationType(juce::Justification::centred);
    label.setColour(juce::Label::textColourId, textColour);
    addAndMakeVisible(label);

    // These SVG assets are embedded in BinaryData by the .jucer resource list.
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
    // SvgRotarySlider uses these assets to draw the repo's custom neon knob.
    if (!slider.setSvgAssets(knobSvg, scaleSvg, juce::Colours::black,
                             accentColour,
                             accentColour.withMultipliedBrightness(0.5f)))
        juce::Logger::writeToLog(
            "instrument_template: failed to load SVG rotary slider artwork.");
    addAndMakeVisible(slider);

    attachments[index] = std::make_unique<
        juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, parameterID, slider);
}

void InstrumentTemplateAudioProcessorEditor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(backgroundColour);
    // Fall back to a system bold face if the embedded heading font is missing.
    const juce::Font titleFont = titleTypeface != nullptr
        ? juce::FontOptions(22.0f).withTypeface(titleTypeface)
        : juce::FontOptions(22.0f, juce::Font::bold);
    graphics.setFont(titleFont);
    graphics.setColour(titleColour);
    graphics.drawSingleLineText("INSTRUMENT TEMPLATE", 24, 42);
    graphics.setColour(juce::Colour(0xff363d4a));
    graphics.drawLine(24.0f, 58.0f, 376.0f, 58.0f, 1.0f);

    // RooVerb-style group outline: knock the section title out of the top
    // border, then draw it inline in the envelope accent color.
    const juce::Rectangle<float> groupBounds(24.0f, 78.0f, 352.0f, 176.0f);
    const juce::Font groupTitleFont(juce::FontOptions(10.0f, juce::Font::bold));
    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText(groupTitleFont, "ASR ENVELOPE", 0.0f, 0.0f);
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
    graphics.drawText("ASR ENVELOPE",
                      juce::Rectangle<float>(groupBounds.getX() + 16.0f,
                                             groupBounds.getY() - 8.0f,
                                             titleWidth, 16.0f),
                      juce::Justification::centredLeft);
}

void InstrumentTemplateAudioProcessorEditor::resized()
{
    // Center one control on either side of the window's midpoint. Slider
    // bounds include the rotary graphic and its editable value text box.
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
