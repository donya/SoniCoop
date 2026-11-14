#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    const juce::Colour backgroundColour(0xff000000);
    const juce::Colour gridColour(0xff363d4a);
    const juce::Colour textColour(0xffe8ebf2);
    const juce::Colour spaceColour(0xff55d68b);
    const juce::Colour decayColour(0xfff778a1);
    const juce::Colour dampingColour(0xffffc247);
    const juce::Colour mixColour(0xfff778a1);
    const juce::Colour masterColour(0xff55c8e8);
}

RooVerbAudioProcessorEditor::RooVerbAudioProcessorEditor(
    RooVerbAudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor)
{
    const auto knobSvg = juce::String::fromUTF8(
        reinterpret_cast<const char*>(BinaryData::knob_slider_fixed_narrow_svg),
        BinaryData::knob_slider_fixed_narrow_svgSize);
    const auto scaleSvg = juce::String::fromUTF8(
        reinterpret_cast<const char*>(BinaryData::knob_scale_fixed_svg),
        BinaryData::knob_scale_fixed_svgSize);

    configureControl(0, "MASTER DECAY", "decayTime", spaceColour, " s", knobSvg, scaleSvg);
    configureControl(1, "ROOM SIZE", "roomSize", spaceColour, " %", knobSvg, scaleSvg);
    configureControl(2, "PRE-DELAY", "preDelay", spaceColour, " ms", knobSvg, scaleSvg);
    configureControl(3, "DAMPING", "damping", dampingColour, " %", knobSvg, scaleSvg);
    configureControl(4, "DIFFUSION", "diffusion", spaceColour, " %", knobSvg, scaleSvg);
    configureControl(5, "INPUT LOW CUT", "inputHighPass", dampingColour, "", knobSvg, scaleSvg);
    configureControl(6, "TAIL LOW CUT", "feedbackHighPass", dampingColour, "", knobSvg, scaleSvg);
    configureControl(7, "MID DECAY", "midDecay", decayColour, " %", knobSvg, scaleSvg);
    configureControl(8, "HIGH DECAY", "highDecay", decayColour, " %", knobSvg, scaleSvg);
    configureControl(9, "STEREO WIDTH", "stereoWidth", spaceColour, " %", knobSvg, scaleSvg);
    configureControl(10, "DRY / WET", "mix", masterColour, " %", knobSvg, scaleSvg);
    configureControl(11, "MASTER VOLUME", "masterVolume", masterColour, " %", knobSvg, scaleSvg);
    sliders[7].setTooltip(
        "Mid-band reverb decay relative to Master Decay. 100% matches the main decay time.");
    sliders[8].setTooltip(
        "High-band reverb decay relative to Master Decay. 100% matches the main decay time.");

    sliders[0].setNumDecimalPlacesToDisplay(2);
    sliders[1].setNumDecimalPlacesToDisplay(1);
    sliders[2].setNumDecimalPlacesToDisplay(1);
    for (size_t index = 3; index < sliders.size(); ++index)
        sliders[index].setNumDecimalPlacesToDisplay(1);

    for (size_t index : { size_t(5), size_t(6) })
    {
        sliders[index].textFromValueFunction = [](double value)
        {
            return value < 1.0 ? juce::String("OFF")
                               : juce::String(juce::roundToInt(value)) + " Hz";
        };
        sliders[index].valueFromTextFunction = [](const juce::String& text)
        {
            return text.trim().equalsIgnoreCase("OFF") ? 0.0 : text.getDoubleValue();
        };
    }

    const auto buttonTextColour = textColour;
    for (auto* button : { &loadPresetButton, &savePresetButton, &randomizeButton })
    {
        button->setColour(juce::TextButton::textColourOffId, buttonTextColour);
        addAndMakeVisible(*button);
    }
    loadPresetButton.setColour(juce::TextButton::buttonColourId,
                               juce::Colour(0xff30343e));
    savePresetButton.setColour(juce::TextButton::buttonColourId,
                               juce::Colour(0xff30343e));
    randomizeButton.setColour(juce::TextButton::buttonColourId,
                              juce::Colour(0xff7a252c));

    loadPresetButton.onClick = [this]
    {
        presetFileChooser = std::make_unique<juce::FileChooser>(
            "Load RooVerb Preset",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
            "*.rvpreset;*.cvpreset");
        const juce::Component::SafePointer<RooVerbAudioProcessorEditor> safeThis(this);
        presetFileChooser->launchAsync(
            juce::FileBrowserComponent::openMode
                | juce::FileBrowserComponent::canSelectFiles,
            [safeThis](const juce::FileChooser& chooser)
            {
                if (safeThis == nullptr)
                    return;

                const auto file = chooser.getResult();
                if (file == juce::File{})
                    return;

                juce::String errorMessage;
                if (! safeThis->audioProcessor.loadPreset(file, errorMessage))
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Preset Load Failed", errorMessage);
            });
    };
    savePresetButton.onClick = [this]
    {
        presetFileChooser = std::make_unique<juce::FileChooser>(
            "Save RooVerb Preset",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                .getChildFile("RooVerb.rvpreset"),
            "*.rvpreset");
        const juce::Component::SafePointer<RooVerbAudioProcessorEditor> safeThis(this);
        presetFileChooser->launchAsync(
            juce::FileBrowserComponent::saveMode
                | juce::FileBrowserComponent::canSelectFiles
                | juce::FileBrowserComponent::warnAboutOverwriting,
            [safeThis](const juce::FileChooser& chooser)
            {
                if (safeThis == nullptr)
                    return;

                auto file = chooser.getResult();
                if (file == juce::File{})
                    return;
                if (! file.getFileExtension().equalsIgnoreCase(".rvpreset"))
                    file = file.withFileExtension(".rvpreset");

                juce::String errorMessage;
                if (! safeThis->audioProcessor.savePreset(file, errorMessage))
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon,
                        "Preset Save Failed", errorMessage);
            });
    };
    randomizeButton.onClick = [this] { audioProcessor.randomizeParameters(); };

    setSize(800, 556);
}

void RooVerbAudioProcessorEditor::configureControl(
    size_t index, const juce::String& name, const juce::String& parameterID,
    juce::Colour colour, const juce::String& suffix, const juce::String& knobSvg,
    const juce::String& scaleSvg)
{
    auto& label = labels[index];
    label.setText(name, juce::dontSendNotification);
    label.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    label.setJustificationType(juce::Justification::centred);
    label.setColour(juce::Label::textColourId, colour);
    addAndMakeVisible(label);

    auto& slider = sliders[index];
    slider.setTextBoxFontSize(9.0f);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 16);
    slider.setColour(juce::Slider::textBoxTextColourId, textColour);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, backgroundColour);
    if (! slider.setSvgAssets(knobSvg, scaleSvg, juce::Colours::black, colour,
                              colour.withMultipliedBrightness(0.5f).withAlpha(0.75f)))
        juce::Logger::writeToLog("RooVerb: failed to load SVG rotary slider artwork.");
    slider.setTextValueSuffix(suffix);
    addAndMakeVisible(slider);
    attachments[index] =
        std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, parameterID, slider);
}

void RooVerbAudioProcessorEditor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(backgroundColour);
    graphics.setColour(textColour);
    graphics.setFont(juce::FontOptions(24.0f, juce::Font::bold));
    graphics.drawText("ROOVERB", 28, 14, 300, 32, juce::Justification::centredLeft);
    graphics.setColour(mixColour);
    graphics.setFont(juce::FontOptions(9.0f, juce::Font::bold));
    graphics.drawText("EIGHT-LINE FEEDBACK DELAY NETWORK", 30, 44, 360, 16,
                      juce::Justification::centredLeft);
    graphics.setColour(gridColour);
    graphics.drawLine(24.0f, 68.0f, static_cast<float>(getWidth() - 24), 68.0f, 1.0f);

    const auto drawGroupBox = [&graphics](juce::Rectangle<float> bounds,
                                          juce::Colour colour,
                                          const juce::String& title)
    {
        const juce::Font titleFont(juce::FontOptions(10.0f, juce::Font::bold));
        juce::GlyphArrangement titleGlyphs;
        titleGlyphs.addLineOfText(titleFont, title, 0.0f, 0.0f);
        const auto titleWidth = titleGlyphs
            .getBoundingBox(0, titleGlyphs.getNumGlyphs(), true).getWidth();
        graphics.setColour(colour.withAlpha(0.85f));
        graphics.drawRoundedRectangle(bounds, 8.0f, 1.2f);
        graphics.setColour(backgroundColour);
        graphics.fillRect(juce::Rectangle<float>(
            bounds.getX() + 10.0f, bounds.getY() - 7.0f, titleWidth + 12.0f, 14.0f));
        graphics.setColour(colour);
        graphics.setFont(titleFont);
        graphics.drawText(title, juce::Rectangle<float>(
                              bounds.getX() + 16.0f, bounds.getY() - 8.0f,
                              titleWidth, 16.0f),
                          juce::Justification::centredLeft);
    };

    const auto columnBounds = [this](int top, int columnCount,
                                     int firstColumn, int groupColumnCount,
                                     int rowHeight)
    {
        const auto availableWidth = getWidth() - 48;
        const auto left = 24 + firstColumn * availableWidth / columnCount;
        const auto right = 24
            + (firstColumn + groupColumnCount) * availableWidth / columnCount;
        return juce::Rectangle<float>(
            static_cast<float>(left + 2), static_cast<float>(top),
            static_cast<float>(right - left - 4), static_cast<float>(rowHeight));
    };

    drawGroupBox(columnBounds(82, 5, 0, 5, 138), spaceColour, "SPACE");
    drawGroupBox(columnBounds(236, 5, 0, 3, 138), dampingColour, "FILTERS");
    drawGroupBox(columnBounds(236, 5, 3, 2, 138), decayColour, "BAND DECAY");
    drawGroupBox(columnBounds(390, 5, 0, 2, 138), masterColour, "MIX & MASTER");
}

void RooVerbAudioProcessorEditor::resized()
{
    const auto width = getWidth();
    constexpr int buttonWidth = 96;
    constexpr int buttonGap = 8;
    const auto buttonStartX = width - 24 - 3 * buttonWidth - 2 * buttonGap;
    loadPresetButton.setBounds(buttonStartX, 22, buttonWidth, 26);
    savePresetButton.setBounds(buttonStartX + buttonWidth + buttonGap,
                               22, buttonWidth, 26);
    randomizeButton.setBounds(buttonStartX + 2 * (buttonWidth + buttonGap),
                              22, buttonWidth, 26);

    constexpr int labelWidth = 110;
    constexpr int controlSize = 84;
    constexpr int rowControlOffset = 38;
    const auto placeControls = [this, width, labelWidth, rowControlOffset](
                                   const size_t* controlIndices, int controlCount,
                                   int rowTop, int sliderSize)
    {
        const auto availableWidth = width - 48;
        for (int column = 0; column < controlCount; ++column)
        {
            const auto left = 24 + column * availableWidth / 5;
            const auto right = 24 + (column + 1) * availableWidth / 5;
            const auto centre = (left + right) / 2;
            const auto controlIndex = controlIndices[column];
            labels[controlIndex].setBounds(
                centre - labelWidth / 2, rowTop + 16, labelWidth, 18);
            sliders[controlIndex].setBounds(
                centre - sliderSize / 2, rowTop + rowControlOffset,
                sliderSize, sliderSize);
        }
    };
    constexpr std::array<size_t, 5> spaceControlIndices { 1, 2, 4, 0, 9 };
    constexpr std::array<size_t, 5> filterControlIndices { 3, 5, 6, 7, 8 };
    constexpr std::array<size_t, 2> mixControlIndices { 10, 11 };
    placeControls(spaceControlIndices.data(),
                  static_cast<int>(spaceControlIndices.size()), 82, controlSize);
    placeControls(filterControlIndices.data(),
                  static_cast<int>(filterControlIndices.size()), 236, controlSize);
    placeControls(mixControlIndices.data(),
                  static_cast<int>(mixControlIndices.size()), 390, controlSize);
}
