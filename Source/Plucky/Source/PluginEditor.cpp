#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    const juce::Colour backgroundColour(0xff000000);
    const juce::Colour textColour(0xffe8ebf2);
    const juce::Colour sineColour(0xffffe66d);
    const juce::Colour sawColour(0xffffc247);
    const juce::Colour squareColour(0xffff9138);
    const juce::Colour mixedColour(0xff55d68b);
    const juce::Colour accentColour(0xff55c8e8);
    const juce::Colour effectColour(0xfff778a1);
    const juce::Colour tuningColour(0xff9b8cff);
    const juce::Colour subharmonicColour(0xffcf8cff);
    constexpr float editorScale = 0.8f;
    constexpr int pitchHeaderGroupGap = 8;
    constexpr int pitchHeaderCellWidth = 108;
    constexpr int pitchHeaderPadding = 6;
    constexpr int pitchHeaderGroupY = 10;
    constexpr int pitchHeaderGroupHeight = 108;
    constexpr int pitchHeaderFirstGroupWidth =
        pitchHeaderCellWidth * 3 + pitchHeaderPadding * 2;
    constexpr int pitchHeaderSecondGroupWidth =
        pitchHeaderCellWidth * 2 + pitchHeaderPadding * 2;
    constexpr int pitchHeaderThirdGroupWidth =
        pitchHeaderCellWidth + pitchHeaderPadding * 2;
    constexpr int pitchHeaderTotalWidth = pitchHeaderFirstGroupWidth
        + pitchHeaderGroupGap + pitchHeaderSecondGroupWidth
        + pitchHeaderGroupGap + pitchHeaderThirdGroupWidth;
    constexpr int buttonGap = 8;
    constexpr int randomizeButtonsX = 18;
    constexpr int randomizeAllButtonWidth = 132;
    constexpr int randomizeOscillatorsButtonWidth = 178;
    constexpr int randomizeAdsrButtonWidth = 140;
    constexpr int randomizeEffectsButtonWidth = 140;
    constexpr int roosterImageWidth = 122;
    constexpr int pitchHeaderButtonRight = randomizeButtonsX
        + randomizeAllButtonWidth + randomizeOscillatorsButtonWidth
        + randomizeAdsrButtonWidth + randomizeEffectsButtonWidth
        + buttonGap * 3;

    juce::Rectangle<int> scaledBounds(juce::Rectangle<int> bounds)
    {
        return bounds.toFloat()
            .transformedBy(juce::AffineTransform::scale(editorScale))
            .toNearestInt();
    }

    int getPitchHeaderStartX(int logicalWidth)
    {
        constexpr int rightMargin = 18;
        const auto imageLeft = logicalWidth - rightMargin - roosterImageWidth;
        return pitchHeaderButtonRight
            + (imageLeft - pitchHeaderButtonRight - pitchHeaderTotalWidth) / 2;
    }
}

PluckyAudioProcessorEditor::PluckyAudioProcessorEditor(PluckyAudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor)
{
    titleTypeface = juce::Typeface::createSystemTypefaceFor(
        BinaryData::OrbitronBold_ttf, BinaryData::OrbitronBold_ttfSize);
    if (titleTypeface == nullptr)
        juce::Logger::writeToLog("Plucky: failed to load embedded Orbitron font.");

    const auto knobSvg = juce::String::fromUTF8(
        reinterpret_cast<const char*>(BinaryData::knob_slider_fixed_narrow_svg),
        BinaryData::knob_slider_fixed_narrow_svgSize);
    const auto scaleSvg = juce::String::fromUTF8(
        reinterpret_cast<const char*>(BinaryData::knob_scale_fixed_svg),
        BinaryData::knob_scale_fixed_svgSize);
    const auto roosterImage = juce::ImageCache::getFromMemory(
        BinaryData::rooster_solid_jpg, BinaryData::rooster_solid_jpgSize);
    if (roosterImage.isNull())
        juce::Logger::writeToLog("Plucky: failed to load BroodyHen rooster artwork.");
    roosterImageComponent.setImage(roosterImage);
    roosterImageComponent.setImagePlacement(
        juce::RectanglePlacement::centred
            | juce::RectanglePlacement::onlyReduceInSize);
    addAndMakeVisible(roosterImageComponent);

    constexpr std::array<const char*, numControls> parameterIds {
        "sinePhase", "sawPhase", "sawShape", "squarePhase", "squarePwm",
        "sineStartVolume", "sineEndVolume", "sineVolumeTime",
        "sawStartVolume", "sawEndVolume", "sawVolumeTime",
        "squareStartVolume", "squareEndVolume", "squareVolumeTime",
        "attack", "decay", "sustain", "sustainDecayTime",
        "sustainDecayShape", "release", "masterVolume",
        "bitcrushDepth", "bitcrushRate", "bitcrushMix",
        "fuzzDrive", "fuzzBias", "fuzzMix",
        "chorusRate", "chorusDepth", "chorusDetune", "chorusMix",
        "fineTune", "pitchRandomization", "glideTime",
        "subOctaveLevel", "subTwoOctavesLevel",
        "subOctavePhase", "subTwoOctavesPhase", "bendDepth", "modDepth",
        "sineFineTune", "sawFineTune", "squareFineTune", "sinePhaseDistortion"
    };
    constexpr std::array<const char*, numControls> labels {
        "SINE PHASE", "SAW PHASE", "SAW SHAPE", "SQUARE PHASE", "SQUARE PWM",
        "SINE START", "SINE END", "SINE TIME",
        "SAW START", "SAW END", "SAW TIME",
        "SQUARE START", "SQUARE END", "SQUARE TIME",
        "ATTACK", "DECAY", "SUSTAIN", "S DECAY TIME",
        "S DECAY SHAPE", "RELEASE", "MASTER",
        "BIT DEPTH", "CRUSH RATE", "CRUSH MIX",
        "FUZZ DRIVE", "FUZZ BIAS", "FUZZ MIX",
        "CHORUS RATE", "CHORUS DEPTH", "CHORUS DETUNE", "CHORUS MIX",
        "FINE (CENTS)", "PITCH RANDOM", "POLYGLIDE",
        "SUB -1 OCT", "SUB -2 OCT", "SUB -1 PHASE", "SUB -2 PHASE",
        "BEND DEPTH", "MOD DEPTH", "SINE FINE", "SAW FINE", "SQUARE FINE",
        "SINE DISTORT"
    };

    constexpr size_t pitchControlStart =
        numWaveformControls + numVolumeControls + numEnvelopeControls
        + numEffectControls;
    for (size_t i = 0; i < numControls; ++i)
    {
        const auto controlColour = i == 40 ? sineColour
            : i == 41 ? sawColour
            : i == 42 ? squareColour
            : i == 43 ? sineColour
            : i >= pitchControlStart
                ? (i < pitchControlStart + 3 || i >= pitchControlStart + 7
                    ? tuningColour : subharmonicColour)
            : i >= numWaveformControls + numVolumeControls
                + numEnvelopeControls ? effectColour
            : i == 0 || i == 40 || (i >= 5 && i <= 7) ? sineColour
            : i == 1 || i == 2 || i == 41 || (i >= 8 && i <= 10) ? sawColour
            : i == 3 || i == 4 || i == 42 || (i >= 11 && i <= 13) ? squareColour
            : accentColour;
        auto& label = controlLabels[i];
        auto& slider = controlSliders[i];
        label.setText(labels[i], juce::dontSendNotification);
        label.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        label.setJustificationType(juce::Justification::centred);
        label.setColour(juce::Label::textColourId,
                        i < numWaveformControls + numVolumeControls
                            || i >= pitchControlStart
                            ? controlColour : textColour);
        addAndMakeVisible(label);

        slider.setTextBoxFontSize(11.0f);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 70, 16);
        slider.setColour(juce::Slider::textBoxTextColourId, textColour);
        slider.setColour(juce::Slider::textBoxBackgroundColourId, backgroundColour);
        if (! slider.setSvgAssets(
                knobSvg, scaleSvg, juce::Colours::black, controlColour,
                controlColour.withMultipliedBrightness(0.5f).withAlpha(0.75f)))
            juce::Logger::writeToLog("Plucky: failed to load SVG rotary artwork.");
        addAndMakeVisible(slider);

        controlAttachments[i] =
            std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                audioProcessor.parameters, parameterIds[i], slider);
    }

    for (const auto i : { size_t(0), size_t(1), size_t(3) })
        controlSliders[i].setTextValueSuffix(" deg");
    for (const auto i : { size_t(2), size_t(4), size_t(5), size_t(6),
                          size_t(8), size_t(9), size_t(11), size_t(12) })
        controlSliders[i].setTextValueSuffix(" %");
    for (const auto i : { size_t(7), size_t(10), size_t(13), size_t(14),
                          size_t(15), size_t(17), size_t(19) })
        controlSliders[i].setTextValueSuffix(" s");
    controlSliders[16].textFromValueFunction = [](double value)
    {
        return juce::String(juce::roundToInt(value * 100.0)) + " %";
    };
    controlSliders[16].valueFromTextFunction = [](const juce::String& text)
    {
        return text.getDoubleValue() / 100.0;
    };
    controlSliders[18].textFromValueFunction = [](double value)
    {
        return juce::String(value, 2) + "x";
    };
    controlSliders[18].valueFromTextFunction = [](const juce::String& text)
    {
        return text.getDoubleValue();
    };
    controlSliders[20].setTextValueSuffix(" %");
    controlSliders[21].textFromValueFunction = [](double value)
    {
        return juce::String(juce::roundToInt(value)) + " bits";
    };
    controlSliders[21].valueFromTextFunction = [](const juce::String& text)
    {
        return text.getDoubleValue();
    };
    controlSliders[22].textFromValueFunction = [](double value)
    {
        return juce::String(juce::roundToInt(value)) + "x";
    };
    controlSliders[22].valueFromTextFunction = [](const juce::String& text)
    {
        return text.getDoubleValue();
    };
    controlSliders[23].setTextValueSuffix(" %");
    controlSliders[24].setTextValueSuffix(" dB");
    controlSliders[25].setTextValueSuffix(" %");
    controlSliders[26].setTextValueSuffix(" %");
    controlSliders[27].setTextValueSuffix(" Hz");
    controlSliders[28].setTextValueSuffix(" ms");
    controlSliders[29].setTextValueSuffix(" cents");
    controlSliders[30].setTextValueSuffix(" %");
    controlSliders[31].setColourZeroAtCentre(true);
    controlSliders[31].setTextValueSuffix(" cents");
    controlSliders[32].setTextValueSuffix(" cents");
    controlSliders[33].setTextValueSuffix(" ms");
    controlSliders[34].setTextValueSuffix(" %");
    controlSliders[35].setTextValueSuffix(" %");
    controlSliders[36].setTextValueSuffix(" deg");
    controlSliders[37].setTextValueSuffix(" deg");
    controlSliders[38].setTextValueSuffix(" st");
    controlSliders[39].setTextValueSuffix(" st");
    controlSliders[38].setNumDecimalPlacesToDisplay(1);
    controlSliders[39].setNumDecimalPlacesToDisplay(2);
    for (const auto i : { size_t(40), size_t(41), size_t(42) })
    {
        controlSliders[i].setColourZeroAtCentre(true);
        controlSliders[i].setTextValueSuffix(" cents");
    }
    controlSliders[43].setTextValueSuffix(" %");

    constexpr std::array<const char*, 3> effectGroupTitles {
        "Bit Crusher", "Fuzz Drive", "Chorus"
    };
    for (size_t i = 0; i < effectGroupLabels.size(); ++i)
    {
        auto& label = effectGroupLabels[i];
        label.setText(effectGroupTitles[i], juce::dontSendNotification);
        label.setFont(juce::Font(juce::FontOptions(11.0f, juce::Font::bold)));
        label.setJustificationType(juce::Justification::centredLeft);
        label.setColour(juce::Label::textColourId, effectColour);
        addAndMakeVisible(label);
    }

    chorusBeforeEffectsButton.setButtonText("CHORUS BEFORE FX");
    chorusBeforeEffectsButton.setColour(juce::ToggleButton::textColourId, textColour);
    chorusBeforeEffectsButton.setColour(juce::ToggleButton::tickColourId, effectColour);
    chorusBeforeEffectsButton.setColour(
        juce::ToggleButton::tickDisabledColourId, effectColour.withAlpha(0.45f));
    chorusBeforeEffectsButton.setLookAndFeel(&chorusOrderToggleLookAndFeel);
    chorusBeforeEffectsAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            audioProcessor.parameters, "chorusBeforeEffects", chorusBeforeEffectsButton);
    addAndMakeVisible(chorusBeforeEffectsButton);

    const auto setButtonColours = [this](juce::TextButton& button, juce::Colour fill)
    {
        button.setColour(juce::TextButton::buttonColourId, fill);
        button.setColour(juce::TextButton::textColourOffId, textColour);
        addAndMakeVisible(button);
    };
    setButtonColours(loadPresetButton, juce::Colour(0xff30343e));
    setButtonColours(savePresetButton, juce::Colour(0xff30343e));
    setButtonColours(randomizeAllButton, juce::Colour(0xff7a252c));
    setButtonColours(randomizeOscillatorsButton, juce::Colour(0xff7a252c));
    setButtonColours(randomizeAdsrButton, juce::Colour(0xff7a252c));
    setButtonColours(randomizeEffectsButton, juce::Colour(0xff7a252c));
    setButtonColours(allNotesOffButton, juce::Colour(0xff7a252c));
    loadPresetButton.onClick = [this] { showPresetChooser(false); };
    savePresetButton.onClick = [this] { showPresetChooser(true); };
    randomizeAllButton.onClick = [this] { audioProcessor.randomizeParameters(); };
    randomizeOscillatorsButton.onClick = [this] { audioProcessor.randomizeOscillators(); };
    randomizeAdsrButton.onClick = [this] { audioProcessor.randomizeAdsr(); };
    randomizeEffectsButton.onClick = [this] { audioProcessor.randomizeEffects(); };
    allNotesOffButton.onClick = [this] { audioProcessor.stopAllNotes(); };

    for (auto& graph : graphs)
        addAndMakeVisible(graph);

    mixPreviewTimeSlider.setSliderStyle(juce::Slider::LinearHorizontal);
    mixPreviewTimeSlider.setLookAndFeel(&mixPreviewSliderLookAndFeel);
    mixPreviewTimeSlider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
    mixPreviewTimeSlider.setRange(0.0, 3.0, 0.01);
    mixPreviewTimeSlider.setValue(0.0, juce::dontSendNotification);
    mixPreviewTimeSlider.setColour(juce::Slider::trackColourId, mixedColour);
    mixPreviewTimeSlider.setColour(juce::Slider::thumbColourId, mixedColour);
    mixPreviewTimeSlider.setColour(juce::Slider::backgroundColourId,
                                   juce::Colour(0xff171b22));
    mixPreviewTimeSlider.onValueChange = [this]
    {
        mixPreviewTimeLabel.setText(
            juce::String(mixPreviewTimeSlider.getValue(), 2) + " s",
            juce::dontSendNotification);
        timerCallback();
    };
    mixPreviewTimeLabel.setText("0.00 s", juce::dontSendNotification);
    mixPreviewTimeLabel.setFont(juce::Font(juce::FontOptions(10.0f)));
    mixPreviewTimeLabel.setJustificationType(juce::Justification::centredRight);
    mixPreviewTimeLabel.setColour(juce::Label::textColourId, mixedColour);
    addAndMakeVisible(mixPreviewTimeSlider);
    addAndMakeVisible(mixPreviewTimeLabel);

    keyboard.setKeyColours(juce::Colour(0xff0d3545), juce::Colour(0xff102753),
                           juce::Colour(0xff00e5ff), juce::Colour(0xff007f99),
                           juce::Colour(0xff23468f));
    keyboard.setMidiMessageCallback([this](const juce::MidiMessage& message)
    {
        audioProcessor.enqueueKeyboardMidiMessage(message);
    });
    addAndMakeVisible(keyboard);

    setSize(1200, 878);
    timerCallback();
    startTimerHz(20);
}

PluckyAudioProcessorEditor::~PluckyAudioProcessorEditor()
{
    stopTimer();
}

void PluckyAudioProcessorEditor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(backgroundColour);
    graphics.setColour(textColour);
    graphics.setFont(titleTypeface != nullptr
        ? juce::FontOptions(19.0f).withTypeface(titleTypeface)
        : juce::FontOptions(19.0f, juce::Font::bold));
    graphics.drawText("PLUCKY", 16, 8, 200, 26, juce::Justification::centredLeft);
    const auto pitchHeaderStartX = getPitchHeaderStartX(
        juce::roundToInt(static_cast<float>(getWidth()) / editorScale));
    graphics.setColour(sawColour);
    graphics.setFont(juce::Font(juce::FontOptions(12.0f, juce::Font::bold)));
    graphics.drawFittedText(
        "Three oscillator synth for plucked, percussive, and a lot of other weird sounds",
        juce::Rectangle<int>(
            16, 38, juce::jmax(1, juce::roundToInt(
                static_cast<float>(pitchHeaderStartX) * editorScale) - 24), 30),
        juce::Justification::topLeft, 2);
    graphics.setColour(juce::Colour(0xff30343e));
    graphics.drawHorizontalLine(106, 16.0f, static_cast<float>(getWidth() - 16));

    graphics.addTransform(juce::AffineTransform::scale(editorScale));
    const auto drawGroupBox = [&graphics](juce::Rectangle<float> bounds,
                                          juce::Colour colour)
    {
        graphics.setColour(colour.withAlpha(0.035f));
        graphics.fillRoundedRectangle(bounds, 8.0f);
        graphics.setColour(colour.withAlpha(0.7f));
        graphics.drawRoundedRectangle(bounds, 8.0f, 1.5f);
    };

    drawGroupBox({ static_cast<float>(pitchHeaderStartX),
                   static_cast<float>(pitchHeaderGroupY),
                   static_cast<float>(pitchHeaderFirstGroupWidth),
                   static_cast<float>(pitchHeaderGroupHeight) }, tuningColour);
    drawGroupBox({ static_cast<float>(pitchHeaderStartX + pitchHeaderFirstGroupWidth
                                      + pitchHeaderGroupGap),
                   static_cast<float>(pitchHeaderGroupY),
                   static_cast<float>(pitchHeaderSecondGroupWidth),
                   static_cast<float>(pitchHeaderGroupHeight) }, tuningColour);
    drawGroupBox({ static_cast<float>(pitchHeaderStartX + pitchHeaderFirstGroupWidth
                                      + pitchHeaderGroupGap + pitchHeaderSecondGroupWidth
                                      + pitchHeaderGroupGap),
                   static_cast<float>(pitchHeaderGroupY),
                   static_cast<float>(pitchHeaderThirdGroupWidth),
                   static_cast<float>(pitchHeaderGroupHeight) }, accentColour);

    constexpr float contentX = 18.0f;
    const auto contentWidth = static_cast<float>(getWidth()) / editorScale - 36.0f;
    constexpr int oscillatorCount = 3;
    const std::array<juce::Colour, oscillatorCount> oscillatorColours {
        sineColour, sawColour, squareColour
    };
    for (int i = 0; i < oscillatorCount; ++i)
    {
        const auto left = contentX + static_cast<float>(i) * contentWidth
            / static_cast<float>(oscillatorCount);
        const auto right = contentX + static_cast<float>(i + 1) * contentWidth
            / static_cast<float>(oscillatorCount);
        drawGroupBox({ left + 2.0f, 126.0f, right - left - 4.0f, 336.0f },
                     oscillatorColours[static_cast<size_t>(i)]);
    }

    const auto sineControlColumnWidth =
        contentWidth / static_cast<float>(oscillatorCount);
    constexpr float dividerStrokeWidth = 1.5f;
    for (int i = 0; i < oscillatorCount; ++i)
    {
        const auto groupLeft = contentX + static_cast<float>(i) * sineControlColumnWidth;
        graphics.setColour(oscillatorColours[static_cast<size_t>(i)].withAlpha(0.65f));
        const auto graphDividerX = groupLeft + sineControlColumnWidth * 0.5f;
        graphics.drawLine(graphDividerX, 132.0f, graphDividerX, 216.0f,
                          dividerStrokeWidth);
    }

    const auto graphColumnWidth = contentWidth * 0.5f;
    drawGroupBox({ contentX + 2.0f, 464.0f, graphColumnWidth - 4.0f, 264.0f },
                 mixedColour);
    drawGroupBox({ contentX + graphColumnWidth + 2.0f, 464.0f,
                   graphColumnWidth - 4.0f, 380.0f }, accentColour);
    drawGroupBox({ contentX + 2.0f, 730.0f,
                   graphColumnWidth - 4.0f, 114.0f }, subharmonicColour);
    constexpr std::array<int, 3> effectGroupFirstColumns { 0, 3, 6 };
    constexpr std::array<int, 3> effectGroupColumnCounts { 3, 3, 4 };
    const auto effectColumnWidth = contentWidth / 10.0f;
    for (size_t i = 0; i < effectGroupFirstColumns.size(); ++i)
    {
        const auto groupX = contentX
            + static_cast<float>(effectGroupFirstColumns[i]) * effectColumnWidth;
        const auto groupWidth =
            static_cast<float>(effectGroupColumnCounts[i]) * effectColumnWidth;
        drawGroupBox({ groupX + 2.0f, 846.0f, groupWidth - 4.0f, 138.0f },
                     effectColour);
    }
}

void PluckyAudioProcessorEditor::resized()
{
    auto logicalBounds = juce::Rectangle<int>(
        0, 0,
        juce::roundToInt(static_cast<float>(getWidth()) / editorScale),
        juce::roundToInt(static_cast<float>(getHeight()) / editorScale));
    constexpr int loadButtonWidth = 120;
    constexpr int saveButtonWidth = 120;
    constexpr int allNotesOffButtonWidth = 145;
    auto buttonX = 148;
    constexpr int buttonY = 12;
    loadPresetButton.setBounds(scaledBounds({ buttonX, buttonY, loadButtonWidth, 28 }));
    buttonX += loadButtonWidth + buttonGap;
    savePresetButton.setBounds(scaledBounds({ buttonX, buttonY, saveButtonWidth, 28 }));
    buttonX += saveButtonWidth + buttonGap;
    allNotesOffButton.setBounds(
        scaledBounds({ buttonX, buttonY, allNotesOffButtonWidth, 28 }));
    buttonX = randomizeButtonsX;
    constexpr int randomizeButtonsY = 78;
    randomizeAllButton.setBounds(scaledBounds(
        { buttonX, randomizeButtonsY, randomizeAllButtonWidth, 28 }));
    buttonX += randomizeAllButtonWidth + buttonGap;
    randomizeOscillatorsButton.setBounds(scaledBounds(
        { buttonX, randomizeButtonsY, randomizeOscillatorsButtonWidth, 28 }));
    buttonX += randomizeOscillatorsButtonWidth + buttonGap;
    randomizeAdsrButton.setBounds(scaledBounds(
        { buttonX, randomizeButtonsY, randomizeAdsrButtonWidth, 28 }));
    buttonX += randomizeAdsrButtonWidth + buttonGap;
    randomizeEffectsButton.setBounds(scaledBounds(
        { buttonX, randomizeButtonsY, randomizeEffectsButtonWidth, 28 }));
    const auto pitchHeaderStartX = getPitchHeaderStartX(logicalBounds.getRight());
    const auto setHeaderPitchControls = [this](
        juce::Rectangle<int> groupBounds, const size_t* controlIndexes,
        size_t controlCount)
    {
        auto controlsRow = groupBounds.reduced(pitchHeaderPadding, 4);
        for (size_t i = 0; i < controlCount; ++i)
        {
            const auto left = controlsRow.getX()
                + static_cast<int>(i * static_cast<size_t>(controlsRow.getWidth())
                                   / controlCount);
            const auto right = controlsRow.getX()
                + static_cast<int>((i + 1)
                    * static_cast<size_t>(controlsRow.getWidth()) / controlCount);
            auto cell = controlsRow.withX(left).withWidth(right - left).reduced(2, 0);
            const auto controlIndex = controlIndexes[i];
            controlLabels[controlIndex].setBounds(scaledBounds(cell.removeFromTop(20)));
            controlSliders[controlIndex].setBounds(scaledBounds(cell));
        }
    };
    constexpr std::array<size_t, 3> globalPitchControlIndexes { 31, 32, 33 };
    constexpr std::array<size_t, 2> performancePitchControlIndexes { 38, 39 };
    const juce::Rectangle<int> globalPitchGroupBounds(
        pitchHeaderStartX, pitchHeaderGroupY,
        pitchHeaderFirstGroupWidth, pitchHeaderGroupHeight);
    const juce::Rectangle<int> performancePitchGroupBounds(
        pitchHeaderStartX + pitchHeaderFirstGroupWidth + pitchHeaderGroupGap,
        pitchHeaderGroupY, pitchHeaderSecondGroupWidth, pitchHeaderGroupHeight);
    const juce::Rectangle<int> masterVolumeGroupBounds(
        pitchHeaderStartX + pitchHeaderFirstGroupWidth + pitchHeaderGroupGap
            + pitchHeaderSecondGroupWidth + pitchHeaderGroupGap,
        pitchHeaderGroupY, pitchHeaderThirdGroupWidth, pitchHeaderGroupHeight);
    setHeaderPitchControls(globalPitchGroupBounds,
                           globalPitchControlIndexes.data(),
                           globalPitchControlIndexes.size());
    setHeaderPitchControls(performancePitchGroupBounds,
                           performancePitchControlIndexes.data(),
                           performancePitchControlIndexes.size());
    constexpr std::array<size_t, 1> masterVolumeControlIndexes { 20 };
    setHeaderPitchControls(masterVolumeGroupBounds,
                           masterVolumeControlIndexes.data(),
                           masterVolumeControlIndexes.size());
    roosterImageComponent.setBounds(scaledBounds(
        { logicalBounds.getRight() - 18 - roosterImageWidth, 0,
          roosterImageWidth, roosterImageWidth }));

    auto area = logicalBounds.reduced(18, 8);
    area.removeFromTop(120);

    constexpr int oscillatorCount = 3;
    auto oscillatorGraphsRow = area.removeFromTop(92);
    for (int group = 0; group < oscillatorCount; ++group)
    {
        const auto groupLeft = oscillatorGraphsRow.getX()
            + group * oscillatorGraphsRow.getWidth() / oscillatorCount;
        const auto groupRight = oscillatorGraphsRow.getX()
            + (group + 1) * oscillatorGraphsRow.getWidth() / oscillatorCount;
        const auto groupWidth = groupRight - groupLeft;
        const auto graphDividerX = groupLeft + groupWidth / 2;
        graphs[static_cast<size_t>(group + 1)].setBounds(scaledBounds(
            oscillatorGraphsRow.withX(groupLeft)
                .withWidth(graphDividerX - groupLeft).reduced(4, 0)));
        graphs[static_cast<size_t>(group + 4)].setBounds(scaledBounds(
            oscillatorGraphsRow.withX(graphDividerX)
                .withWidth(groupRight - graphDividerX).reduced(4, 0)));
    }
    area.removeFromTop(6);

    const auto setControlRow = [this](juce::Rectangle<int> controlsRow,
                                      size_t firstControl, size_t controlCount)
    {
        for (size_t i = 0; i < controlCount; ++i)
        {
            const auto left = controlsRow.getX()
                + static_cast<int>(i * static_cast<size_t>(controlsRow.getWidth()) / controlCount);
            const auto right = controlsRow.getX()
                + static_cast<int>((i + 1) * static_cast<size_t>(controlsRow.getWidth()) / controlCount);
            auto cell = controlsRow.withX(left).withWidth(right - left).reduced(2, 0);
            controlLabels[firstControl + i].setBounds(scaledBounds(cell.removeFromTop(20)));
            controlSliders[firstControl + i].setBounds(scaledBounds(cell));
        }
    };

    auto oscillatorTopControlsRow = area.removeFromTop(114);
    constexpr std::array<std::array<size_t, 3>, oscillatorCount> oscillatorTopControlIndexes {{
        {{ 0, 43, 40 }},
        {{ 1, 2, 41 }},
        {{ 3, 4, 42 }}
    }};
    constexpr std::array<size_t, oscillatorCount> oscillatorTopControlCounts { 3, 3, 3 };
    const auto setOscillatorControlRow = [this, oscillatorCount](
        juce::Rectangle<int> controlsRow,
        const std::array<std::array<size_t, 3>, oscillatorCount>& controlIndexes,
        const std::array<size_t, oscillatorCount>& controlCounts)
    {
        for (int group = 0; group < oscillatorCount; ++group)
        {
            const auto groupLeft = controlsRow.getX()
                + group * controlsRow.getWidth() / oscillatorCount;
            const auto groupRight = controlsRow.getX()
                + (group + 1) * controlsRow.getWidth() / oscillatorCount;
            const auto groupWidth = groupRight - groupLeft;
            const auto groupIndex = static_cast<size_t>(group);
            const auto controlCount = controlCounts[groupIndex];
            for (size_t control = 0; control < controlCount; ++control)
            {
                const auto left = groupLeft
                    + static_cast<int>(control * static_cast<size_t>(groupWidth)
                                       / controlCount);
                const auto right = groupLeft
                    + static_cast<int>((control + 1) * static_cast<size_t>(groupWidth)
                                       / controlCount);
                auto cell = controlsRow.withX(left).withWidth(right - left).reduced(2, 0);
                const auto controlIndex = controlIndexes[groupIndex][control];
                controlLabels[controlIndex].setBounds(scaledBounds(cell.removeFromTop(20)));
                controlSliders[controlIndex].setBounds(scaledBounds(cell));
            }
        }
    };
    setOscillatorControlRow(oscillatorTopControlsRow,
                            oscillatorTopControlIndexes, oscillatorTopControlCounts);
    area.removeFromTop(6);

    auto oscillatorVolumeControlsRow = area.removeFromTop(114);
    constexpr std::array<std::array<size_t, 3>, oscillatorCount> oscillatorVolumeControlIndexes {{
        {{ 5, 6, 7 }},
        {{ 8, 9, 10 }},
        {{ 11, 12, 13 }}
    }};
    constexpr std::array<size_t, oscillatorCount> oscillatorVolumeControlCounts { 3, 3, 3 };
    setOscillatorControlRow(oscillatorVolumeControlsRow,
                            oscillatorVolumeControlIndexes, oscillatorVolumeControlCounts);
    area.removeFromTop(6);

    auto graphRow = area.removeFromTop(260);
    const auto graphColumnWidth = graphRow.getWidth() / 2;
    auto mixedGraphColumn = graphRow.withWidth(graphColumnWidth);
    auto envelopeGraphColumn = graphRow.withX(graphRow.getX() + graphColumnWidth)
        .withWidth(graphRow.getWidth() - graphColumnWidth);
    auto previewRow = mixedGraphColumn.removeFromBottom(26);
    graphs[0].setBounds(scaledBounds(mixedGraphColumn.reduced(4, 0)));
    mixPreviewTimeLabel.setBounds(scaledBounds(previewRow.removeFromRight(58)));
    mixPreviewTimeSlider.setBounds(scaledBounds(previewRow.reduced(4, 2)));
    graphs[7].setBounds(scaledBounds(envelopeGraphColumn.reduced(4, 0)));

    area.removeFromTop(6);
    auto oscillatorAndEnvelopeControlsRow = area.removeFromTop(110);
    const auto halfControlsWidth = oscillatorAndEnvelopeControlsRow.getWidth() / 2;
    auto pitchControlsArea =
        oscillatorAndEnvelopeControlsRow.withWidth(halfControlsWidth);
    auto envelopeControlsArea = oscillatorAndEnvelopeControlsRow
        .withX(oscillatorAndEnvelopeControlsRow.getX() + halfControlsWidth)
        .withWidth(oscillatorAndEnvelopeControlsRow.getWidth() - halfControlsWidth);
    constexpr size_t pitchControlStart =
        numWaveformControls + numVolumeControls + numEnvelopeControls
        + numEffectControls;
    setControlRow(pitchControlsArea, pitchControlStart + 3, 4);
    setControlRow(envelopeControlsArea,
                  numWaveformControls + numVolumeControls,
                  numEnvelopeControls - 1);
    area.removeFromTop(6);

    const auto effectsHeaderRow = area.removeFromTop(24);
    constexpr std::array<int, 3> effectGroupFirstColumns { 0, 3, 6 };
    constexpr std::array<int, 3> effectGroupColumnCounts { 3, 3, 4 };
    for (size_t i = 0; i < effectGroupLabels.size(); ++i)
    {
        const auto groupX = effectsHeaderRow.getX()
            + effectGroupFirstColumns[i] * effectsHeaderRow.getWidth() / 10;
        const auto groupWidth =
            effectGroupColumnCounts[i] * effectsHeaderRow.getWidth() / 10;
        effectGroupLabels[i].setBounds(scaledBounds(
            { groupX + 10, effectsHeaderRow.getY(),
              juce::jmin(180, groupWidth - 20), effectsHeaderRow.getHeight() }));
    }
    constexpr int chorusToggleWidth = 160;
    chorusBeforeEffectsButton.setBounds(scaledBounds(
        effectsHeaderRow.withX(effectsHeaderRow.getRight() - chorusToggleWidth - 2)
            .withWidth(chorusToggleWidth)));
    auto effectsRow = area.removeFromTop(110);
    constexpr size_t effectControlStart =
        numWaveformControls + numVolumeControls + numEnvelopeControls;
    for (size_t column = 0; column < 10; ++column)
    {
        const auto left = effectsRow.getX()
            + static_cast<int>(column * static_cast<size_t>(effectsRow.getWidth()) / 10);
        const auto right = effectsRow.getX()
            + static_cast<int>((column + 1) * static_cast<size_t>(effectsRow.getWidth()) / 10);
        auto cell = effectsRow.withX(left).withWidth(right - left).reduced(2, 0);
        const auto controlIndex = effectControlStart + column;
        controlLabels[controlIndex].setBounds(scaledBounds(cell.removeFromTop(20)));
        controlSliders[controlIndex].setBounds(scaledBounds(cell));
    }
    area.removeFromTop(6);
    keyboard.setBounds(scaledBounds(area.removeFromBottom(85)));
}

void PluckyAudioProcessorEditor::timerCallback()
{
    const auto getParameter = [this](const char* parameterId)
    {
        return audioProcessor.parameters.getRawParameterValue(parameterId)->load();
    };
    const auto sineStartVolume = getParameter("sineStartVolume") / 100.0f;
    const auto sineEndVolume = getParameter("sineEndVolume") / 100.0f;
    const auto sawStartVolume = getParameter("sawStartVolume") / 100.0f;
    const auto sawEndVolume = getParameter("sawEndVolume") / 100.0f;
    const auto squareStartVolume = getParameter("squareStartVolume") / 100.0f;
    const auto squareEndVolume = getParameter("squareEndVolume") / 100.0f;
    const auto squareVolumeTime = getParameter("squareVolumeTime");
    const auto previewTime = static_cast<float>(mixPreviewTimeSlider.getValue());
    const auto volumeAtPreviewTime = [previewTime, &getParameter](
                                         const char* startId, const char* endId,
                                         const char* timeId)
    {
        const auto start = getParameter(startId) / 100.0f;
        const auto end = getParameter(endId) / 100.0f;
        const auto duration = juce::jmax(0.01f, getParameter(timeId));
        const auto proportion = juce::jlimit(0.0f, 1.0f, previewTime / duration);
        return start + (end - start) * proportion;
    };
    const auto sinePreviewVolume = volumeAtPreviewTime(
        "sineStartVolume", "sineEndVolume", "sineVolumeTime");
    const auto sawPreviewVolume = volumeAtPreviewTime(
        "sawStartVolume", "sawEndVolume", "sawVolumeTime");
    const auto squarePreviewVolume = volumeAtPreviewTime(
        "squareStartVolume", "squareEndVolume", "squareVolumeTime");

    for (size_t i = 0; i < 4; ++i)
        graphs[i].setWaveformControls(
            getParameter("sinePhase") / 360.0f, sinePreviewVolume,
            getParameter("sawPhase") / 360.0f, sawPreviewVolume,
            getParameter("sawShape"), getParameter("squarePhase") / 360.0f,
            squarePreviewVolume, getParameter("squarePwm"),
            getParameter("sinePhaseDistortion") / 100.0f);

    graphs[4].setVolumeCurve(sineStartVolume, sineEndVolume,
                             getParameter("sineVolumeTime"));
    graphs[5].setVolumeCurve(sawStartVolume, sawEndVolume,
                             getParameter("sawVolumeTime"));
    graphs[6].setVolumeCurve(squareStartVolume, squareEndVolume,
                             squareVolumeTime);
    graphs[7].setEnvelope(
        getParameter("attack"), getParameter("decay"), getParameter("sustain"),
        getParameter("sustainDecayTime"), getParameter("sustainDecayShape"));
    for (auto& graph : graphs)
        graph.repaint();
    keyboard.setActiveNotes(audioProcessor.getActiveMidiNotes());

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
    roosterImageComponent.setAlpha(0.5f + 0.5f * roosterFlashLevel);
}

void PluckyAudioProcessorEditor::showPresetChooser(bool save)
{
    const auto documentsDirectory =
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    const auto initialFile = save
        ? documentsDirectory.getChildFile("Plucky.pluckypreset")
        : documentsDirectory;
    presetFileChooser = std::make_unique<juce::FileChooser>(
        save ? "Save Plucky Preset" : "Load Plucky Preset",
        initialFile, "*.pluckypreset");

    const juce::Component::SafePointer<PluckyAudioProcessorEditor> safeThis(this);
    const auto chooserFlags = save
        ? juce::FileBrowserComponent::saveMode
            | juce::FileBrowserComponent::canSelectFiles
            | juce::FileBrowserComponent::warnAboutOverwriting
        : juce::FileBrowserComponent::openMode
            | juce::FileBrowserComponent::canSelectFiles;
    presetFileChooser->launchAsync(
        chooserFlags, [safeThis, save](const juce::FileChooser& chooser)
        {
            if (safeThis == nullptr)
                return;

            auto file = chooser.getResult();
            if (file == juce::File {})
                return;

            if (save && ! file.getFileExtension().equalsIgnoreCase(".pluckypreset"))
                file = file.withFileExtension(".pluckypreset");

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
