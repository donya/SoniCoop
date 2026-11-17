#include "PluginEditor.h"
#include "BinaryData.h"

#include <algorithm>
#include <cmath>

namespace
{
    const juce::Colour backgroundColour(0xff000000);
    const juce::Colour panelColour(0xff000000);
    const juce::Colour gridColour(0xff363d4a);
    const juce::Colour accentColour(0xff72d6c2);
    const juce::Colour rawTraceColour(0xffffb45f);
    const juce::Colour textColour(0xffe8ebf2);
    constexpr int horizontalContentMargin = 26;
    constexpr float editorScale = 0.825f;

    juce::Rectangle<int> scaledBounds(juce::Rectangle<int> bounds)
    {
        return bounds.toFloat()
            .transformedBy(juce::AffineTransform::scale(editorScale))
            .toNearestInt();
    }
}

DoodleDooAudioProcessorEditor::DoodleDooAudioProcessorEditor(DoodleDooAudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor),
      roosterImage(juce::ImageCache::getFromMemory(
          BinaryData::rooster_solid_jpg,
          BinaryData::rooster_solid_jpgSize)),
      waveformSource(processor.getWaveformSource()),
      waveformTrace(processor.getWaveformTrace())
{
    titleTypeface = juce::Typeface::createSystemTypefaceFor(
        BinaryData::OrbitronBold_ttf, BinaryData::OrbitronBold_ttfSize);
    if (titleTypeface == nullptr)
        juce::Logger::writeToLog("DoodleDoo: failed to load embedded Orbitron font.");

    setLookAndFeel(&tickBoxLookAndFeel);
    if (audioProcessor.parameters.getRawParameterValue("monoMode")->load() > 0.5f
        && audioProcessor.parameters.getRawParameterValue("mpeMode")->load() > 0.5f)
        audioProcessor.parameters.getParameter("monoMode")->setValueNotifyingHost(0.0f);

    const auto knobSvg = juce::String::fromUTF8(
        reinterpret_cast<const char*>(BinaryData::knob_slider_fixed_narrow_svg),
        BinaryData::knob_slider_fixed_narrow_svgSize);
    const auto scaleSvg = juce::String::fromUTF8(
        reinterpret_cast<const char*>(BinaryData::knob_scale_fixed_svg),
        BinaryData::knob_scale_fixed_svgSize);

    constexpr std::array<const char*, numEnvelopeControls> envelopeIds {
        "attack", "decay", "sustain", "release"
    };
    constexpr std::array<const char*, numEnvelopeControls> envelopeNames {
        "ATTACK", "DECAY", "SUSTAIN", "RELEASE"
    };
    constexpr std::array<const char*, numPitchControls> pitchIds {
        "fineTune", "pitchRandomization", "glideTime", "bendDepth", "modDepth"
    };
    constexpr std::array<const char*, numPitchControls> pitchNames {
        "FINE (CENTS)", "PITCH RANDOM", "POLYGLIDE", "BEND DEPTH", "MOD DEPTH"
    };
    constexpr std::array<const char*, numSubharmonicControls> subharmonicIds {
        "subOctaveLevel", "subTwoOctavesLevel",
        "subOctavePhase", "subTwoOctavesPhase"
    };
    constexpr std::array<const char*, numSubharmonicControls> subharmonicNames {
        "SUB -1 OCT", "SUB -2 OCT", "SUB -1 PHASE", "SUB -2 PHASE"
    };
    constexpr std::array<const char*, numEffectControls> effectIds {
        "bitcrushDepth", "bitcrushRate", "bitcrushMix",
        "fuzzDrive", "fuzzBias", "fuzzMix",
        "chorusRate", "chorusDepth", "chorusDetune", "chorusMix"
    };
    constexpr std::array<const char*, numEffectControls> effectNames {
        "CRUSH BITS", "CRUSH RATE", "CRUSH MIX",
        "FUZZ DRIVE", "FUZZ BIAS", "FUZZ MIX",
        "CHORUS RATE", "CHORUS DEPTH", "CHORUS DETUNE", "CHORUS MIX"
    };
    const juce::Colour adsrColour(0xff6bc5b4);
    const juce::Colour tuningColour(0xff9b8cff);
    const juce::Colour subharmonicColour(0xffcf8cff);
    const juce::Colour effectColour(0xffff718a);
    const juce::Colour masterColour(0xff55c8e8);
    for (size_t i = 0; i < numEnvelopeControls; ++i)
    {
        configureControl(envelopeLabels[i], envelopeSliders[i], envelopeNames[i],
                         adsrColour, knobSvg, scaleSvg);
        envelopeAttachments[i] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.parameters, envelopeIds[i], envelopeSliders[i]);
    }
    envelopeSliders[0].setTextValueSuffix(" s");
    envelopeSliders[1].setTextValueSuffix(" s");
    envelopeSliders[2].setTextValueSuffix(" %");
    envelopeSliders[3].setTextValueSuffix(" s");
    envelopeSliders[2].setRange(0.0, 1.0, 0.001);
    envelopeSliders[2].setTextValueSuffix(" %");
    envelopeSliders[2].textFromValueFunction = [](double value)
    {
        return juce::String(juce::roundToInt(value * 100.0)) + " %";
    };
    envelopeSliders[2].valueFromTextFunction = [](const juce::String& text)
    {
        return text.getDoubleValue() / 100.0;
    };

    for (size_t i = 0; i < numPitchControls; ++i)
    {
        configureControl(pitchLabels[i], pitchSliders[i], pitchNames[i],
                         tuningColour, knobSvg, scaleSvg);
        if (i == 0)
            pitchSliders[i].setColourZeroAtCentre(true);
        pitchAttachments[i] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.parameters, pitchIds[i], pitchSliders[i]);
    }
    pitchSliders[0].setTextValueSuffix(" cents");
    pitchSliders[1].setTextValueSuffix(" cents");
    pitchSliders[2].setTextValueSuffix(" ms");
    pitchSliders[3].setTextValueSuffix(" st");
    pitchSliders[4].setTextValueSuffix(" st");
    pitchSliders[3].setNumDecimalPlacesToDisplay(1);
    pitchSliders[4].setNumDecimalPlacesToDisplay(2);

    for (size_t i = 0; i < numSubharmonicControls; ++i)
    {
        configureControl(subharmonicLabels[i], subharmonicSliders[i],
                         subharmonicNames[i], subharmonicColour, knobSvg, scaleSvg);
        subharmonicAttachments[i] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.parameters, subharmonicIds[i], subharmonicSliders[i]);
    }
    subharmonicSliders[0].setTextValueSuffix(" %");
    subharmonicSliders[1].setTextValueSuffix(" %");
    subharmonicSliders[2].setTextValueSuffix(" deg");
    subharmonicSliders[3].setTextValueSuffix(" deg");
    subharmonicSliders[2].setNumDecimalPlacesToDisplay(0);
    subharmonicSliders[3].setNumDecimalPlacesToDisplay(0);

    for (size_t i = 0; i < numEffectControls; ++i)
    {
        configureControl(effectLabels[i], effectSliders[i], effectNames[i],
                         effectColour, knobSvg, scaleSvg);
        effectAttachments[i] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.parameters, effectIds[i], effectSliders[i]);
    }
    effectSliders[0].setTextValueSuffix(" bits");
    effectSliders[1].setTextValueSuffix(" x");
    effectSliders[2].setTextValueSuffix(" %");
    effectSliders[3].setTextValueSuffix(" dB");
    effectSliders[4].setTextValueSuffix(" %");
    effectSliders[5].setTextValueSuffix(" %");
    effectSliders[6].setTextValueSuffix(" Hz");
    effectSliders[7].setTextValueSuffix(" ms");
    effectSliders[8].setTextValueSuffix(" cents");
    effectSliders[9].setTextValueSuffix(" %");
    effectSliders[0].setNumDecimalPlacesToDisplay(0);
    effectSliders[1].setNumDecimalPlacesToDisplay(0);

    splineDetailLabel.setText("SPLINE DETAIL (MORE = FINER)", juce::dontSendNotification);
    splineDetailLabel.setFont(juce::Font(juce::FontOptions(12.375f)));
    splineDetailLabel.setColour(juce::Label::textColourId, textColour);
    splineDetailLabel.setJustificationType(juce::Justification::centredLeft);
    addAndMakeVisible(splineDetailLabel);

    splineDetailSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    splineDetailSlider.setTextBoxStyle(juce::Slider::TextBoxRight, false, 58, 17);
    splineDetailSlider.setRange(4, 64, 1);
    splineDetailSlider.setColour(juce::Slider::textBoxTextColourId, textColour);
    splineDetailSlider.setColour(juce::Slider::textBoxBackgroundColourId, panelColour);
    splineDetailSlider.setColour(juce::Slider::trackColourId, accentColour);
    splineDetailSlider.setColour(juce::Slider::thumbColourId, accentColour);
    splineDetailSlider.setTextValueSuffix(" knots");
    addAndMakeVisible(splineDetailSlider);
    detailAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "splineDetail", splineDetailSlider);
    splineDetailSlider.onValueChange = [this] { updateProcessorWaveform(); };

    masterVolumeLabel.setText("MASTER", juce::dontSendNotification);
    masterVolumeLabel.setFont(juce::Font(juce::FontOptions(12.375f)));
    masterVolumeLabel.setColour(juce::Label::textColourId, textColour);
    masterVolumeLabel.setJustificationType(juce::Justification::centred);
    addAndMakeVisible(masterVolumeLabel);

    const auto svgLoaded = masterVolumeSlider.setSvgAssets(
        knobSvg, scaleSvg, juce::Colours::black, masterColour,
        masterColour.withMultipliedBrightness(0.5f).withAlpha(0.75f),
        { 0.5f, 0.5f });
    if (! svgLoaded)
        juce::Logger::writeToLog("DoodleDoo: failed to load SVG rotary slider artwork.");
    masterVolumeSlider.setTextBoxFontSize(12.375f);
    masterVolumeSlider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 63, 18);
    masterVolumeSlider.setColour(juce::Slider::textBoxTextColourId, textColour);
    masterVolumeSlider.setColour(juce::Slider::textBoxBackgroundColourId, panelColour);
    masterVolumeSlider.setColour(juce::Slider::rotarySliderFillColourId, masterColour);
    addAndMakeVisible(masterVolumeSlider);
    volumeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "masterVolume", masterVolumeSlider);
    masterVolumeSlider.setTextValueSuffix(" %");

    clearButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff7a252c));
    clearButton.setColour(juce::TextButton::textColourOffId, textColour);
    clearButton.onClick = [this]
    {
        waveformSource.fill(0.0f);
        waveformTrace.clear();
        updateProcessorWaveform();
        repaint();
    };
    addAndMakeVisible(clearButton);

    loadPatchButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff30343e));
    loadPatchButton.setColour(juce::TextButton::textColourOffId, textColour);
    loadPatchButton.onClick = [this]
    {
        patchFileChooser = std::make_unique<juce::FileChooser>(
            "Load DoodleDoo Preset",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                .getChildFile("DoodleDoo.ddpatch"),
            "*.ddpatch");
        const juce::Component::SafePointer<DoodleDooAudioProcessorEditor> safeThis(this);
        patchFileChooser->launchAsync(
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [safeThis](const juce::FileChooser& chooser)
            {
                if (safeThis == nullptr)
                    return;

                const auto file = chooser.getResult();
                if (file == juce::File {})
                    return;

                juce::String errorMessage;
                if (! safeThis->audioProcessor.loadPatch(file, errorMessage))
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon, "Preset Load Failed", errorMessage);
            });
    };
    addAndMakeVisible(loadPatchButton);

    savePatchButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff30343e));
    savePatchButton.setColour(juce::TextButton::textColourOffId, textColour);
    savePatchButton.onClick = [this]
    {
        patchFileChooser = std::make_unique<juce::FileChooser>(
            "Save DoodleDoo Preset",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                .getChildFile("DoodleDoo.ddpatch"),
            "*.ddpatch");
        const juce::Component::SafePointer<DoodleDooAudioProcessorEditor> safeThis(this);
        patchFileChooser->launchAsync(
            juce::FileBrowserComponent::saveMode
                | juce::FileBrowserComponent::canSelectFiles
                | juce::FileBrowserComponent::warnAboutOverwriting,
            [safeThis](const juce::FileChooser& chooser)
            {
                if (safeThis == nullptr)
                    return;

                auto file = chooser.getResult();
                if (file == juce::File {})
                    return;
                if (! file.getFileExtension().equalsIgnoreCase(".ddpatch"))
                    file = file.withFileExtension(".ddpatch");

                juce::String errorMessage;
                if (! safeThis->audioProcessor.savePatch(file, errorMessage))
                    juce::AlertWindow::showMessageBoxAsync(
                        juce::AlertWindow::WarningIcon, "Preset Save Failed", errorMessage);
            });
    };
    addAndMakeVisible(savePatchButton);

    randomizeButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff7a252c));
    randomizeButton.setColour(juce::TextButton::textColourOffId, textColour);
    randomizeButton.onClick = [this] { audioProcessor.randomizeParameters(); };
    addAndMakeVisible(randomizeButton);

    allNotesOffButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff7a252c));
    allNotesOffButton.setColour(juce::TextButton::textColourOffId, textColour);
    allNotesOffButton.onClick = [this] { audioProcessor.stopAllNotes(); };
    addAndMakeVisible(allNotesOffButton);

    chorusBeforeEffectsButton.setColour(juce::ToggleButton::textColourId, textColour);
    chorusBeforeEffectsButton.setColour(juce::ToggleButton::tickColourId, effectColour);
    chorusBeforeEffectsButton.setColour(juce::ToggleButton::tickDisabledColourId,
                                        effectColour);
    chorusBeforeEffectsButton.setLookAndFeel(&tickBoxLookAndFeel);
    addAndMakeVisible(chorusBeforeEffectsButton);
    chorusBeforeEffectsAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            audioProcessor.parameters, "chorusBeforeEffects", chorusBeforeEffectsButton);

    monoModeButton.setColour(juce::ToggleButton::textColourId, textColour);
    monoModeButton.setColour(juce::ToggleButton::tickColourId, tuningColour);
    monoModeButton.setColour(juce::ToggleButton::tickDisabledColourId,
                             tuningColour);
    monoModeButton.setLookAndFeel(&tickBoxLookAndFeel);
    addAndMakeVisible(monoModeButton);
    monoModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, "monoMode", monoModeButton);

    mpeModeButton.setColour(juce::ToggleButton::textColourId, textColour);
    mpeModeButton.setColour(juce::ToggleButton::tickColourId, masterColour);
    mpeModeButton.setColour(juce::ToggleButton::tickDisabledColourId, masterColour);
    mpeModeButton.setLookAndFeel(&tickBoxLookAndFeel);
    mpeModeButton.setTooltip(
        "Enables per-note pitch bend and mod wheel on MPE member channels. "
        "MPE mode uses polyphonic playback.");
    addAndMakeVisible(mpeModeButton);
    mpeModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, "mpeMode", mpeModeButton);
    monoModeButton.onClick = [this] { updateModeButtonAvailability(); };
    mpeModeButton.onClick = [this] { updateModeButtonAvailability(); };
    updateModeButtonAvailability();

    aftertouchToModWheelButton.setColour(juce::ToggleButton::textColourId, textColour);
    aftertouchToModWheelButton.setColour(juce::ToggleButton::tickColourId, tuningColour);
    aftertouchToModWheelButton.setColour(
        juce::ToggleButton::tickDisabledColourId, tuningColour);
    aftertouchToModWheelButton.setLookAndFeel(&tickBoxLookAndFeel);
    aftertouchToModWheelButton.setTooltip(
        "Use channel or polyphonic aftertouch as an additional mod wheel source.");
    addAndMakeVisible(aftertouchToModWheelButton);
    aftertouchToModWheelAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            audioProcessor.parameters, "aftertouchToModWheel",
            aftertouchToModWheelButton);

    keyboard.setKeyColours(juce::Colour(0xff0d3545), juce::Colour(0xff102753),
                           juce::Colour(0xff00e5ff), juce::Colour(0xff007f99),
                           juce::Colour(0xff23468f));
    keyboard.setMidiMessageCallback([this](const juce::MidiMessage& message)
    {
        audioProcessor.enqueueKeyboardMidiMessage(message);
    });
    addAndMakeVisible(keyboard);

    setSize(974, 825);
    observedWaveformVersion = audioProcessor.getWaveformVersion();
    startTimerHz(20);
}

void DoodleDooAudioProcessorEditor::configureControl(
    juce::Label& label, SvgRotarySlider& slider, const juce::String& text,
    juce::Colour colour, const juce::String& knobSvg, const juce::String& scaleSvg)
{
    label.setText(text, juce::dontSendNotification);
    label.setFont(juce::Font(juce::FontOptions(12.375f)));
    label.setJustificationType(juce::Justification::centred);
    label.setColour(juce::Label::textColourId, textColour);
    addAndMakeVisible(label);

    slider.setTextBoxFontSize(12.375f);
    slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 15);
    slider.setColour(juce::Slider::textBoxTextColourId, textColour);
    slider.setColour(juce::Slider::textBoxBackgroundColourId, panelColour);
    const auto svgLoaded = slider.setSvgAssets(
        knobSvg, scaleSvg,
        juce::Colours::black, colour,
        colour.withMultipliedBrightness(0.5f).withAlpha(0.75f), { 0.5f, 0.5f });
    if (! svgLoaded)
        juce::Logger::writeToLog("DoodleDoo: failed to load SVG rotary slider artwork.");
    addAndMakeVisible(slider);
}

void DoodleDooAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(backgroundColour);
    g.addTransform(juce::AffineTransform::scale(editorScale));
    const auto logicalWidth = static_cast<float>(getWidth()) / editorScale;
    g.setColour(textColour);
    g.setFont(titleTypeface != nullptr
        ? juce::FontOptions(25.0f).withTypeface(titleTypeface)
        : juce::FontOptions(25.0f, juce::Font::bold));
    g.drawText("DoodleDoo", horizontalContentMargin, 20, 150, 36,
               juce::Justification::centredLeft);
    g.setFont(juce::Font(juce::FontOptions(17.0f)));
    g.setColour(juce::Colour(0xffaeb5c3));
    g.drawText("Draw one cycle from left to right. The curve wraps smoothly at the edges.",
               horizontalContentMargin + 4, 57,
               juce::roundToInt(logicalWidth - 200.0f), 24,
               juce::Justification::centredLeft);
    g.setOpacity(0.50f + 0.50f * roosterFlashLevel);
    g.drawImageWithin(roosterImage, juce::roundToInt(logicalWidth - 158.0f),
                      6, 132, 120,
                      juce::RectanglePlacement::centred);
    g.setOpacity(1.0f);

    const auto panel = waveformBounds.expanded(18.0f, 42.0f);
    g.setColour(panelColour);
    g.fillRoundedRectangle(panel, 10.0f);
    g.setColour(juce::Colour(0xff454d5c));
    g.drawRoundedRectangle(panel, 10.0f, 1.0f);

    for (int line = 0; line <= 4; ++line)
    {
        const float y = waveformBounds.getY() + waveformBounds.getHeight() * line / 4.0f;
        const bool zeroLine = line == 2;
        g.setColour(zeroLine ? juce::Colour(0xff707b8d) : gridColour);
        g.drawLine(waveformBounds.getX(), y, waveformBounds.getRight(), y,
                   zeroLine ? 2.0f : 1.0f);
    }
    for (int line = 0; line <= 4; ++line)
    {
        const float x = waveformBounds.getX() + waveformBounds.getWidth() * line / 4.0f;
        g.setColour(gridColour);
        g.drawLine(x, waveformBounds.getY(), x, waveformBounds.getBottom(), 1.0f);
    }

    g.setColour(accentColour);
    g.strokePath(makeWaveformPath(waveformBounds), juce::PathStrokeType(2.5f));
    if (! waveformTrace.empty())
    {
        g.setColour(rawTraceColour);
        g.strokePath(makeRawTracePath(waveformBounds), juce::PathStrokeType(1.5f));
    }
    const float legendY = panel.getY() + 14.0f;
    g.setFont(juce::Font(juce::FontOptions(14.0f)));
    g.setColour(rawTraceColour);
    g.drawText("DRAWN TRACE", static_cast<int>(waveformBounds.getX()),
               static_cast<int>(legendY), 110, 18, juce::Justification::centredLeft);
    g.setColour(accentColour);
    g.drawText("FITTED SPLINE", static_cast<int>(waveformBounds.getX() + 132.0f),
               static_cast<int>(legendY), 120, 18, juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xffaeb5c3));
    g.drawText("One Waveform Cycle", static_cast<int>(waveformBounds.getX()),
               static_cast<int>(waveformBounds.getBottom() + 10.0f),
               static_cast<int>(waveformBounds.getWidth()), 18,
               juce::Justification::centred);

    const juce::Colour adsrColour(0xff6bc5b4);
    const juce::Colour tuningColour(0xff9b8cff);
    const juce::Colour subharmonicColour(0xffcf8cff);
    const juce::Colour effectColour(0xffff718a);
    const juce::Colour masterColour(0xff55c8e8);
    const auto contentWidth = static_cast<float>(
        logicalWidth - 2 * horizontalContentMargin);
    const auto secondRowColumnWidth =
        contentWidth / static_cast<float>(numSecondRowControls);
    const auto effectColumnWidth =
        contentWidth / static_cast<float>(numEffectControls);
    const auto drawControlGroup = [&g](
        int firstColumn, int columnCount, float columnWidth,
        float top, float height, juce::Colour colour)
    {
        const juce::Rectangle<float> groupBounds(
            static_cast<float>(horizontalContentMargin)
                + firstColumn * columnWidth + 2.0f, top + 2.0f,
            columnCount * columnWidth - 4.0f, height - 4.0f);
        g.setColour(backgroundColour);
        g.fillRoundedRectangle(groupBounds, 10.0f);
        g.setColour(colour.withAlpha(0.75f));
        g.drawRoundedRectangle(groupBounds, 10.0f, 1.5f);
    };
    const juce::Rectangle<float> topControls(
        static_cast<float>(horizontalContentMargin), 508.0f, contentWidth, 128.0f);
    const auto masterControlsWidth = topControls.getWidth() * 0.15f;
    const auto topControlsGap = 12.0f;
    const juce::Rectangle<float> adsrSection(
        topControls.getX(), topControls.getY(),
        topControls.getWidth() - masterControlsWidth - topControlsGap,
        topControls.getHeight());
    const juce::Rectangle<float> masterControls(
        topControls.getRight() - masterControlsWidth, topControls.getY(),
        masterControlsWidth, topControls.getHeight());
    const auto drawPanel = [&g](
        juce::Rectangle<float> bounds, juce::Colour colour)
    {
        bounds = bounds.reduced(2.0f);
        g.setColour(backgroundColour);
        g.fillRoundedRectangle(bounds, 10.0f);
        g.setColour(colour.withAlpha(0.75f));
        g.drawRoundedRectangle(bounds, 10.0f, 1.5f);
    };
    drawPanel(adsrSection, adsrColour);
    drawPanel(masterControls, masterColour);
    drawControlGroup(0, 3, secondRowColumnWidth, 638.0f, 128.0f, tuningColour);
    drawControlGroup(3, 4, secondRowColumnWidth, 638.0f, 128.0f, subharmonicColour);
    drawControlGroup(7, 2, secondRowColumnWidth, 638.0f, 128.0f, tuningColour);
    drawControlGroup(0, 3, effectColumnWidth, 768.0f, 128.0f, effectColour);
    drawControlGroup(3, 3, effectColumnWidth, 768.0f, 128.0f, effectColour);
    drawControlGroup(6, 4, effectColumnWidth, 768.0f, 128.0f, effectColour);

    auto graphArea = adsrGraphBounds.reduced(4.0f, 2.0f);
    g.setColour(adsrColour);
    g.setFont(juce::Font(juce::FontOptions(10.0f, juce::Font::bold)));
    g.drawText("ADSR PREVIEW", graphArea.toNearestInt().reduced(8, 3).removeFromTop(15),
               juce::Justification::centredLeft);

    const auto graph = graphArea.reduced(8.0f, 22.0f);
    g.setColour(gridColour);
    g.drawHorizontalLine(static_cast<int>(graph.getBottom()), graph.getX(), graph.getRight());
    g.drawHorizontalLine(static_cast<int>(graph.getCentreY()), graph.getX(), graph.getRight());

    const auto parameter = [this](const char* id)
    {
        return static_cast<double>(audioProcessor.parameters.getRawParameterValue(id)->load());
    };
    const auto attack = parameter("attack");
    const auto decay = parameter("decay");
    const auto sustain = parameter("sustain");
    const auto release = parameter("release");
    constexpr double sustainPreviewSeconds = 0.15;
    const auto totalTime = attack + decay + sustainPreviewSeconds + release;
    const auto envelopeX = [&graph, totalTime](double time)
    {
        return graph.getX() + graph.getWidth() * static_cast<float>(time / totalTime);
    };
    const auto envelopeY = [&graph](double level)
    {
        return graph.getBottom() - graph.getHeight() * static_cast<float>(level);
    };
    juce::Path envelope;
    envelope.startNewSubPath(envelopeX(0.0), envelopeY(0.0));
    envelope.lineTo(envelopeX(attack), envelopeY(1.0));
    envelope.lineTo(envelopeX(attack + decay), envelopeY(sustain));
    envelope.lineTo(envelopeX(attack + decay + sustainPreviewSeconds), envelopeY(sustain));
    envelope.lineTo(envelopeX(totalTime), envelopeY(0.0));
    g.setColour(adsrColour);
    g.strokePath(envelope, juce::PathStrokeType(2.0f));
}

void DoodleDooAudioProcessorEditor::resized()
{
    const auto logicalWidth = juce::roundToInt(
        static_cast<float>(getWidth()) / editorScale);
    waveformBounds = juce::Rectangle<float>(
        static_cast<float>(horizontalContentMargin) + 18.0f, 173.0f,
        static_cast<float>(logicalWidth - 2 * horizontalContentMargin) - 36.0f, 270.0f);

    const auto placePointerRow = [](auto& labels, auto& sliders,
                                    juce::Rectangle<int> row, int count)
    {
        for (int i = 0; i < count; ++i)
        {
            const auto left = row.getX() + i * row.getWidth() / count;
            const auto right = row.getX() + (i + 1) * row.getWidth() / count;
            auto cell = row.withX(left).withWidth(right - left);
            labels[static_cast<size_t>(i)]->setBounds(
                scaledBounds(cell.removeFromTop(20)));
            sliders[static_cast<size_t>(i)]->setBounds(
                scaledBounds(cell.reduced(4, 0)));
        }
    };

    std::array<juce::Label*, numSecondRowControls> secondMainRowLabels {
        &pitchLabels[0], &pitchLabels[1], &pitchLabels[2],
        &subharmonicLabels[0], &subharmonicLabels[1],
        &subharmonicLabels[2], &subharmonicLabels[3],
        &pitchLabels[3], &pitchLabels[4]
    };
    std::array<juce::Slider*, numSecondRowControls> secondMainRowSliders {
        &pitchSliders[0], &pitchSliders[1], &pitchSliders[2],
        &subharmonicSliders[0], &subharmonicSliders[1],
        &subharmonicSliders[2], &subharmonicSliders[3],
        &pitchSliders[3], &pitchSliders[4]
    };

    std::array<juce::Label*, numEffectControls> effectLabelPointers {};
    std::array<juce::Slider*, numEffectControls> effectSliderPointers {};
    for (size_t i = 0; i < numEffectControls; ++i)
    {
        effectLabelPointers[i] = &effectLabels[i];
        effectSliderPointers[i] = &effectSliders[i];
    }

    const juce::Rectangle<int> topControls(
        horizontalContentMargin, 510, logicalWidth - 2 * horizontalContentMargin, 124);
    const int masterControlsWidth = juce::roundToInt(topControls.getWidth() * 0.15f);
    constexpr int topControlsGap = 12;
    const int adsrSectionWidth = topControls.getWidth() - masterControlsWidth - topControlsGap;
    const int adsrControlsWidth = juce::roundToInt(adsrSectionWidth * 0.55f);
    const int graphWidth = adsrSectionWidth - adsrControlsWidth - topControlsGap;
    const auto adsrControls = topControls.withWidth(adsrControlsWidth);
    const auto graphControls = topControls.withX(
        adsrControls.getRight() + topControlsGap).withWidth(graphWidth);
    auto masterControls = topControls.withX(
        topControls.getRight() - masterControlsWidth).withWidth(masterControlsWidth);
    adsrGraphBounds = graphControls.toFloat();

    const int adsrControlWidth = adsrControls.getWidth() / 4;
    for (int i = 0; i < static_cast<int>(numEnvelopeControls); ++i)
    {
        auto cell = adsrControls.withX(adsrControls.getX() + i * adsrControlWidth)
            .withWidth(adsrControlWidth);
        envelopeLabels[static_cast<size_t>(i)].setBounds(
            scaledBounds(cell.removeFromTop(20)));
        envelopeSliders[static_cast<size_t>(i)].setBounds(
            scaledBounds(cell.reduced(4, 0)));
    }
    masterVolumeLabel.setBounds(scaledBounds(masterControls.removeFromTop(20)));
    masterVolumeSlider.setBounds(scaledBounds(masterControls.reduced(4, 0)));
    placePointerRow(secondMainRowLabels, secondMainRowSliders,
                    { horizontalContentMargin, 640,
                      logicalWidth - 2 * horizontalContentMargin, 124 },
                    static_cast<int>(numSecondRowControls));
    placePointerRow(effectLabelPointers, effectSliderPointers,
                    { horizontalContentMargin, 770,
                      logicalWidth - 2 * horizontalContentMargin, 124 },
                    static_cast<int>(numEffectControls));
    keyboard.setBounds(scaledBounds(
        { 0, 940, logicalWidth, 60 }));

    juce::GlyphArrangement splineLabelGlyphs;
    splineLabelGlyphs.addLineOfText(splineDetailLabel.getFont(),
                                    splineDetailLabel.getText(), 0.0f, 0.0f);
    const auto splineLabelWidth = juce::roundToInt(
        splineLabelGlyphs.getBoundingBox(0, splineLabelGlyphs.getNumGlyphs(), true)
            .getWidth() / editorScale) + 4;
    constexpr int splineSliderWidth = 195;
    constexpr int clearButtonWidth = 108;
    constexpr int splineSliderGap = 4;
    constexpr int clearButtonGap = 8;
    constexpr int buttonRowGap = 8;
    constexpr int loadButtonWidth = 108;
    constexpr int saveButtonWidth = 108;
    constexpr int randomizeButtonWidth = 130;
    constexpr int allNotesOffButtonWidth = 116;
    constexpr int chorusToggleWidth = 152;
    constexpr int monoToggleWidth = 104;
    constexpr int mpeToggleWidth = 88;
    constexpr int aftertouchToggleWidth = 142;

    const auto toggleGap = 12;
    const auto toggleRowWidth = chorusToggleWidth + monoToggleWidth
        + mpeToggleWidth + aftertouchToggleWidth + 3 * toggleGap;
    auto toggleX = (logicalWidth - toggleRowWidth) / 2;

    splineDetailLabel.setBounds(scaledBounds(
        { horizontalContentMargin, 92, splineLabelWidth, 24 }));
    const auto splineSliderX =
        horizontalContentMargin + splineLabelWidth + splineSliderGap;
    splineDetailSlider.setBounds(scaledBounds(
        { splineSliderX, 88, splineSliderWidth, 32 }));
    const auto clearButtonX = splineSliderX + splineSliderWidth + clearButtonGap;
    clearButton.setBounds(scaledBounds(
        { clearButtonX, 88, clearButtonWidth, 34 }));

    auto buttonRowX = 190;
    loadPatchButton.setBounds(scaledBounds({ buttonRowX, 20, loadButtonWidth, 34 }));
    buttonRowX += loadButtonWidth + buttonRowGap;
    savePatchButton.setBounds(scaledBounds({ buttonRowX, 20, saveButtonWidth, 34 }));
    buttonRowX += saveButtonWidth + buttonRowGap;
    randomizeButton.setBounds(scaledBounds({ buttonRowX, 20, randomizeButtonWidth, 34 }));
    buttonRowX += randomizeButtonWidth + buttonRowGap;
    allNotesOffButton.setBounds(
        scaledBounds({ buttonRowX, 20, allNotesOffButtonWidth, 34 }));

    chorusBeforeEffectsButton.setBounds(
        scaledBounds({ toggleX, 902, chorusToggleWidth, 28 }));
    toggleX += chorusToggleWidth + toggleGap;
    monoModeButton.setBounds(scaledBounds({ toggleX, 902, monoToggleWidth, 28 }));
    toggleX += monoToggleWidth + toggleGap;
    mpeModeButton.setBounds(scaledBounds({ toggleX, 902, mpeToggleWidth, 28 }));
    toggleX += mpeToggleWidth + toggleGap;
    aftertouchToModWheelButton.setBounds(
        scaledBounds({ toggleX, 902, aftertouchToggleWidth, 28 }));
}

void DoodleDooAudioProcessorEditor::mouseDown(const juce::MouseEvent& event)
{
    const auto position = event.position * (1.0f / editorScale);
    if (! waveformBounds.contains(position))
        return;

    drawing = true;
    waveformSource.fill(0.0f);
    waveformTrace.clear();
    previousDrawIndex = -1;
    drawAt(position);
    repaint();
}

void DoodleDooAudioProcessorEditor::mouseDrag(const juce::MouseEvent& event)
{
    if (! drawing)
        return;
    drawAt(event.position * (1.0f / editorScale));
    repaint();
}

void DoodleDooAudioProcessorEditor::mouseUp(const juce::MouseEvent& event)
{
    if (! drawing)
        return;
    drawAt(event.position * (1.0f / editorScale));
    drawing = false;
    finishStroke();
    updateProcessorWaveform();
    repaint();
}

void DoodleDooAudioProcessorEditor::timerCallback()
{
    keyboard.setActiveNotes(audioProcessor.getActiveMidiNotes());
    updateModeButtonAvailability();

    if (audioProcessor.consumeMidiActivity())
    {
        roosterFlashLevel = 1.0f;
        roosterFlashHoldTicks = 6;
    }
    else if (roosterFlashHoldTicks > 0)
    {
        --roosterFlashHoldTicks;
    }
    else
    {
        roosterFlashLevel = juce::jmax(0.0f, roosterFlashLevel - 0.05f);
    }

    const int currentVersion = audioProcessor.getWaveformVersion();
    if (currentVersion == observedWaveformVersion)
    {
        repaint();
        return;
    }

    waveformSource = audioProcessor.getWaveformSource();
    waveformTrace = audioProcessor.getWaveformTrace();
    observedWaveformVersion = currentVersion;
    repaint();
}

void DoodleDooAudioProcessorEditor::updateModeButtonAvailability()
{
    monoModeButton.setEnabled(! mpeModeButton.getToggleState());
    mpeModeButton.setEnabled(! monoModeButton.getToggleState());
}

void DoodleDooAudioProcessorEditor::drawAt(juce::Point<float> position)
{
    const float x = juce::jlimit(waveformBounds.getX(), waveformBounds.getRight(), position.x);
    const float y = juce::jlimit(waveformBounds.getY(), waveformBounds.getBottom(), position.y);
    const int index = juce::jlimit(0, DoodleDooAudioProcessor::waveformSourceSize - 1,
        juce::roundToInt((x - waveformBounds.getX()) / waveformBounds.getWidth()
                         * (DoodleDooAudioProcessor::waveformSourceSize - 1)));
    const float value = juce::jlimit(-1.0f, 1.0f,
        (waveformBounds.getCentreY() - y) / (waveformBounds.getHeight() * 0.5f));
    const float phase = (x - waveformBounds.getX()) / waveformBounds.getWidth();
    if (waveformTrace.empty()
        || std::abs(waveformTrace.back().x - phase) > 0.000001f
        || std::abs(waveformTrace.back().y - value) > 0.000001f)
    {
        if (waveformTrace.size() >= 4096)
        {
            DoodleDooAudioProcessor::WaveformTrace reducedTrace;
            reducedTrace.reserve(waveformTrace.size() / 2 + 1);
            for (size_t i = 0; i < waveformTrace.size(); i += 2)
                reducedTrace.push_back(waveformTrace[i]);
            waveformTrace.swap(reducedTrace);
        }
        waveformTrace.emplace_back(phase, value);
    }

    if (previousDrawIndex < 0)
    {
        waveformSource[static_cast<size_t>(index)] = value;
    }
    else
    {
        const int first = std::min(previousDrawIndex, index);
        const int last = std::max(previousDrawIndex, index);
        for (int sample = first; sample <= last; ++sample)
        {
            const float proportion = first == last ? 1.0f
                : static_cast<float>(sample - previousDrawIndex) / (index - previousDrawIndex);
            waveformSource[static_cast<size_t>(sample)] =
                previousDrawValue + (value - previousDrawValue) * proportion;
        }
    }

    previousDrawIndex = index;
    previousDrawValue = value;
    updateProcessorWaveform();
}

void DoodleDooAudioProcessorEditor::finishStroke()
{
    const float edgeValue = 0.5f * (waveformSource.front() + waveformSource.back());
    waveformSource.front() = edgeValue;
    waveformSource.back() = edgeValue;
}

void DoodleDooAudioProcessorEditor::updateProcessorWaveform()
{
    audioProcessor.setWaveform(waveformSource, waveformTrace,
        juce::roundToInt(splineDetailSlider.getValue()));
    observedWaveformVersion = audioProcessor.getWaveformVersion();
}

juce::Path DoodleDooAudioProcessorEditor::makeWaveformPath(juce::Rectangle<float> bounds) const
{
    juce::Path path;
    constexpr int displaySamples = 1024;
    for (int i = 0; i <= displaySamples; ++i)
    {
        const float phase = static_cast<float>(i) / displaySamples;
        const float value = audioProcessor.getWaveformSample(phase);
        const float x = bounds.getX() + bounds.getWidth() * phase;
        const float y = bounds.getCentreY() - value * bounds.getHeight() * 0.45f;
        if (i == 0)
            path.startNewSubPath(x, y);
        else
            path.lineTo(x, y);
    }
    return path;
}

juce::Path DoodleDooAudioProcessorEditor::makeRawTracePath(
    juce::Rectangle<float> bounds) const
{
    juce::Path path;
    for (size_t i = 0; i < waveformTrace.size(); ++i)
    {
        const auto point = juce::Point<float>(
            bounds.getX() + bounds.getWidth() * waveformTrace[i].x,
            bounds.getCentreY() - waveformTrace[i].y * bounds.getHeight() * 0.5f);
        if (i == 0)
            path.startNewSubPath(point);
        else
            path.lineTo(point);
    }
    return path;
}
