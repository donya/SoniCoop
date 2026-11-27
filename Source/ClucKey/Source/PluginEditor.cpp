#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    const juce::Colour backgroundColour(0xff000000);
    const juce::Colour panelColour(0xff20232c);
    const juce::Colour textColour(0xffe6e8ef);
    const juce::Colour neonBlue(0xff55c8e8);
    const juce::Colour neonPurple(0xff9b8cff);
    const juce::Colour tineYellow(0xffffc247);
    const juce::Colour bodyOrange(0xffff6a1a);
    const juce::Colour neonPink(0xffff718a);

    struct ControlSpec
    {
        const char* id;
        const char* label;
        const char* suffix;
        juce::Colour colour;
    };

    const std::array<ControlSpec, 39> controls {
        ControlSpec { "masterLevel", "MASTER", " %", neonBlue },
        ControlSpec { "attack", "ATTACK", " s", neonBlue },
        ControlSpec { "decay", "DECAY", " s", neonBlue },
        ControlSpec { "sustain", "SUSTAIN", "", neonBlue },
        ControlSpec { "sustainDecayTime", "S DECAY TIME", " s", neonBlue },
        ControlSpec { "sustainDecayShape", "S DECAY SHAPE", "", neonBlue },
        ControlSpec { "release", "RELEASE", " s", neonBlue },
        ControlSpec { "bodyLevel", "BODY LEVEL", " %", bodyOrange },
        ControlSpec { "bodyRatioStart", "START", "", bodyOrange },
        ControlSpec { "bodyRatioEnd", "END", "", bodyOrange },
        ControlSpec { "bodyRatioTime", "TIME", " s", bodyOrange },
        ControlSpec { "bodyIndexStart", "START", "", bodyOrange },
        ControlSpec { "bodyIndexEnd", "END", "", bodyOrange },
        ControlSpec { "bodyIndexTime", "TIME", " s", bodyOrange },
        ControlSpec { "tineLevel", "TINE LEVEL", " %", tineYellow },
        ControlSpec { "tineRatioStart", "START", "", tineYellow },
        ControlSpec { "tineRatioEnd", "END", "", tineYellow },
        ControlSpec { "tineRatioTime", "TIME", " s", tineYellow },
        ControlSpec { "tineIndexStart", "START", "", tineYellow },
        ControlSpec { "tineIndexEnd", "END", "", tineYellow },
        ControlSpec { "tineIndexTime", "TIME", " s", tineYellow },
        ControlSpec { "tineDetuneStart", "START", " st", tineYellow },
        ControlSpec { "tineDetuneEnd", "END", " st", tineYellow },
        ControlSpec { "tineDetuneTime", "TIME", " s", tineYellow },
        ControlSpec { "fineTune", "FINE C", " ct", neonPurple },
        ControlSpec { "pitchRandomization", "PITCH RAND", " ct", neonPurple },
        ControlSpec { "glideTime", "GLIDE", " ms", neonPurple },
        ControlSpec { "bendDepth", "BEND", " st", neonPurple },
        ControlSpec { "modDepth", "MOD", " st", neonPurple },
        ControlSpec { "bitcrushDepth", "BITS", "", neonPink },
        ControlSpec { "bitcrushRate", "RATE", " x", neonPink },
        ControlSpec { "bitcrushMix", "MIX", " %", neonPink },
        ControlSpec { "fuzzDrive", "DRIVE", " dB", neonPink },
        ControlSpec { "fuzzBias", "BIAS", " %", neonPink },
        ControlSpec { "fuzzMix", "MIX", " %", neonPink },
        ControlSpec { "chorusRate", "RATE", " Hz", neonPink },
        ControlSpec { "chorusDepth", "DEPTH", " ms", neonPink },
        ControlSpec { "chorusDetune", "DETUNE", " ct", neonPink },
        ControlSpec { "chorusMix", "MIX", " %", neonPink }
    };
}

ClucKeyAudioProcessorEditor::ClucKeyAudioProcessorEditor(
    ClucKeyAudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor)
{
    titleTypeface = juce::Typeface::createSystemTypefaceFor(
        BinaryData::OrbitronBold_ttf, BinaryData::OrbitronBold_ttfSize);
    attachments.reserve(controls.size());

    for (size_t index = 0; index < controls.size(); ++index)
    {
        const auto& spec = controls[index];
        configureSlider(sliders[index], spec.id, spec.label, spec.suffix, spec.colour);
        labels[index].setText(spec.label, juce::dontSendNotification);
        labels[index].setColour(juce::Label::textColourId, textColour);
        labels[index].setJustificationType(juce::Justification::centred);
        addAndMakeVisible(labels[index]);
    }

    for (auto* button : { &randomizeAllButton, &randomizeOscFmButton,
                          &randomizeAdsrButton, &randomizeEffectsButton,
                          &resetButton, &allNotesOffButton })
    {
        button->setColour(juce::TextButton::buttonColourId,
                          juce::Colour(0xff7a252c));
        button->setColour(juce::TextButton::textColourOffId, textColour);
        addAndMakeVisible(*button);
    }
    for (auto* button : { &loadPresetButton, &savePresetButton })
    {
        button->setColour(juce::TextButton::buttonColourId,
                          juce::Colour(0xff30343e));
        button->setColour(juce::TextButton::textColourOffId, textColour);
        addAndMakeVisible(*button);
    }
    loadPresetButton.onClick = [this] { showPresetChooser(false); };
    savePresetButton.onClick = [this] { showPresetChooser(true); };
    randomizeAllButton.onClick = [this] { audioProcessor.randomizeParameters(); };
    randomizeOscFmButton.onClick = [this]
    {
        audioProcessor.randomizeOscillatorsAndFm();
    };
    randomizeAdsrButton.onClick = [this] { audioProcessor.randomizeAdsr(); };
    randomizeEffectsButton.onClick = [this] { audioProcessor.randomizeEffects(); };
    resetButton.onClick = [this] { audioProcessor.resetParameters(); };
    allNotesOffButton.onClick = [this] { audioProcessor.stopAllNotes(); };
    chorusBeforeEffectsButton.setColour(juce::ToggleButton::textColourId, textColour);
    chorusBeforeEffectsButton.setColour(juce::ToggleButton::tickColourId, neonPink);
    chorusBeforeEffectsButton.setColour(
        juce::ToggleButton::tickDisabledColourId, neonPink.withAlpha(0.45f));
    addAndMakeVisible(chorusBeforeEffectsButton);
    chorusOrderAttachment = std::make_unique<
        juce::AudioProcessorValueTreeState::ButtonAttachment>(
            audioProcessor.parameters, "chorusBeforeEffects",
            chorusBeforeEffectsButton);

    keyboard.setKeyColours(juce::Colour(0xff0d3545), juce::Colour(0xff102753),
                           juce::Colour(0xff00e5ff), juce::Colour(0xff007f99),
                           juce::Colour(0xff23468f));
    keyboard.setMidiMessageCallback([this](const juce::MidiMessage& message)
    {
        audioProcessor.enqueueKeyboardMidiMessage(message);
    });
    addAndMakeVisible(keyboard);
    startTimerHz(20);
    setSize(1120, 840);
}

ClucKeyAudioProcessorEditor::~ClucKeyAudioProcessorEditor()
{
    stopTimer();
}

void ClucKeyAudioProcessorEditor::configureSlider(
    SvgRotarySlider& slider, const char* id, const char* label, const char* suffix,
    juce::Colour colour)
{
    slider.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 16);
    slider.setColour(juce::Slider::textBoxTextColourId, textColour);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, panelColour);
    slider.setTextValueSuffix(suffix);
    slider.setSvgAssets(
        juce::String::fromUTF8(BinaryData::knob_slider_fixed_narrow_svg,
                               BinaryData::knob_slider_fixed_narrow_svgSize),
        juce::String::fromUTF8(BinaryData::knob_scale_fixed_svg,
                               BinaryData::knob_scale_fixed_svgSize),
        juce::Colours::black, colour, colour.withMultipliedBrightness(0.5f),
        { 0.5f, 0.5f });
    addAndMakeVisible(slider);
    attachments.push_back(std::make_unique<
        juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, id, slider));
    juce::ignoreUnused(label);
}

void ClucKeyAudioProcessorEditor::showPresetChooser(bool save)
{
    const auto documentsDirectory =
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    const auto extension = ".cluckeypreset";
    const auto initialFile = save
        ? documentsDirectory.getChildFile("ClucKey" + juce::String(extension))
        : documentsDirectory;
    presetFileChooser = std::make_unique<juce::FileChooser>(
        save ? "Save ClucKey Preset" : "Load ClucKey Preset",
        initialFile, "*.cluckeypreset");

    const auto chooserFlags = save
        ? juce::FileBrowserComponent::saveMode
            | juce::FileBrowserComponent::canSelectFiles
            | juce::FileBrowserComponent::warnAboutOverwriting
        : juce::FileBrowserComponent::openMode
            | juce::FileBrowserComponent::canSelectFiles;
    const juce::Component::SafePointer<ClucKeyAudioProcessorEditor> safeThis(this);
    presetFileChooser->launchAsync(chooserFlags,
        [safeThis, save, extension](const juce::FileChooser& chooser)
        {
            if (safeThis == nullptr)
                return;

            auto file = chooser.getResult();
            if (file == juce::File{})
                return;
            if (save && !file.getFileExtension().equalsIgnoreCase(extension))
                file = file.withFileExtension(extension);

            juce::String errorMessage;
            const auto success = save
                ? safeThis->audioProcessor.savePreset(file, errorMessage)
                : safeThis->audioProcessor.loadPreset(file, errorMessage);
            if (!success)
                juce::AlertWindow::showMessageBoxAsync(
                    juce::AlertWindow::WarningIcon,
                    save ? "Preset Save Failed" : "Preset Load Failed",
                    errorMessage);
        });
}

void ClucKeyAudioProcessorEditor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(backgroundColour);
    graphics.setColour(neonBlue);
    graphics.setFont(juce::FontOptions(titleTypeface).withHeight(24.0f));
    graphics.drawText("CLUCKEY", 20, 2, 180, 30, juce::Justification::left);
    const auto drawGroup = [&graphics](juce::Rectangle<float> bounds,
                                       const juce::String& name, juce::Colour colour)
    {
        const auto groupBounds = bounds.reduced(2.0f);
        const juce::Font titleFont(juce::FontOptions(12.0f, juce::Font::bold));
        juce::GlyphArrangement titleGlyphs;
        titleGlyphs.addLineOfText(titleFont, name, 0.0f, 0.0f);
        const auto titleWidth =
            titleGlyphs.getBoundingBox(0, titleGlyphs.getNumGlyphs(), true).getWidth();

        graphics.setColour(colour.withAlpha(0.045f));
        graphics.fillRoundedRectangle(groupBounds, 10.0f);
        graphics.setColour(colour.withAlpha(0.75f));
        graphics.drawRoundedRectangle(groupBounds, 10.0f, 1.5f);
        graphics.setColour(backgroundColour);
        graphics.fillRect(juce::Rectangle<float>(
            groupBounds.getX() + 10.0f, groupBounds.getY() - 7.0f,
            titleWidth + 12.0f, 14.0f));
        graphics.setColour(colour);
        graphics.setFont(titleFont);
        graphics.drawText(name, juce::Rectangle<float>(
            groupBounds.getX() + 16.0f, groupBounds.getY() - 8.0f,
            titleWidth, 16.0f), juce::Justification::centredLeft);
    };
    const auto drawTripleRow = [&graphics](juce::Rectangle<float> bounds,
                                           const juce::String& name,
                                           juce::Colour colour,
                                           float labelWidth)
    {
        graphics.setColour(colour);
        graphics.setFont(juce::FontOptions(10.0f, juce::Font::bold));
        graphics.drawText(name,
                          bounds.toNearestInt().withWidth(
                              juce::roundToInt(labelWidth)).reduced(6, 0),
                          juce::Justification::centredLeft);
    };
    drawGroup({ 20.0f, 62.0f, 520.0f, 250.0f }, "ADSR+", neonBlue);
    drawGroup({ 552.0f, 62.0f, 548.0f, 250.0f }, "BODY / BARK FM", bodyOrange);
    drawGroup({ 20.0f, 324.0f, 700.0f, 300.0f }, "TINE / BELL FM", tineYellow);
    drawGroup({ 732.0f, 324.0f, 368.0f, 136.0f }, "TUNING", neonPurple);
    drawGroup({ 732.0f, 472.0f, 368.0f, 152.0f }, "OUTPUT", neonBlue);
    drawGroup({ 20.0f, 636.0f, 204.0f, 140.0f }, "BEND + MOD", neonPurple);
    drawGroup({ 236.0f, 636.0f, 250.0f, 140.0f }, "BITCRUSH", neonPink);
    drawGroup({ 498.0f, 636.0f, 250.0f, 140.0f }, "FUZZ", neonPink);
    drawGroup({ 760.0f, 636.0f, 340.0f, 140.0f }, "CHORUS", neonPink);
    drawTripleRow({ 562.0f, 90.0f, 528.0f, 96.0f },
                  "MODULATOR RATIO", bodyOrange, 156.0f);
    drawTripleRow({ 562.0f, 198.0f, 528.0f, 96.0f },
                  "MODULATION INDEX", bodyOrange, 156.0f);
    drawTripleRow({ 30.0f, 336.0f, 680.0f, 90.0f },
                  "MODULATOR RATIO", tineYellow, 168.0f);
    drawTripleRow({ 30.0f, 432.0f, 680.0f, 90.0f },
                  "MODULATION INDEX", tineYellow, 168.0f);
    drawTripleRow({ 30.0f, 528.0f, 680.0f, 90.0f },
                  "DETUNE", tineYellow, 168.0f);
    graphics.setColour(bodyOrange.withAlpha(0.45f));
    graphics.drawLine(562.0f, 192.0f, 1090.0f, 192.0f, 1.0f);
    graphics.setColour(tineYellow.withAlpha(0.45f));
    graphics.drawLine(30.0f, 428.0f, 710.0f, 428.0f, 1.0f);
    graphics.drawLine(30.0f, 524.0f, 710.0f, 524.0f, 1.0f);
}

void ClucKeyAudioProcessorEditor::resized()
{
    const auto layoutGrid = [this](size_t first, size_t count, int x, int y,
                                   int width, int columns)
    {
        constexpr int rowHeightLocal = 112;
        constexpr int gap = 4;
        const auto cellWidth = (width - gap * (columns - 1)) / columns;
        for (size_t offset = 0; offset < count; ++offset)
        {
            const auto column = static_cast<int>(offset % static_cast<size_t>(columns));
            const auto row = static_cast<int>(offset / static_cast<size_t>(columns));
            const auto cellX = x + column * (cellWidth + gap);
            const auto cellY = y + row * rowHeightLocal;
            labels[first + offset].setBounds(cellX, cellY, cellWidth, 15);
            sliders[first + offset].setBounds(cellX + (cellWidth - 75) / 2,
                                              cellY + 15, 75, 75);
        }
    };

    const auto layoutControl = [this](size_t index, int x, int y, int width)
    {
        labels[index].setBounds(x, y, width, 15);
        sliders[index].setBounds(x + (width - 75) / 2, y + 15, 75, 75);
    };
    const auto layoutTriple = [this, &layoutControl](
        size_t first, int x, int y, int width, int height, int labelWidth)
    {
        const auto controlsX = x + labelWidth;
        const auto cellWidth = (width - labelWidth) / 3;
        const auto controlY = y + (height - 90) / 2;
        for (size_t offset = 0; offset < 3; ++offset)
        {
            layoutControl(first + offset,
                controlsX + static_cast<int>(offset) * cellWidth,
                controlY, cellWidth);
        }
    };

    layoutGrid(1, 6, 34, 88, 492, 3);
    layoutTriple(8, 562, 90, 528, 96, 156);
    layoutTriple(11, 562, 198, 528, 96, 156);
    layoutTriple(15, 30, 336, 680, 90, 168);
    layoutTriple(18, 30, 432, 680, 90, 168);
    layoutTriple(21, 30, 528, 680, 90, 168);
    layoutControl(24, 742, 338, 116);
    layoutControl(25, 858, 338, 116);
    layoutControl(26, 974, 338, 116);
    layoutControl(27, 32, 660, 90);
    layoutControl(28, 122, 660, 90);
    layoutControl(29, 246, 660, 76);
    layoutControl(30, 323, 660, 76);
    layoutControl(31, 400, 660, 76);
    layoutControl(32, 508, 660, 76);
    layoutControl(33, 585, 660, 76);
    layoutControl(34, 662, 660, 76);
    layoutControl(35, 770, 674, 80);
    layoutControl(36, 850, 674, 80);
    layoutControl(37, 930, 674, 80);
    layoutControl(38, 1010, 674, 80);
    chorusBeforeEffectsButton.setBounds(850, 648, 160, 22);
    constexpr int outputLeft = 742;
    constexpr int outputWidth = 348;
    constexpr int outputCellWidth = outputWidth / 3;
    const auto outputRowY = 495;
    layoutControl(7, outputLeft, outputRowY, outputCellWidth);
    layoutControl(14, outputLeft + outputCellWidth, outputRowY, outputCellWidth);
    layoutControl(0, outputLeft + 2 * outputCellWidth, outputRowY, outputCellWidth);

    constexpr int buttonY = 16;
    loadPresetButton.setBounds(20, 34, 90, 22);
    savePresetButton.setBounds(116, 34, 90, 22);
    randomizeAllButton.setBounds(310, buttonY, 112, 30);
    randomizeOscFmButton.setBounds(430, buttonY, 160, 30);
    randomizeAdsrButton.setBounds(598, buttonY, 142, 30);
    randomizeEffectsButton.setBounds(748, buttonY, 140, 30);
    resetButton.setBounds(896, buttonY, 68, 30);
    allNotesOffButton.setBounds(getWidth() - 148, buttonY, 128, 30);
    keyboard.setBounds(0, getHeight() - 52, getWidth(), 52);
}

void ClucKeyAudioProcessorEditor::timerCallback()
{
    keyboard.setActiveNotes(audioProcessor.getActiveMidiNotes());
}
