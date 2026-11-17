#include "PluginEditor.h"
#include "BinaryData.h"
#include "../../Effects/Source/TempoSync.h"

namespace
{
    const juce::Colour backgroundColour(0xff000000);
    const juce::Colour panelColour(0xff111720);
    const juce::Colour gridColour(0xff363d4a);
    const juce::Colour textColour(0xffe8ebf2);
    const juce::Colour tempoColour(0xff55d68b);
    const juce::Colour leftColour(0xffffc247);
    const juce::Colour rightColour(0xff9b8cff);
    const juce::Colour masterColour(0xff55c8e8);
}

BawkBawkAudioProcessorEditor::BawkBawkAudioProcessorEditor(
    BawkBawkAudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor),
      henDelayImage(juce::ImageCache::getFromMemory(
          BinaryData::hendelay_jpg, BinaryData::hendelay_jpgSize))
{
    titleTypeface = juce::Typeface::createSystemTypefaceFor(
        BinaryData::OrbitronBold_ttf, BinaryData::OrbitronBold_ttfSize);
    if (titleTypeface == nullptr)
        juce::Logger::writeToLog("BawkBawk: failed to load embedded Orbitron font.");

    if (henDelayImage.isNull())
        juce::Logger::writeToLog("BawkBawk: failed to load artwork.");

    const auto knobSvg = juce::String::fromUTF8(
        reinterpret_cast<const char*>(BinaryData::knob_slider_fixed_narrow_svg),
        BinaryData::knob_slider_fixed_narrow_svgSize);
    const auto scaleSvg = juce::String::fromUTF8(
        reinterpret_cast<const char*>(BinaryData::knob_scale_fixed_svg),
        BinaryData::knob_scale_fixed_svgSize);

    manualTempoLabel.setText("MANUAL BPM", juce::dontSendNotification);
    manualTempoLabel.setJustificationType(juce::Justification::centredLeft);
    manualTempoLabel.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    manualTempoLabel.setColour(juce::Label::textColourId, tempoColour);
    addAndMakeVisible(manualTempoLabel);

    manualTempoSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    manualTempoSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 78, 22);
    manualTempoSlider.setColour(juce::Slider::textBoxTextColourId, textColour);
    manualTempoSlider.setColour(juce::Slider::textBoxBackgroundColourId, panelColour);
    manualTempoSlider.setColour(juce::Slider::trackColourId, tempoColour);
    manualTempoSlider.setColour(juce::Slider::thumbColourId, tempoColour);
    manualTempoSlider.setTextValueSuffix(" BPM");
    manualTempoSlider.setNumDecimalPlacesToDisplay(1);
    manualTempoSlider.setTooltip(
        "Used when DAW tempo sync is off or the host does not provide a tempo.");
    addAndMakeVisible(manualTempoSlider);
    manualTempoAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, "manualTempo", manualTempoSlider);

    useHostTempoButton.setColour(juce::ToggleButton::textColourId, textColour);
    useHostTempoButton.setColour(juce::ToggleButton::tickColourId, tempoColour);
    useHostTempoButton.setColour(juce::ToggleButton::tickDisabledColourId,
                                 gridColour);
    useHostTempoButton.setTooltip(
        "Follow the DAW tempo; manual BPM is used if the host tempo is unavailable.");
    addAndMakeVisible(useHostTempoButton);
    useHostTempoAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            audioProcessor.parameters, "useHostTempo", useHostTempoButton);

    lockStereoButton.setColour(juce::ToggleButton::textColourId, textColour);
    lockStereoButton.setColour(juce::ToggleButton::tickColourId, rightColour);
    lockStereoButton.setColour(juce::ToggleButton::tickDisabledColourId,
                               gridColour);
    lockStereoButton.setTooltip(
        "Use the left timing and feedback settings for both channels; keep wet echoes hard-panned.");
    addAndMakeVisible(lockStereoButton);
    lockStereoAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            audioProcessor.parameters, "lockStereo", lockStereoButton);

    for (auto* button : { &loadPresetButton, &savePresetButton, &randomizeButton })
    {
        button->setColour(juce::TextButton::buttonColourId, juce::Colour(0xff30343e));
        button->setColour(juce::TextButton::textColourOffId, textColour);
        addAndMakeVisible(*button);
    }
    randomizeButton.setColour(juce::TextButton::buttonColourId,
                              juce::Colour(0xff7a252c));
    loadPresetButton.onClick = [this] { choosePresetFile(false); };
    savePresetButton.onClick = [this] { choosePresetFile(true); };
    randomizeButton.onClick = [this] { audioProcessor.randomizeParameters(); };

    tempoStatusLabel.setJustificationType(juce::Justification::centredRight);
    tempoStatusLabel.setColour(juce::Label::textColourId, tempoColour);
    tempoStatusLabel.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    addAndMakeVisible(tempoStatusLabel);

    const auto divisions = JuceTest1::TempoSync::getDivisionNames();
    for (size_t channel = 0; channel < 2; ++channel)
    {
        const bool left = channel == 0;
        const auto colour = left ? leftColour : rightColour;
        const auto prefix = left ? "left" : "right";
        initialDivisionLabels[channel].setText(
            "INITIAL DELAY", juce::dontSendNotification);
        repeatDivisionLabels[channel].setText(
            "REPEAT DELAY", juce::dontSendNotification);
        feedbackLabels[channel].setText("FEEDBACK", juce::dontSendNotification);
        panLabels[channel].setText("PAN", juce::dontSendNotification);

        for (auto* label : { &initialDivisionLabels[channel],
                             &repeatDivisionLabels[channel],
                             &feedbackLabels[channel], &panLabels[channel] })
        {
            label->setFont(juce::FontOptions(11.0f, juce::Font::bold));
            label->setJustificationType(juce::Justification::centred);
            label->setColour(juce::Label::textColourId, colour);
            addAndMakeVisible(*label);
        }

        const auto configureDivisionBox = [this, &divisions, colour](
                                              juce::ComboBox& divisionBox)
        {
            divisionBox.addItemList(divisions, 1);
            divisionBox.setColour(juce::ComboBox::backgroundColourId, panelColour);
            divisionBox.setColour(juce::ComboBox::textColourId, textColour);
            divisionBox.setColour(juce::ComboBox::outlineColourId,
                                  colour.withAlpha(0.65f));
            divisionBox.setColour(juce::ComboBox::arrowColourId, colour);
            addAndMakeVisible(divisionBox);
        };
        configureDivisionBox(initialDivisionBoxes[channel]);
        configureDivisionBox(repeatDivisionBoxes[channel]);
        initialDivisionBoxes[channel].setTooltip(
            "Tempo division from the dry input to the first echo.");
        repeatDivisionBoxes[channel].setTooltip(
            "Tempo division between subsequent echoes.");
        initialDivisionAttachments[channel] =
            std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                audioProcessor.parameters, prefix + juce::String("Division"),
                initialDivisionBoxes[channel]);
        repeatDivisionAttachments[channel] =
            std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
                audioProcessor.parameters, prefix + juce::String("RepeatDivision"),
                repeatDivisionBoxes[channel]);

        configureKnob(feedbackLabels[channel], feedbackSliders[channel],
                      "FEEDBACK", colour, " %", knobSvg, scaleSvg);
        configureKnob(panLabels[channel], panSliders[channel],
                      "PAN", colour, " %", knobSvg, scaleSvg);
        panSliders[channel].setColourZeroAtCentre(true);
        feedbackAttachments[channel] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.parameters, prefix + juce::String("Feedback"),
                feedbackSliders[channel]);
        panAttachments[channel] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.parameters, prefix + juce::String("Pan"),
                panSliders[channel]);
    }

    configureKnob(mixLabel, mixSlider, "DRY / WET", masterColour, " %",
                  knobSvg, scaleSvg);
    configureKnob(masterVolumeLabel, masterVolumeSlider, "MASTER VOLUME",
                  masterColour, " %", knobSvg, scaleSvg);
    mixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "mix", mixSlider);
    masterVolumeAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, "masterVolume", masterVolumeSlider);

    for (auto& slider : feedbackSliders)
        slider.setNumDecimalPlacesToDisplay(1);
    for (auto& slider : panSliders)
        slider.setNumDecimalPlacesToDisplay(1);
    mixSlider.setNumDecimalPlacesToDisplay(1);
    masterVolumeSlider.setNumDecimalPlacesToDisplay(1);

    setSize(900, 562);
    timerCallback();
    startTimerHz(10);
}

void BawkBawkAudioProcessorEditor::configureKnob(
    juce::Label& label, SvgRotarySlider& slider, const juce::String& text,
    juce::Colour colour, const juce::String& suffix, const juce::String& knobSvg,
    const juce::String& scaleSvg)
{
    label.setText(text, juce::dontSendNotification);
    label.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    label.setJustificationType(juce::Justification::centred);
    label.setColour(juce::Label::textColourId, colour);
    addAndMakeVisible(label);

    slider.setTextBoxFontSize(10.0f);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 64, 16);
    slider.setColour(juce::Slider::textBoxTextColourId, textColour);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, panelColour);
    if (! slider.setSvgAssets(
            knobSvg, scaleSvg, juce::Colours::black, colour,
            colour.withMultipliedBrightness(0.5f).withAlpha(0.75f)))
        juce::Logger::writeToLog("BawkBawk: failed to load SVG rotary slider artwork.");
    slider.setTextValueSuffix(suffix);
    addAndMakeVisible(slider);
}

void BawkBawkAudioProcessorEditor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(backgroundColour);
    graphics.setColour(textColour);
    const juce::Font titleFont(titleTypeface != nullptr
        ? juce::FontOptions(24.0f).withTypeface(titleTypeface)
        : juce::FontOptions(24.0f, juce::Font::bold));
    const juce::String title("BAWKBAWK");
    graphics.setFont(titleFont);
    graphics.drawText(title, 24, 14, 300, 32, juce::Justification::centredLeft);

    juce::GlyphArrangement titleGlyphs;
    titleGlyphs.addLineOfText(titleFont, title, 0.0f, 0.0f);
    const auto titleWidth = titleGlyphs
        .getBoundingBox(0, titleGlyphs.getNumGlyphs(), true).getWidth();
    graphics.setColour(tempoColour);
    graphics.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    graphics.drawText("STEREO TEMPO DELAY", juce::roundToInt(24.0f + titleWidth + 8.0f),
                      26, 240, 18,
                      juce::Justification::centredLeft);
    graphics.setColour(gridColour);
    graphics.drawLine(24.0f, 68.0f, static_cast<float>(getWidth() - 24), 68.0f, 1.0f);

    const auto drawGroupBox = [&graphics](juce::Rectangle<float> bounds,
                                          juce::Colour colour,
                                          const juce::String& title)
    {
        juce::Font titleFont(juce::FontOptions(10.0f, juce::Font::bold));
        juce::GlyphArrangement titleGlyphs;
        titleGlyphs.addLineOfText(titleFont, title, 0.0f, 0.0f);
        const auto titleWidth = titleGlyphs
            .getBoundingBox(0, titleGlyphs.getNumGlyphs(), true).getWidth();

        graphics.setColour(panelColour);
        graphics.fillRoundedRectangle(bounds, 8.0f);
        graphics.setColour(colour.withAlpha(0.8f));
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

    drawGroupBox({ 24.0f, 90.0f, 296.0f, 160.0f },
                 masterColour, "MIX & MASTER");
    if (henDelayImage.isValid())
        graphics.drawImageWithin(henDelayImage, 340, 80, getWidth() - 364, 170,
                                 juce::RectanglePlacement::centred);

    const auto panelWidth = static_cast<float>((getWidth() - 64) / 2);
    drawGroupBox({ 24.0f, 270.0f, static_cast<float>(getWidth() - 48), 78.0f },
                 tempoColour, "TEMPO SYNC");
    drawGroupBox({ 24.0f, 370.0f, panelWidth, 174.0f }, leftColour, "LEFT DELAY");
    const auto rightPanelX = 40.0f + panelWidth;
    drawGroupBox({ rightPanelX, 370.0f, panelWidth, 174.0f },
                 rightColour, "RIGHT DELAY");
}

void BawkBawkAudioProcessorEditor::resized()
{
    useHostTempoButton.setBounds(42, 286, 174, 26);
    manualTempoLabel.setBounds(236, 282, 110, 18);
    manualTempoSlider.setBounds(232, 298, 350, 42);
    tempoStatusLabel.setBounds(getWidth() - 270, 302, 236, 24);

    const auto panelWidth = (getWidth() - 64) / 2;
    const std::array<int, 2> panelX { 24, 40 + panelWidth };
    for (size_t channel = 0; channel < 2; ++channel)
    {
        const auto columnWidth = (panelWidth - 24) / 3;
        const auto contentX = panelX[channel] + 12;
        initialDivisionLabels[channel].setBounds(contentX + 4, 400,
                                                 columnWidth - 8, 18);
        initialDivisionBoxes[channel].setBounds(contentX + 4, 420,
                                                columnWidth - 8, 28);
        repeatDivisionLabels[channel].setBounds(contentX + 4, 454,
                                                columnWidth - 8, 18);
        repeatDivisionBoxes[channel].setBounds(contentX + 4, 474,
                                               columnWidth - 8, 28);

        feedbackLabels[channel].setBounds(
            contentX + columnWidth + 4, 404, columnWidth - 8, 18);
        feedbackSliders[channel].setBounds(
            contentX + columnWidth + (columnWidth - 94) / 2, 422, 94, 98);

        panLabels[channel].setBounds(
            contentX + 2 * columnWidth + 4, 404, columnWidth - 8, 18);
        panSliders[channel].setBounds(
            contentX + 2 * columnWidth + (columnWidth - 94) / 2, 422, 94, 98);
    }
    lockStereoButton.setBounds(panelX[1] + panelWidth - 160, 378, 148, 22);

    constexpr int masterBoxX = 24;
    constexpr int masterBoxWidth = 296;
    constexpr int masterControlSpacing = 140;
    constexpr int masterControlSize = 84;
    const auto masterCentre = masterBoxX + masterBoxWidth / 2;
    const auto mixCentre = masterCentre - masterControlSpacing / 2;
    const auto volumeCentre = masterCentre + masterControlSpacing / 2;
    mixLabel.setBounds(mixCentre - 70, 120, 140, 18);
    mixSlider.setBounds(mixCentre - masterControlSize / 2, 138,
                        masterControlSize, masterControlSize);
    masterVolumeLabel.setBounds(volumeCentre - 70, 120, 140, 18);
    masterVolumeSlider.setBounds(volumeCentre - masterControlSize / 2, 138,
                                 masterControlSize, masterControlSize);

    constexpr int buttonHeight = 32;
    constexpr int standardButtonWidth = 92;
    constexpr int randomizeButtonWidth = 108;
    constexpr int buttonGap = 8;
    const auto randomizeX = getWidth() - 24 - randomizeButtonWidth;
    const auto saveX = randomizeX - buttonGap - standardButtonWidth;
    const auto loadX = saveX - buttonGap - standardButtonWidth;
    constexpr int buttonY = 18;
    loadPresetButton.setBounds(loadX, buttonY, standardButtonWidth, buttonHeight);
    savePresetButton.setBounds(saveX, buttonY, standardButtonWidth, buttonHeight);
    randomizeButton.setBounds(randomizeX, buttonY, randomizeButtonWidth, buttonHeight);
}

void BawkBawkAudioProcessorEditor::choosePresetFile(bool save)
{
    const auto defaultFile = juce::File::getSpecialLocation(
        juce::File::userDocumentsDirectory).getChildFile("BawkBawk.bawkpreset");
    presetFileChooser = std::make_unique<juce::FileChooser>(
        save ? "Save BawkBawk Preset" : "Load BawkBawk Preset",
        save ? defaultFile
             : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
        "*.bawkpreset");

    const juce::Component::SafePointer<BawkBawkAudioProcessorEditor> safeThis(this);
    const auto chooserFlags = save
        ? juce::FileBrowserComponent::saveMode
            | juce::FileBrowserComponent::canSelectFiles
            | juce::FileBrowserComponent::warnAboutOverwriting
        : juce::FileBrowserComponent::openMode
            | juce::FileBrowserComponent::canSelectFiles;
    presetFileChooser->launchAsync(chooserFlags,
        [safeThis, save](const juce::FileChooser& chooser)
        {
            if (safeThis == nullptr)
                return;

            auto file = chooser.getResult();
            if (file == juce::File {})
                return;
            if (save && ! file.getFileExtension().equalsIgnoreCase(".bawkpreset"))
                file = file.withFileExtension(".bawkpreset");

            juce::String errorMessage;
            const auto succeeded = save
                ? safeThis->audioProcessor.savePreset(file, errorMessage)
                : safeThis->audioProcessor.loadPreset(file, errorMessage);
            if (! succeeded)
                juce::AlertWindow::showMessageBoxAsync(
                    juce::AlertWindow::WarningIcon,
                    save ? "Preset Save Failed" : "Preset Load Failed",
                    errorMessage);
        });
}

void BawkBawkAudioProcessorEditor::timerCallback()
{
    const auto bpm = audioProcessor.getCurrentTempoBpm();
    const auto usingHostTempo = audioProcessor.isHostTempoActive();
    const auto hostSyncEnabled = useHostTempoButton.getToggleState();
    const auto lockStereoEnabled = lockStereoButton.getToggleState();
    const auto rightSettingsEnabled = ! lockStereoEnabled;
    initialDivisionLabels[1].setEnabled(rightSettingsEnabled);
    repeatDivisionLabels[1].setEnabled(rightSettingsEnabled);
    feedbackLabels[1].setEnabled(rightSettingsEnabled);
    initialDivisionBoxes[1].setEnabled(rightSettingsEnabled);
    repeatDivisionBoxes[1].setEnabled(rightSettingsEnabled);
    feedbackSliders[1].setEnabled(rightSettingsEnabled);
    for (size_t channel = 0; channel < 2; ++channel)
    {
        panLabels[channel].setEnabled(rightSettingsEnabled);
        panSliders[channel].setEnabled(rightSettingsEnabled);
    }

    if (lockStereoEnabled)
    {
        if (panSliders[0].getValue() != -100.0)
            panSliders[0].setValue(-100.0, juce::dontSendNotification);
        if (panSliders[1].getValue() != 100.0)
            panSliders[1].setValue(100.0, juce::dontSendNotification);
    }
    else if (! lockStereoStateInitialized || previousLockStereoState)
    {
        panSliders[0].setValue(
            audioProcessor.parameters.getRawParameterValue("leftPan")->load(),
            juce::dontSendNotification);
        panSliders[1].setValue(
            audioProcessor.parameters.getRawParameterValue("rightPan")->load(),
            juce::dontSendNotification);
    }
    previousLockStereoState = lockStereoEnabled;
    lockStereoStateInitialized = true;

    const auto source = usingHostTempo ? "DAW"
        : (hostSyncEnabled ? "MANUAL FALLBACK" : "MANUAL");
    tempoStatusLabel.setText(
        juce::String(source) + ": " + juce::String(bpm, 1) + " BPM",
        juce::dontSendNotification);
}
