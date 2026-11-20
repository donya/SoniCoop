/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin editor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    constexpr float editorScale = 0.825f;
    constexpr int controlRowHeight = 140;
    constexpr int controlRowGap = 12;
    constexpr int mainControlRowTop = 430;
    constexpr int middleControlRowTop =
        mainControlRowTop + controlRowHeight + controlRowGap;
    constexpr int effectsControlRowTop =
        middleControlRowTop + controlRowHeight + controlRowGap;
    constexpr int controlModeToggleGap = 10;
    constexpr int keyboardToggleGap = 12;
    constexpr int toggleRowHeight = 28;
    constexpr int controlModeToggleRowTop =
        effectsControlRowTop + controlRowHeight + controlModeToggleGap;
    constexpr int keyboardRowTop =
        controlModeToggleRowTop + toggleRowHeight + keyboardToggleGap;
    constexpr int keyboardRowHeight = 60;
    constexpr int controlLabelOffset = 22;
    constexpr int controlLabelHeight = 22;
    constexpr int controlSliderOffset = controlLabelOffset + controlLabelHeight;
    constexpr int controlBottomMargin = 0;

    juce::Rectangle<int> scaledBounds(juce::Rectangle<int> bounds)
    {
        return bounds.toFloat()
            .transformedBy(juce::AffineTransform::scale(editorScale))
            .toNearestInt();
    }

    double shapeEdge(double position, double slant)
    {
        const double midpoint = 0.5 + 0.45 * slant;
        const double shapedPosition = position < midpoint
            ? 0.5 * position / midpoint
            : 0.5 + 0.5 * (position - midpoint) / (1.0 - midpoint);
        return shapedPosition * shapedPosition * (3.0 - 2.0 * shapedPosition);
    }
}

//==============================================================================
BroodyHenAudioProcessorEditor::BroodyHenAudioProcessorEditor(BroodyHenAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p),
      henImage(juce::ImageCache::getFromMemory(
          BinaryData::broody_hen_solid_glow_jpg,
          BinaryData::broody_hen_solid_glow_jpgSize))
{
    if (henImage.isNull())
        juce::Logger::writeToLog("BroodyHen: failed to load hen artwork.");

    titleTypeface = juce::Typeface::createSystemTypefaceFor(
        BinaryData::OrbitronBold_ttf, BinaryData::OrbitronBold_ttfSize);
    if (titleTypeface == nullptr)
        juce::Logger::writeToLog("BroodyHen: failed to load embedded Orbitron font.");

    if (audioProcessor.parameters.getRawParameterValue("monoMode")->load() > 0.5f
        && audioProcessor.parameters.getRawParameterValue("mpeMode")->load() > 0.5f)
        audioProcessor.parameters.getParameter("monoMode")->setValueNotifyingHost(0.0f);

    const auto knobSvg = juce::String::fromUTF8(
        reinterpret_cast<const char*>(BinaryData::knob_slider_fixed_narrow_svg),
        BinaryData::knob_slider_fixed_narrow_svgSize);
    const auto scaleSvg = juce::String::fromUTF8(
        reinterpret_cast<const char*>(BinaryData::knob_scale_fixed_svg),
        BinaryData::knob_scale_fixed_svgSize);
    const juce::Colour textColour(0xffe6e8ef);
    const juce::Colour adsrColour(0xff6bc5b4);
    const juce::Colour tuningColour(0xff9b8cff);
    const juce::Colour waveformColour(0xffffaa5c);
    const juce::Colour effectColour(0xffff718a);
    const juce::Colour masterColour(0xff55c8e8);
    const juce::Colour subHarmonicsColour(0xffcf8cff);
    const auto configureControl = [this, textColour, knobSvg, scaleSvg](
        juce::Label& label, SvgRotarySlider& slider, const juce::String& name,
        juce::Colour accentColour)
    {
        label.setText(name, juce::dontSendNotification);
        label.setFont(juce::Font(juce::FontOptions(12.375f)));
        label.setJustificationType(juce::Justification::centred);
        label.setColour(juce::Label::textColourId, textColour);
        addAndMakeVisible(label);

        slider.setTextBoxFontSize(12.375f);
        slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 15);
        slider.setColour(juce::Slider::textBoxTextColourId, textColour);
        slider.setColour(juce::Slider::textBoxBackgroundColourId, juce::Colour(0xff20232c));
        const auto svgLoaded = slider.setSvgAssets(
            knobSvg, scaleSvg, juce::Colours::black, accentColour,
            accentColour.withMultipliedBrightness(0.5f).withAlpha(0.75f),
            { 0.5f, 0.5f });
        if (! svgLoaded)
            juce::Logger::writeToLog("BroodyHen: failed to load SVG rotary slider artwork.");
        addAndMakeVisible(slider);
    };

    configureControl(attackLabel, attackSlider, "ATTACK", adsrColour);
    configureControl(decayLabel, decaySlider, "DECAY", adsrColour);
    configureControl(sustainLabel, sustainSlider, "SUSTAIN", adsrColour);
    configureControl(releaseLabel, releaseSlider, "RELEASE", adsrColour);
    configureControl(fineTuneLabel, fineTuneSlider, "FINE (CENTS)", tuningColour);
    fineTuneSlider.setColourZeroAtCentre(true);
    configureControl(pitchRandomizationLabel, pitchRandomizationSlider, "PITCH RANDOM", tuningColour);
    configureControl(pulseWidthLabel, pulseWidthSlider, "PULSE WIDTH", waveformColour);
    configureControl(edgeRoundingLabel, edgeRoundingSlider, "EDGE ROUNDING", waveformColour);
    configureControl(riseSlantLabel, riseSlantSlider, "RISE SLANT", waveformColour);
    configureControl(fallSlantLabel, fallSlantSlider, "FALL SLANT", waveformColour);
    configureControl(bendDepthLabel, bendDepthSlider, "BEND DEPTH", tuningColour);
    configureControl(modDepthLabel, modDepthSlider, "MOD DEPTH", tuningColour);
    configureControl(subOctaveLabel, subOctaveSlider, "SUB -1 OCT", subHarmonicsColour);
    configureControl(subTwoOctavesLabel, subTwoOctavesSlider, "SUB -2 OCT",
                     subHarmonicsColour);
    configureControl(subOctavePhaseLabel, subOctavePhaseSlider, "SUB -1 PHASE",
                     subHarmonicsColour);
    configureControl(subTwoOctavesPhaseLabel, subTwoOctavesPhaseSlider, "SUB -2 PHASE",
                     subHarmonicsColour);
    perfectSquareButton.setColour(juce::ToggleButton::textColourId, textColour);
    perfectSquareButton.setColour(juce::ToggleButton::tickColourId, subHarmonicsColour);
    perfectSquareButton.setColour(
        juce::ToggleButton::tickDisabledColourId, subHarmonicsColour);
    perfectSquareButton.setLookAndFeel(&tickBoxLookAndFeel);
    perfectSquareButton.setTooltip(
        "Use square waves for both subharmonics. When off, they follow the main oscillator's shape.");
    addAndMakeVisible(perfectSquareButton);
    perfectSquareAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
            audioProcessor.parameters, "perfectSquare", perfectSquareButton);
    configureControl(polyGlideLabel, polyGlideSlider, "POLYGLIDE", tuningColour);
    configureControl(masterVolumeLabel, masterVolumeSlider, "MASTER", masterColour);
    configureControl(bitcrushDepthLabel, bitcrushDepthSlider, "CRUSH BITS", effectColour);
    configureControl(bitcrushRateLabel, bitcrushRateSlider, "CRUSH RATE", effectColour);
    configureControl(bitcrushMixLabel, bitcrushMixSlider, "CRUSH MIX", effectColour);
    configureControl(fuzzDriveLabel, fuzzDriveSlider, "FUZZ DRIVE", effectColour);
    configureControl(fuzzBiasLabel, fuzzBiasSlider, "FUZZ BIAS", effectColour);
    configureControl(fuzzMixLabel, fuzzMixSlider, "FUZZ MIX", effectColour);
    configureControl(chorusRateLabel, chorusRateSlider, "CHORUS RATE", effectColour);
    configureControl(chorusDepthLabel, chorusDepthSlider, "CHORUS DEPTH", effectColour);
    configureControl(chorusDetuneLabel, chorusDetuneSlider, "CHORUS DETUNE", effectColour);
    configureControl(chorusMixLabel, chorusMixSlider, "CHORUS MIX", effectColour);
    polyGlideSlider.setTextValueSuffix(" ms");
    bendDepthSlider.setTextValueSuffix(" st");
    modDepthSlider.setTextValueSuffix(" st");
    bendDepthSlider.setNumDecimalPlacesToDisplay(1);
    modDepthSlider.setNumDecimalPlacesToDisplay(2);
    masterVolumeSlider.setTextValueSuffix(" %");
    bitcrushDepthSlider.setTextValueSuffix(" bits");
    bitcrushRateSlider.setTextValueSuffix(" x");
    bitcrushMixSlider.setTextValueSuffix(" %");
    fuzzDriveSlider.setTextValueSuffix(" dB");
    fuzzBiasSlider.setTextValueSuffix(" %");
    fuzzMixSlider.setTextValueSuffix(" %");
    chorusRateSlider.setTextValueSuffix(" Hz");
    chorusDepthSlider.setTextValueSuffix(" ms");
    chorusDetuneSlider.setTextValueSuffix(" cents");
    chorusMixSlider.setTextValueSuffix(" %");
    bitcrushRateSlider.setNumDecimalPlacesToDisplay(0);
    bitcrushDepthSlider.setNumDecimalPlacesToDisplay(0);
    pulseWidthSlider.setTextValueSuffix(" %");
    pitchRandomizationSlider.setTextValueSuffix(" cents");
    edgeRoundingSlider.setTextValueSuffix(" %");
    riseSlantSlider.setTextValueSuffix(" %");
    fallSlantSlider.setTextValueSuffix(" %");
    subOctaveSlider.setTextValueSuffix(" %");
    subTwoOctavesSlider.setTextValueSuffix(" %");
    subOctavePhaseSlider.setTextValueSuffix(" deg");
    subTwoOctavesPhaseSlider.setTextValueSuffix(" deg");

    attackAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "attack", attackSlider);
    decayAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "decay", decaySlider);
    sustainAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "sustain", sustainSlider);
    releaseAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "release", releaseSlider);
    fineTuneAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "fineTune", fineTuneSlider);
    pulseWidthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "pulseWidth", pulseWidthSlider);
    pitchRandomizationAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "pitchRandomization", pitchRandomizationSlider);
    edgeRoundingAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "edgeRounding", edgeRoundingSlider);
    riseSlantAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "riseSlant", riseSlantSlider);
    fallSlantAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "fallSlant", fallSlantSlider);
    subOctaveAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, "subOctaveLevel", subOctaveSlider);
    subTwoOctavesAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, "subTwoOctavesLevel", subTwoOctavesSlider);
    subOctavePhaseAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, "subOctavePhase", subOctavePhaseSlider);
    subTwoOctavesPhaseAttachment =
        std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            audioProcessor.parameters, "subTwoOctavesPhase", subTwoOctavesPhaseSlider);
    polyGlideAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "glideTime", polyGlideSlider);
    bendDepthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "bendDepth", bendDepthSlider);
    modDepthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "modDepth", modDepthSlider);
    masterVolumeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "masterVolume", masterVolumeSlider);
    bitcrushDepthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "bitcrushDepth", bitcrushDepthSlider);
    bitcrushRateAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "bitcrushRate", bitcrushRateSlider);
    bitcrushMixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "bitcrushMix", bitcrushMixSlider);
    fuzzDriveAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "fuzzDrive", fuzzDriveSlider);
    fuzzBiasAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "fuzzBias", fuzzBiasSlider);
    fuzzMixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "fuzzMix", fuzzMixSlider);
    chorusRateAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "chorusRate", chorusRateSlider);
    chorusDepthAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "chorusDepth", chorusDepthSlider);
    chorusDetuneAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "chorusDetune", chorusDetuneSlider);
    chorusMixAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
        audioProcessor.parameters, "chorusMix", chorusMixSlider);
    monoModeButton.setColour(juce::ToggleButton::textColourId, textColour);
    monoModeButton.setColour(juce::ToggleButton::tickColourId, tuningColour);
    monoModeButton.setColour(juce::ToggleButton::tickDisabledColourId, tuningColour);
    monoModeButton.setLookAndFeel(&tickBoxLookAndFeel);
    addAndMakeVisible(monoModeButton);
    monoModeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, "monoMode", monoModeButton);
    monoModeButton.onClick = [this] { updateModeButtonAvailability(); };
    chorusBeforeEffectsButton.setColour(juce::ToggleButton::textColourId, textColour);
    chorusBeforeEffectsButton.setColour(juce::ToggleButton::tickColourId, effectColour);
    chorusBeforeEffectsButton.setColour(juce::ToggleButton::tickDisabledColourId,
                                        effectColour);
    chorusBeforeEffectsButton.setLookAndFeel(&tickBoxLookAndFeel);
    addAndMakeVisible(chorusBeforeEffectsButton);
    chorusBeforeEffectsAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
        audioProcessor.parameters, "chorusBeforeEffects", chorusBeforeEffectsButton);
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
    mpeModeButton.onClick = [this] { updateModeButtonAvailability(); };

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
    updateModeButtonAvailability();

    loadPatchButton.onClick = [this]
    {
        patchFileChooser = std::make_unique<juce::FileChooser>(
            "Load BroodyHen Patch", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
            "*.bhpatch");
        const juce::Component::SafePointer<BroodyHenAudioProcessorEditor> safeThis(this);
        patchFileChooser->launchAsync(
            juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [safeThis](const juce::FileChooser& chooser)
            {
                if (safeThis == nullptr)
                    return;

                const auto file = chooser.getResult();
                if (file == juce::File{})
                    return;

                juce::String errorMessage;
                if (! safeThis->audioProcessor.loadPatch(file, errorMessage))
                    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                                           "Patch Load Failed", errorMessage);
            });
    };

    savePatchButton.onClick = [this]
    {
        patchFileChooser = std::make_unique<juce::FileChooser>(
            "Save BroodyHen Patch",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                .getChildFile("BroodyHen.bhpatch"),
            "*.bhpatch");
        const juce::Component::SafePointer<BroodyHenAudioProcessorEditor> safeThis(this);
        patchFileChooser->launchAsync(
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
                if (! file.getFileExtension().equalsIgnoreCase(".bhpatch"))
                    file = file.withFileExtension(".bhpatch");

                juce::String errorMessage;
                if (! safeThis->audioProcessor.savePatch(file, errorMessage))
                    juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                                           "Patch Save Failed", errorMessage);
            });
    };
    loadPatchButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff30343e));
    savePatchButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff30343e));
    randomizeAllButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff7a252c));
    randomizeOscButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff7a252c));
    randomizeEffectsButton.setColour(
        juce::TextButton::buttonColourId, juce::Colour(0xff7a252c));
    addAndMakeVisible(loadPatchButton);
    addAndMakeVisible(savePatchButton);
    addAndMakeVisible(randomizeAllButton);
    addAndMakeVisible(randomizeOscButton);
    addAndMakeVisible(randomizeEffectsButton);
    randomizeAllButton.onClick = [this]
    {
        audioProcessor.randomizeParameters(
            BroodyHenAudioProcessor::RandomizationScope::all);
    };
    randomizeOscButton.onClick = [this]
    {
        audioProcessor.randomizeParameters(
            BroodyHenAudioProcessor::RandomizationScope::oscillator);
    };
    randomizeEffectsButton.onClick = [this]
    {
        audioProcessor.randomizeParameters(
            BroodyHenAudioProcessor::RandomizationScope::effects);
    };
    allNotesOffButton.setColour(juce::TextButton::buttonColourId, juce::Colour(0xff7a252c));
    allNotesOffButton.setColour(juce::TextButton::textColourOffId, textColour);
    allNotesOffButton.onClick = [this] { audioProcessor.stopAllNotes(); };
    addAndMakeVisible(allNotesOffButton);

    loadPatchButton.setLookAndFeel(&tickBoxLookAndFeel);
    savePatchButton.setLookAndFeel(&tickBoxLookAndFeel);
    randomizeAllButton.setLookAndFeel(&tickBoxLookAndFeel);
    randomizeOscButton.setLookAndFeel(&tickBoxLookAndFeel);
    randomizeEffectsButton.setLookAndFeel(&tickBoxLookAndFeel);
    allNotesOffButton.setLookAndFeel(&tickBoxLookAndFeel);

    keyboard.setKeyColours(juce::Colour(0xff0d3545), juce::Colour(0xff102753),
                           juce::Colour(0xff00e5ff), juce::Colour(0xff007f99),
                           juce::Colour(0xff23468f));
    keyboard.setMidiMessageCallback([this](const juce::MidiMessage& message)
    {
        audioProcessor.enqueueKeyboardMidiMessage(message);
    });
    addAndMakeVisible(keyboard);

    setSize(990, 818);
    timerCallback();
    startTimerHz(20);
}

BroodyHenAudioProcessorEditor::~BroodyHenAudioProcessorEditor()
{
    stopTimer();
    perfectSquareButton.setLookAndFeel(nullptr);
    monoModeButton.setLookAndFeel(nullptr);
    chorusBeforeEffectsButton.setLookAndFeel(nullptr);
    mpeModeButton.setLookAndFeel(nullptr);
    aftertouchToModWheelButton.setLookAndFeel(nullptr);
    loadPatchButton.setLookAndFeel(nullptr);
    savePatchButton.setLookAndFeel(nullptr);
    randomizeAllButton.setLookAndFeel(nullptr);
    randomizeOscButton.setLookAndFeel(nullptr);
    randomizeEffectsButton.setLookAndFeel(nullptr);
    allNotesOffButton.setLookAndFeel(nullptr);
}

//==============================================================================
void BroodyHenAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(juce::Colour(0xff000000));
    g.addTransform(juce::AffineTransform::scale(editorScale));
    const auto logicalWidth = static_cast<float>(getWidth()) / editorScale;
    g.setColour(juce::Colour(0xffe6e8ef));
    g.setFont(titleTypeface != nullptr
        ? juce::FontOptions(32.0f).withTypeface(titleTypeface)
        : juce::FontOptions(32.0f, juce::Font::bold));
    g.drawText("BROODY HEN", 24, 8, 360, 40,
               juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xff55c8e8));
    g.setFont(juce::FontOptions(17.0f));
    g.drawText("SINGLE OSCILLATOR SYNTH THAT SCREAMS AND GROWLS",
               28, 54, juce::roundToInt(logicalWidth - 56.0f), 24,
               juce::Justification::centredLeft);
    g.setColour(juce::Colour(0xff30343e));
    g.drawHorizontalLine(86, 24.0f, logicalWidth - 24.0f);

    const auto parameter = [this](const char* id)
    {
        return static_cast<double>(audioProcessor.parameters.getRawParameterValue(id)->load());
    };

    constexpr float imageColumnWidth = 280.0f;
    constexpr float graphImageGap = 18.0f;
    const auto graphWidth = logicalWidth - 48.0f - graphImageGap - imageColumnWidth;
    const auto wavePanel = juce::Rectangle<float>(24.0f, 96.0f,
                                                   graphWidth, 190.0f);
    const auto envelopePanel = juce::Rectangle<float>(24.0f, 302.0f,
                                                       graphWidth, 110.0f);
    const auto henImageBounds = juce::Rectangle<float>(
        wavePanel.getRight() + graphImageGap, 96.0f, imageColumnWidth, 316.0f);
    const juce::Colour panelColour(0xff20232c);
    const juce::Colour gridColour(0xff383d49);
    const juce::Colour accentColour(0xff6bc5b4);
    const juce::Colour waveformColour(0xffffaa5c);
    const juce::Colour tuningColour(0xff9b8cff);
    const juce::Colour effectColour(0xffff718a);
    const juce::Colour masterColour(0xff55c8e8);
    const juce::Colour subHarmonicsColour(0xffcf8cff);

    const auto drawControlGroup = [&g, logicalWidth](
        int firstColumn, int columnCount, int totalColumns,
        float top, float height, juce::Colour colour, const juce::String& title)
    {
        const float columnWidth = (logicalWidth - 48.0f) / totalColumns;
        const juce::Rectangle<float> groupBounds(
            24.0f + firstColumn * columnWidth + 2.0f, top + 2.0f,
            columnCount * columnWidth - 4.0f, height - 4.0f);
        const juce::Font titleFont(juce::FontOptions(12.0f, juce::Font::bold));
        juce::GlyphArrangement titleGlyphs;
        titleGlyphs.addLineOfText(titleFont, title, 0.0f, 0.0f);
        const auto titleWidth = titleGlyphs
            .getBoundingBox(0, titleGlyphs.getNumGlyphs(), true).getWidth();

        g.setColour(colour.withAlpha(0.045f));
        g.fillRoundedRectangle(groupBounds, 10.0f);
        g.setColour(colour.withAlpha(0.75f));
        g.drawRoundedRectangle(groupBounds, 10.0f, 1.5f);
        g.setColour(juce::Colour(0xff000000));
        g.fillRect(juce::Rectangle<float>(
            groupBounds.getX() + 10.0f, groupBounds.getY() - 7.0f,
            titleWidth + 12.0f, 14.0f));
        g.setColour(colour);
        g.setFont(titleFont);
        g.drawText(title, juce::Rectangle<float>(
            groupBounds.getX() + 16.0f, groupBounds.getY() - 8.0f,
            titleWidth, 16.0f), juce::Justification::centredLeft);
    };

    drawControlGroup(0, 4, 9, mainControlRowTop, controlRowHeight, accentColour, "ADSR");
    drawControlGroup(4, 4, 9, mainControlRowTop, controlRowHeight, waveformColour, "WAVEFORM");
    drawControlGroup(8, 1, 9, mainControlRowTop, controlRowHeight, masterColour, "MASTER");
    drawControlGroup(0, 3, 9, middleControlRowTop, controlRowHeight, tuningColour, "TUNING");
    drawControlGroup(3, 4, 9, middleControlRowTop, controlRowHeight,
                     subHarmonicsColour, "SUB HARMONICS");
    drawControlGroup(7, 2, 9, middleControlRowTop, controlRowHeight,
                     tuningColour, "BEND & MOD");
    drawControlGroup(0, 3, 10, effectsControlRowTop, controlRowHeight,
                     effectColour, "BITCRUSH");
    drawControlGroup(3, 3, 10, effectsControlRowTop, controlRowHeight,
                     effectColour, "FUZZ");
    drawControlGroup(6, 4, 10, effectsControlRowTop, controlRowHeight,
                     effectColour, "CHORUS");

    g.setColour(panelColour);
    g.fillRoundedRectangle(wavePanel, 8.0f);
    g.fillRoundedRectangle(envelopePanel, 8.0f);
    g.setColour(juce::Colour(0xffaeb5c2));
    g.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    g.drawText("OSCILLATOR", wavePanel.toNearestInt().reduced(12, 6).removeFromTop(18),
               juce::Justification::centredLeft);
    g.drawText("ADSR ENVELOPE PREVIEW", envelopePanel.toNearestInt().reduced(12, 6).removeFromTop(18),
               juce::Justification::centredLeft);

    auto waveBounds = wavePanel.reduced(16.0f, 30.0f);
    waveBounds.removeFromTop(2.0f);
    for (int line = 0; line <= 4; ++line)
    {
        const float y = waveBounds.getY() + waveBounds.getHeight() * line / 4.0f;
        const bool zeroLine = line == 2;
        g.setColour(zeroLine ? juce::Colour(0xff777f90) : gridColour);
        g.drawLine(waveBounds.getX(), y, waveBounds.getRight(), y, zeroLine ? 2.0f : 1.0f);
    }

    const double pulseWidth = parameter("pulseWidth") / 100.0;
    const double riseSlant = parameter("riseSlant") / 100.0;
    const double fallSlant = parameter("fallSlant") / 100.0;
    const double maxEdgeWidth = std::min(pulseWidth, 1.0 - pulseWidth);
    const double requestedEdgeWidth = parameter("edgeRounding") / 100.0;
    const double riseEdgeWidth = std::max(
        std::min(requestedEdgeWidth, maxEdgeWidth), std::abs(riseSlant) * maxEdgeWidth);
    const double fallEdgeWidth = std::max(
        std::min(requestedEdgeWidth, maxEdgeWidth), std::abs(fallSlant) * maxEdgeWidth);
    const auto waveformValue = [=](double cyclePhase)
    {
        double wave = cyclePhase < pulseWidth ? 1.0 : -1.0;
        if (riseEdgeWidth > 0.0)
        {
            const double halfRiseEdgeWidth = riseEdgeWidth * 0.5;
            if (cyclePhase < halfRiseEdgeWidth || cyclePhase > 1.0 - halfRiseEdgeWidth)
            {
                const double distanceFromRise = cyclePhase < 0.5
                    ? cyclePhase : cyclePhase - 1.0;
                const double proportion = juce::jlimit(
                    0.0, 1.0, (distanceFromRise + halfRiseEdgeWidth) / riseEdgeWidth);
                wave = -1.0 + 2.0 * shapeEdge(proportion, riseSlant);
            }
        }

        if (fallEdgeWidth > 0.0)
        {
            const double halfFallEdgeWidth = fallEdgeWidth * 0.5;
            if (cyclePhase >= pulseWidth - halfFallEdgeWidth
                && cyclePhase <= pulseWidth + halfFallEdgeWidth)
            {
                const double proportion = juce::jlimit(
                    0.0, 1.0, (cyclePhase - pulseWidth + halfFallEdgeWidth) / fallEdgeWidth);
                wave = 1.0 - 2.0 * shapeEdge(proportion, fallSlant);
            }
        }
        return wave;
    };

    juce::Path waveform;
    constexpr int waveformPoints = 1000;
    for (int i = 0; i <= waveformPoints; ++i)
    {
        const double xProportion = static_cast<double>(i) / waveformPoints;
        const double cyclePhase = std::fmod(xProportion * 3.0, 1.0);
        const float x = waveBounds.getX() + waveBounds.getWidth() * static_cast<float>(xProportion);
        const float y = waveBounds.getCentreY()
            - static_cast<float>(waveformValue(cyclePhase)) * waveBounds.getHeight() * 0.42f;
        if (i == 0)
            waveform.startNewSubPath(x, y);
        else
            waveform.lineTo(x, y);
    }
    g.setColour(waveformColour);
    g.strokePath(waveform, juce::PathStrokeType(2.0f));

    auto envelopeBounds = envelopePanel.reduced(16.0f, 30.0f);
    g.setColour(gridColour);
    g.drawHorizontalLine(static_cast<int>(envelopeBounds.getBottom()),
                         envelopeBounds.getX(), envelopeBounds.getRight());
    g.drawHorizontalLine(static_cast<int>(envelopeBounds.getY()),
                         envelopeBounds.getX(), envelopeBounds.getRight());

    const double attack = parameter("attack");
    const double decay = parameter("decay");
    const double sustain = parameter("sustain");
    const double release = parameter("release");
    constexpr double sustainPreviewSeconds = 0.25;
    const double totalTime = attack + decay + sustainPreviewSeconds + release;
    const auto envelopeX = [&](double time)
    {
        return envelopeBounds.getX() + envelopeBounds.getWidth()
            * static_cast<float>(time / totalTime);
    };
    const auto envelopeY = [&](double level)
    {
        return envelopeBounds.getBottom()
            - envelopeBounds.getHeight() * static_cast<float>(level);
    };

    juce::Path envelope;
    envelope.startNewSubPath(envelopeX(0.0), envelopeY(0.0));
    envelope.lineTo(envelopeX(attack), envelopeY(1.0));
    envelope.lineTo(envelopeX(attack + decay), envelopeY(sustain));
    envelope.lineTo(envelopeX(attack + decay + sustainPreviewSeconds), envelopeY(sustain));
    envelope.lineTo(envelopeX(totalTime), envelopeY(0.0));
    g.setColour(accentColour);
    g.strokePath(envelope, juce::PathStrokeType(2.0f));

    const auto imageBounds = henImageBounds.toNearestInt();
    g.setOpacity(0.50f + 0.50f * henFlashLevel);
    g.drawImageWithin(henImage, imageBounds.getX(), imageBounds.getY(),
                      imageBounds.getWidth(), imageBounds.getHeight(),
                      juce::RectanglePlacement::centred);
    g.setOpacity(1.0f);
}

void BroodyHenAudioProcessorEditor::resized()
{
    const auto logicalWidth = juce::roundToInt(
        static_cast<float>(getWidth()) / editorScale);
    auto bounds = getLocalBounds().toFloat()
        .transformedBy(juce::AffineTransform::scale(1.0f / editorScale))
        .toNearestInt()
        .reduced(24);
    bounds.setBottom(juce::roundToInt(static_cast<float>(getHeight()) / editorScale) - 16);
    bounds.removeFromTop(406);
    constexpr int buttonGap = 7;
    constexpr int loadButtonWidth = 105;
    constexpr int saveButtonWidth = 105;
    constexpr int randomizeAllButtonWidth = 120;
    constexpr int randomizeOscButtonWidth = 125;
    constexpr int randomizeEffectsButtonWidth = 145;
    constexpr int allNotesOffButtonWidth = 120;
    constexpr int buttonRightMargin = 24;
    const auto buttonStartX = logicalWidth - buttonRightMargin
        - loadButtonWidth - saveButtonWidth - randomizeAllButtonWidth
        - randomizeOscButtonWidth - randomizeEffectsButtonWidth
        - allNotesOffButtonWidth - 5 * buttonGap;
    auto buttonX = buttonStartX;
    loadPatchButton.setBounds(scaledBounds({ buttonX, 16, loadButtonWidth, 28 }));
    buttonX += loadButtonWidth + buttonGap;
    savePatchButton.setBounds(scaledBounds({ buttonX, 16, saveButtonWidth, 28 }));
    buttonX += saveButtonWidth + buttonGap;
    randomizeAllButton.setBounds(
        scaledBounds({ buttonX, 16, randomizeAllButtonWidth, 28 }));
    buttonX += randomizeAllButtonWidth + buttonGap;
    randomizeOscButton.setBounds(
        scaledBounds({ buttonX, 16, randomizeOscButtonWidth, 28 }));
    buttonX += randomizeOscButtonWidth + buttonGap;
    randomizeEffectsButton.setBounds(
        scaledBounds({ buttonX, 16, randomizeEffectsButtonWidth, 28 }));
    buttonX += randomizeEffectsButtonWidth + buttonGap;
    allNotesOffButton.setBounds(
        scaledBounds({ buttonX, 16, allNotesOffButtonWidth, 28 }));
    const auto placeControl = [](juce::Rectangle<int> row, int column, int totalColumns,
                                 juce::Label& label, juce::Slider& slider)
    {
        const int left = row.getX() + row.getWidth() * column / totalColumns;
        const int right = row.getX() + row.getWidth() * (column + 1) / totalColumns;
        auto cell = row.withX(left).withWidth(right - left);
        label.setBounds(scaledBounds(
            cell.withY(cell.getY() + controlLabelOffset).withHeight(controlLabelHeight)));
        slider.setBounds(scaledBounds(
            cell.withY(cell.getY() + controlSliderOffset)
                .withHeight(cell.getHeight() - controlSliderOffset - controlBottomMargin)
                .reduced(4, 0)));
    };

    juce::Label* mainLabels[] = {
        &attackLabel, &decayLabel, &sustainLabel, &releaseLabel,
        &pulseWidthLabel, &edgeRoundingLabel, &riseSlantLabel, &fallSlantLabel
    };
    juce::Slider* mainSliders[] = {
        &attackSlider, &decaySlider, &sustainSlider, &releaseSlider,
        &pulseWidthSlider, &edgeRoundingSlider, &riseSlantSlider, &fallSlantSlider
    };

    auto mainRow = bounds.removeFromTop(controlRowHeight);
    for (int i = 0; i < 8; ++i)
        placeControl(mainRow, i, 9, *mainLabels[i], *mainSliders[i]);
    placeControl(mainRow, 8, 9, masterVolumeLabel, masterVolumeSlider);

    bounds.removeFromTop(controlRowGap);
    auto middleRow = bounds.removeFromTop(controlRowHeight);
    placeControl(middleRow, 0, 9, fineTuneLabel, fineTuneSlider);
    placeControl(middleRow, 1, 9, pitchRandomizationLabel, pitchRandomizationSlider);
    placeControl(middleRow, 2, 9, polyGlideLabel, polyGlideSlider);
    placeControl(middleRow, 3, 9, subOctaveLabel, subOctaveSlider);
    placeControl(middleRow, 4, 9, subTwoOctavesLabel, subTwoOctavesSlider);
    placeControl(middleRow, 5, 9, subOctavePhaseLabel, subOctavePhaseSlider);
    placeControl(middleRow, 6, 9, subTwoOctavesPhaseLabel, subTwoOctavesPhaseSlider);
    placeControl(middleRow, 7, 9, bendDepthLabel, bendDepthSlider);
    placeControl(middleRow, 8, 9, modDepthLabel, modDepthSlider);

    bounds.removeFromTop(controlRowGap);
    auto effectsRow = bounds.removeFromTop(controlRowHeight);
    placeControl(effectsRow, 0, 10, bitcrushDepthLabel, bitcrushDepthSlider);
    placeControl(effectsRow, 1, 10, bitcrushRateLabel, bitcrushRateSlider);
    placeControl(effectsRow, 2, 10, bitcrushMixLabel, bitcrushMixSlider);
    placeControl(effectsRow, 3, 10, fuzzDriveLabel, fuzzDriveSlider);
    placeControl(effectsRow, 4, 10, fuzzBiasLabel, fuzzBiasSlider);
    placeControl(effectsRow, 5, 10, fuzzMixLabel, fuzzMixSlider);
    placeControl(effectsRow, 6, 10, chorusRateLabel, chorusRateSlider);
    placeControl(effectsRow, 7, 10, chorusDepthLabel, chorusDepthSlider);
    placeControl(effectsRow, 8, 10, chorusDetuneLabel, chorusDetuneSlider);
    placeControl(effectsRow, 9, 10, chorusMixLabel, chorusMixSlider);
    constexpr int perfectSquareToggleWidth = 190;
    constexpr int chorusToggleWidth = 190;
    constexpr int monoToggleWidth = 125;
    constexpr int mpeToggleWidth = 125;
    constexpr int aftertouchToggleWidth = 200;
    constexpr int toggleGap = 24;
    constexpr int toggleRowWidth = perfectSquareToggleWidth + chorusToggleWidth
        + monoToggleWidth + mpeToggleWidth + aftertouchToggleWidth + 4 * toggleGap;
    auto toggleX = (logicalWidth - toggleRowWidth) / 2;
    perfectSquareButton.setBounds(
        scaledBounds({ toggleX, controlModeToggleRowTop,
                       perfectSquareToggleWidth, toggleRowHeight }));
    toggleX += perfectSquareToggleWidth + toggleGap;
    chorusBeforeEffectsButton.setBounds(
        scaledBounds({ toggleX, controlModeToggleRowTop,
                       chorusToggleWidth, toggleRowHeight }));
    toggleX += chorusToggleWidth + toggleGap;
    monoModeButton.setBounds(
        scaledBounds({ toggleX, controlModeToggleRowTop,
                       monoToggleWidth, toggleRowHeight }));
    toggleX += monoToggleWidth + toggleGap;
    mpeModeButton.setBounds(
        scaledBounds({ toggleX, controlModeToggleRowTop,
                       mpeToggleWidth, toggleRowHeight }));
    toggleX += mpeToggleWidth + toggleGap;
    aftertouchToModWheelButton.setBounds(
        scaledBounds({ toggleX, controlModeToggleRowTop,
                       aftertouchToggleWidth, toggleRowHeight }));
    const auto keyboardBounds = scaledBounds(
        { 0, keyboardRowTop, logicalWidth, keyboardRowHeight });
    keyboard.setBounds(0, keyboardBounds.getY(), getWidth(),
                       getHeight() - keyboardBounds.getY());
}

void BroodyHenAudioProcessorEditor::timerCallback()
{
    keyboard.setActiveNotes(audioProcessor.getActiveMidiNotes());
    updateModeButtonAvailability();
    if (audioProcessor.consumeMidiActivity())
    {
        henFlashLevel = 1.0f;
        henFlashHoldTicks = 6;
    }
    else if (henFlashHoldTicks > 0)
    {
        --henFlashHoldTicks;
    }
    else
    {
        henFlashLevel = juce::jmax(0.0f, henFlashLevel - 0.05f);
    }
    repaint();
}

void BroodyHenAudioProcessorEditor::updateModeButtonAvailability()
{
    monoModeButton.setEnabled(! mpeModeButton.getToggleState());
    mpeModeButton.setEnabled(! monoModeButton.getToggleState());
}
