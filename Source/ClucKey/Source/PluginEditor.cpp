#include "PluginEditor.h"
#include "BinaryData.h"

#include <cmath>
#include <numeric>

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

    class ClucKeyLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        void setTextButtonFontHeight(float height) noexcept
        {
            textButtonFontHeight = height;
        }

        juce::Font getTextButtonFont(juce::TextButton&, int) override
        {
            return juce::FontOptions(textButtonFontHeight, juce::Font::bold);
        }

        int getTextButtonWidthToFitText(juce::TextButton& button,
                                        int buttonHeight) override
        {
            return juce::GlyphArrangement::getStringWidthInt(
                       getTextButtonFont(button, buttonHeight),
                       button.getButtonText()) + 8;
        }

        void drawToggleButton(juce::Graphics& graphics,
                              juce::ToggleButton& button,
                              bool highlighted, bool down) override
        {
            juce::ignoreUnused(highlighted, down);
            const auto bounds = button.getLocalBounds().toFloat();
            const auto boxSize = 17.0f;
            const auto box = juce::Rectangle<float>(
                1.0f, (bounds.getHeight() - boxSize) * 0.5f,
                boxSize, boxSize);
            const auto tickColour = button.findColour(
                button.getToggleState()
                    ? juce::ToggleButton::tickColourId
                    : juce::ToggleButton::tickDisabledColourId);

            graphics.setColour(tickColour);
            graphics.drawRoundedRectangle(box, 2.5f, 2.5f);
            if (button.getToggleState())
            {
                graphics.fillRoundedRectangle(box.reduced(3.0f), 1.5f);
                juce::Path tick;
                tick.startNewSubPath(box.getX() + 4.0f, box.getCentreY());
                tick.lineTo(box.getX() + 7.0f, box.getY() + 12.0f);
                tick.lineTo(box.getX() + 13.0f, box.getY() + 5.0f);
                graphics.setColour(button.findColour(
                    juce::ToggleButton::textColourId));
                graphics.strokePath(tick, juce::PathStrokeType(2.0f));
            }

            graphics.setColour(button.findColour(
                juce::ToggleButton::textColourId));
            graphics.setFont(juce::FontOptions(12.0f, juce::Font::bold));
            graphics.drawFittedText(
                button.getButtonText(),
                juce::Rectangle<int>(24, 0, button.getWidth() - 24,
                                     button.getHeight()),
                juce::Justification::centredLeft, 1);
        }

    private:
        float textButtonFontHeight = 10.8f;
    };

    struct ControlSpec
    {
        const char* id;
        const char* label;
        const char* suffix;
        juce::Colour colour;
    };

    const std::array<ControlSpec, 44> controls {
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
        ControlSpec { "tineRatio", "RATIO", "", tineYellow },
        ControlSpec { "tineIndexStart", "START", "", tineYellow },
        ControlSpec { "tineIndexEnd", "END", "", tineYellow },
        ControlSpec { "tineIndexTime", "TIME", " s", tineYellow },
        ControlSpec { "fineTune", "FINE C", " ct", neonPurple },
        ControlSpec { "pitchRandomization", "PITCH RAND", " ct", neonPurple },
        ControlSpec { "glideTime", "GLIDE", " ms", neonPurple },
        ControlSpec { "bendDepth", "BEND DEPTH", " st", neonPurple },
        ControlSpec { "modDepth", "MOD DEPTH", " st", neonPurple },
        ControlSpec { "bitcrushDepth", "BITS", "", neonPink },
        ControlSpec { "bitcrushRate", "RATE", " x", neonPink },
        ControlSpec { "bitcrushMix", "MIX", " %", neonPink },
        ControlSpec { "fuzzDrive", "DRIVE", " dB", neonPink },
        ControlSpec { "fuzzBias", "BIAS", " %", neonPink },
        ControlSpec { "fuzzMix", "MIX", " %", neonPink },
        ControlSpec { "chorusRate", "RATE", " Hz", neonPink },
        ControlSpec { "chorusDepth", "DEPTH", " ms", neonPink },
        ControlSpec { "chorusDetune", "DETUNE", " ct", neonPink },
        ControlSpec { "chorusMix", "MIX", " %", neonPink },
        ControlSpec { "bodyCarrierDistortion", "CARRIER DIST.", " %", bodyOrange },
        ControlSpec { "bodyModulatorDistortion", "MODULATOR DIST.", " %", bodyOrange },
        ControlSpec { "tineCarrierDistortion", "CARRIER DIST.", " %", tineYellow },
        ControlSpec { "tineModulatorDistortion", "MODULATOR DIST.", " %", tineYellow },
        ControlSpec { "tineFeedbackAmount", "FEEDBACK", "", tineYellow },
        ControlSpec { "tineFeedbackLowpass", "LOOP LPF", " Hz", tineYellow },
        ControlSpec { "bodyFeedbackAmount", "FEEDBACK", "", bodyOrange },
        ControlSpec { "bodyFeedbackLowpass", "LOOP LPF", " Hz", bodyOrange },
        ControlSpec { "outputLowpass", "LP OFFSET", " st", neonPink },
        ControlSpec { "outputHighpass", "HP OFFSET", " st", neonPink }
    };
}

void SineDistortionGraph::setWaveColour(juce::Colour colour)
{
    waveColour = colour;
    repaint();
}

void SineDistortionGraph::setDistortion(float percent)
{
    const auto newDistortion = juce::jlimit(0.0f, 100.0f, percent);
    if (newDistortion != distortion)
    {
        distortion = newDistortion;
        repaint();
    }
}

void SineDistortionGraph::paint(juce::Graphics& graphics)
{
    const auto area = getLocalBounds().toFloat().reduced(2.0f);
    if (area.isEmpty())
        return;

    const auto plot = area.reduced(1.0f);
    const auto gridColour = juce::Colour(0xff24303c);
    graphics.setColour(gridColour);
    graphics.drawHorizontalLine(juce::roundToInt(plot.getCentreY()),
                                plot.getX(), plot.getRight());
    graphics.drawVerticalLine(juce::roundToInt(plot.getCentreX()),
                              plot.getY(), plot.getBottom());

    juce::Path waveform;
    constexpr int pointCount = 128;
    constexpr double cycles = 2.0;
    const auto distortionAmount = static_cast<double>(distortion) * 0.01;
    for (int i = 0; i <= pointCount; ++i)
    {
        const auto cyclePosition = cycles * static_cast<double>(i)
            / static_cast<double>(pointCount);
        const auto phaseCycle = cyclePosition - std::floor(cyclePosition);
        const auto distortedPhase = phaseCycle
            + distortionAmount
                * std::sin(juce::MathConstants<double>::twoPi * phaseCycle)
                / juce::MathConstants<double>::twoPi;
        const auto value = std::sin(
            juce::MathConstants<double>::twoPi * distortedPhase);
        const auto x = plot.getX()
            + static_cast<float>(i) / static_cast<float>(pointCount) * plot.getWidth();
        const auto y = plot.getCentreY()
            - static_cast<float>(value) * plot.getHeight() * 0.44f;
        if (i == 0)
            waveform.startNewSubPath(x, y);
        else
            waveform.lineTo(x, y);
    }

    graphics.setColour(waveColour);
    graphics.strokePath(waveform, juce::PathStrokeType(1.5f));
}

ClucKeyAudioProcessorEditor::ClucKeyAudioProcessorEditor(
    ClucKeyAudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor)
{
    cluckeyArtwork = juce::ImageCache::getFromMemory(
        BinaryData::cluckey_jpg, BinaryData::cluckey_jpgSize);
    buttonLookAndFeel = std::make_unique<ClucKeyLookAndFeel>();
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
    distortionGraphs[0].setWaveColour(bodyOrange);
    distortionGraphs[1].setWaveColour(bodyOrange);
    distortionGraphs[2].setWaveColour(tineYellow);
    distortionGraphs[3].setWaveColour(tineYellow);
    for (auto& graph : distortionGraphs)
        addAndMakeVisible(graph);

    for (auto* button : { &randomizeAllButton, &randomizeOscFmButton,
                          &randomizeAdsrButton, &randomizeEffectsButton,
                          &resetButton, &allNotesOffButton })
    {
        button->setLookAndFeel(buttonLookAndFeel.get());
        button->setColour(juce::TextButton::buttonColourId,
                          juce::Colour(0xff7a252c));
        button->setColour(juce::TextButton::textColourOffId, textColour);
        addAndMakeVisible(*button);
    }
    for (auto* button : { &loadPresetButton, &savePresetButton })
    {
        button->setLookAndFeel(buttonLookAndFeel.get());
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
    chorusBeforeEffectsButton.setLookAndFeel(buttonLookAndFeel.get());
    chorusBeforeEffectsButton.setColour(
        juce::ToggleButton::textColourId, juce::Colour(0xfff5f6ff));
    const auto brightChorusColour = neonPink.brighter(0.25f);
    chorusBeforeEffectsButton.setColour(
        juce::ToggleButton::tickColourId, brightChorusColour);
    chorusBeforeEffectsButton.setColour(
        juce::ToggleButton::tickDisabledColourId,
        brightChorusColour.withAlpha(0.9f));
    addAndMakeVisible(chorusBeforeEffectsButton);
    chorusOrderAttachment = std::make_unique<
        juce::AudioProcessorValueTreeState::ButtonAttachment>(
            audioProcessor.parameters, "chorusBeforeEffects",
            chorusBeforeEffectsButton);
    processSustainButton.setLookAndFeel(buttonLookAndFeel.get());
    processSustainButton.setColour(juce::ToggleButton::textColourId, textColour);
    processSustainButton.setColour(
        juce::ToggleButton::tickColourId, neonBlue.brighter(0.25f));
    processSustainButton.setColour(
        juce::ToggleButton::tickDisabledColourId,
        neonBlue.brighter(0.25f).withAlpha(0.9f));
    addAndMakeVisible(processSustainButton);
    processSustainAttachment = std::make_unique<
        juce::AudioProcessorValueTreeState::ButtonAttachment>(
            audioProcessor.parameters, "processSustain", processSustainButton);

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
    graphics.setFont(juce::FontOptions(titleTypeface).withHeight(30.0f));
    graphics.drawText("CLUCKEY", 20, 4, 165, 50,
                      juce::Justification::centredLeft);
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
    drawGroup({ 20.0f, 62.0f, 380.0f, 250.0f }, "ADSR+", neonBlue);
    drawGroup({ 412.0f, 62.0f, 688.0f, 250.0f }, "BODY / BARK FM", bodyOrange);
    drawGroup({ 20.0f, 324.0f, 480.0f, 296.0f }, "TINE / BELL FM", tineYellow);
    drawGroup({ 512.0f, 324.0f, 336.0f, 136.0f }, "TUNING", neonPurple);
    drawGroup({ 860.0f, 324.0f, 240.0f, 136.0f }, "BEND + MOD", neonPurple);
    drawGroup({ 512.0f, 472.0f, 336.0f, 148.0f }, "OUTPUT", neonBlue);
    drawGroup({ 20.0f, 632.0f, 250.0f, 144.0f }, "BITCRUSH", neonPink);
    drawGroup({ 282.0f, 632.0f, 250.0f, 144.0f }, "FUZZ", neonPink);
    drawGroup({ 544.0f, 632.0f, 340.0f, 144.0f }, "CHORUS", neonPink);
    drawGroup({ 896.0f, 632.0f, 204.0f, 144.0f }, "FILTERS", neonPink);
    drawTripleRow({ 422.0f, 90.0f, 668.0f, 96.0f },
                  "MOD RATIO", bodyOrange, 92.0f);
    drawTripleRow({ 422.0f, 198.0f, 668.0f, 96.0f },
                  "MOD INDEX", bodyOrange, 92.0f);
    drawTripleRow({ 30.0f, 360.0f, 460.0f, 90.0f },
                  "MOD RATIO", tineYellow, 68.0f);
    drawTripleRow({ 30.0f, 490.0f, 460.0f, 90.0f },
                  "MOD INDEX", tineYellow, 68.0f);
    graphics.setColour(bodyOrange.withAlpha(0.75f));
    graphics.drawLine(422.0f, 192.0f, 925.0f, 192.0f, 1.0f);
    graphics.drawLine(933.0f, 94.0f, 933.0f, 290.0f, 1.0f);
    graphics.setColour(tineYellow.withAlpha(0.75f));
    graphics.drawLine(30.0f, 470.0f, 490.0f, 470.0f, 1.0f);
    graphics.drawLine(326.0f, 364.0f, 326.0f, 446.0f, 1.0f);

    graphics.setOpacity(0.50f + 0.50f * cluckeyFlashLevel);
    graphics.drawImageWithin(cluckeyArtwork, 860, 472, 240, 148,
                             juce::RectanglePlacement::centred);
    graphics.setOpacity(1.0f);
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
        const auto sliderWidth = juce::jmin(75, width - 4);
        sliders[index].setTextBoxStyle(
            juce::Slider::TextBoxBelow, false, sliderWidth - 4, 16);
        sliders[index].setBounds(
            x + (width - sliderWidth) / 2, y + 15, sliderWidth, 75);
    };
    const auto layoutFmRow = [this](
        std::initializer_list<size_t> controlIndices,
        SineDistortionGraph* graph,
        int x, int y, int width, int height, int labelWidth)
    {
        constexpr int sliderSize = 75;
        const auto controlHeight = sliderSize + 15;
        const auto controlY = y + (height - controlHeight) / 2;
        constexpr int graphWidth = 56;
        constexpr int graphHeight = 42;
        constexpr int graphGap = 8;
        constexpr int rightPadding = 8;
        const auto controlsX = x + labelWidth;
        const auto graphX = x + width - rightPadding - graphWidth;
        const auto controlsWidth = graphX - graphGap - controlsX;
        const auto sliderStep =
            static_cast<float>(controlsWidth - sliderSize)
                / static_cast<float>(controlIndices.size() - 1);
        size_t offset = 0;
        for (const auto sliderIndex : controlIndices)
        {
            const auto sliderX = controlsX
                + juce::roundToInt(static_cast<float>(offset) * sliderStep);
            labels[sliderIndex].setBounds(sliderX, controlY, sliderSize, 15);
            sliders[sliderIndex].setBounds(
                sliderX, controlY + 15, sliderSize, sliderSize);
            if (sliderIndex >= 34 && sliderIndex <= 37)
                sliders[sliderIndex].setTextBoxStyle(
                    juce::Slider::TextBoxBelow, false, 48, 16);
            ++offset;
        }

        if (graph != nullptr)
            graph->setBounds(
                graphX, y + (height - graphHeight) / 2, graphWidth, graphHeight);
    };

    layoutGrid(1, 6, 34, 88, 352, 3);
    labels[11].setBounds(514, 201, 75, 15);
    sliders[11].setBounds(514, 216, 75, 75);
    labels[12].setBounds(596, 201, 75, 15);
    sliders[12].setBounds(596, 216, 75, 75);
    labels[13].setBounds(678, 201, 75, 15);
    sliders[13].setBounds(678, 216, 75, 75);
    labels[35].setBounds(760, 201, 75, 15);
    sliders[35].setTextBoxStyle(juce::Slider::TextBoxBelow, false, 48, 16);
    sliders[35].setBounds(760, 216, 75, 75);
    distortionGraphs[1].setBounds(843, 225, 56, 42);
    labels[8].setBounds(514, 93, 75, 15);
    sliders[8].setBounds(514, 108, 75, 75);
    labels[9].setBounds(596, 93, 75, 15);
    sliders[9].setBounds(596, 108, 75, 75);
    labels[10].setBounds(678, 93, 75, 15);
    sliders[10].setBounds(678, 108, 75, 75);
    labels[34].setBounds(760, 93, 75, 15);
    sliders[34].setTextBoxStyle(juce::Slider::TextBoxBelow, false, 48, 16);
    sliders[34].setBounds(760, 108, 75, 75);
    distortionGraphs[0].setBounds(843, 117, 56, 42);
    labels[40].setBounds(967, 93, 75, 15);
    sliders[40].setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 16);
    sliders[40].setBounds(967, 108, 75, 75);
    labels[41].setBounds(967, 201, 75, 15);
    sliders[41].setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 16);
    sliders[41].setBounds(967, 216, 75, 75);
    labels[15].setBounds(98, 360, 75, 15);
    sliders[15].setBounds(98, 375, 75, 75);
    labels[36].setBounds(178, 360, 75, 15);
    sliders[36].setTextBoxStyle(juce::Slider::TextBoxBelow, false, 48, 16);
    sliders[36].setBounds(178, 375, 75, 75);
    distortionGraphs[2].setBounds(260, 384, 56, 42);
    labels[38].setBounds(336, 360, 75, 15);
    sliders[38].setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 16);
    sliders[38].setBounds(336, 375, 75, 75);
    labels[39].setBounds(415, 360, 75, 15);
    sliders[39].setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 16);
    sliders[39].setBounds(415, 375, 75, 75);
    layoutFmRow({ 16, 17, 18, 37 }, &distortionGraphs[3],
                30, 490, 460, 90, 68);
    const auto centerDistortionLabel = [this](
        size_t index, const SineDistortionGraph& graph)
    {
        const auto sliderBounds = sliders[index].getBounds();
        const auto graphBounds = graph.getBounds();
        labels[index].setBounds(
            sliderBounds.getX(), sliderBounds.getY() - 15,
            graphBounds.getRight() - sliderBounds.getX(), 15);
    };
    centerDistortionLabel(34, distortionGraphs[0]);
    centerDistortionLabel(35, distortionGraphs[1]);
    centerDistortionLabel(36, distortionGraphs[2]);
    centerDistortionLabel(37, distortionGraphs[3]);
    layoutControl(19, 530, 338, 100);
    layoutControl(20, 630, 338, 100);
    layoutControl(21, 730, 338, 100);
    layoutControl(22, 870, 338, 100);
    layoutControl(23, 990, 338, 100);
    layoutControl(24, 26, 658, 76);
    layoutControl(25, 103, 658, 76);
    layoutControl(26, 180, 658, 76);
    layoutControl(27, 288, 658, 76);
    layoutControl(28, 365, 658, 76);
    layoutControl(29, 442, 658, 76);
    layoutControl(30, 550, 672, 80);
    layoutControl(31, 630, 672, 80);
    layoutControl(32, 710, 672, 80);
    layoutControl(33, 790, 672, 80);
    chorusBeforeEffectsButton.setBounds(630, 644, 160, 22);
    layoutControl(42, 905, 658, 90);
    layoutControl(43, 997, 658, 90);
    constexpr int outputLeft = 522;
    constexpr int outputWidth = 316;
    constexpr int outputCellWidth = outputWidth / 3;
    const auto outputRowY = 493;
    layoutControl(7, outputLeft, outputRowY, outputCellWidth);
    layoutControl(14, outputLeft + outputCellWidth, outputRowY, outputCellWidth);
    layoutControl(0, outputLeft + 2 * outputCellWidth, outputRowY, outputCellWidth);

    constexpr int buttonY = 16;
    constexpr int buttonHeight = 26;
    constexpr int buttonGap = 2;
    const std::array<juce::TextButton*, 8> topButtons {
        &loadPresetButton, &savePresetButton, &randomizeAllButton,
        &randomizeOscFmButton, &randomizeAdsrButton, &randomizeEffectsButton,
        &resetButton, &allNotesOffButton
    };
    std::array<int, topButtons.size()> buttonWidths {};
    const std::array<int, topButtons.size() - 1> buttonGaps {
        buttonGap, 6, buttonGap, buttonGap, buttonGap, 8, 8
    };
    const auto totalGaps =
        std::accumulate(buttonGaps.begin(), buttonGaps.end(), 0);
    auto* clucKeyLookAndFeel =
        static_cast<ClucKeyLookAndFeel*>(buttonLookAndFeel.get());
    auto totalButtonWidth = totalGaps;
    for (int fontHeightTenths = 108; fontHeightTenths >= 90; --fontHeightTenths)
    {
        clucKeyLookAndFeel->setTextButtonFontHeight(
            static_cast<float>(fontHeightTenths) * 0.1f);
        totalButtonWidth = totalGaps;
        for (size_t index = 0; index < topButtons.size(); ++index)
        {
            buttonWidths[index] =
                topButtons[index]->getBestWidthForHeight(buttonHeight);
            totalButtonWidth += buttonWidths[index];
        }

        if (totalButtonWidth <= getWidth() - 20 - 350)
            break;
    }

    auto buttonX = getWidth() - 20 - totalButtonWidth;
    for (size_t index = 0; index < topButtons.size(); ++index)
    {
        topButtons[index]->setBounds(buttonX, buttonY, buttonWidths[index],
                                     buttonHeight);
        buttonX += buttonWidths[index];
        if (index < buttonGaps.size())
            buttonX += buttonGaps[index];
    }
    processSustainButton.setBounds(195, buttonY, 140, buttonHeight);
    keyboard.setBounds(0, getHeight() - 52, getWidth(), 52);
}

void ClucKeyAudioProcessorEditor::timerCallback()
{
    keyboard.setActiveNotes(audioProcessor.getActiveMidiNotes());
    if (audioProcessor.consumeMidiActivity())
    {
        cluckeyFlashLevel = 1.0f;
        cluckeyFlashHoldTicks = 6;
    }
    else if (cluckeyFlashHoldTicks > 0)
        --cluckeyFlashHoldTicks;
    else
        cluckeyFlashLevel = juce::jmax(0.0f, cluckeyFlashLevel - 0.05f);

    distortionGraphs[0].setDistortion(
        audioProcessor.parameters.getRawParameterValue("bodyCarrierDistortion")->load());
    distortionGraphs[1].setDistortion(
        audioProcessor.parameters.getRawParameterValue("bodyModulatorDistortion")->load());
    distortionGraphs[2].setDistortion(
        audioProcessor.parameters.getRawParameterValue("tineCarrierDistortion")->load());
    distortionGraphs[3].setDistortion(
        audioProcessor.parameters.getRawParameterValue("tineModulatorDistortion")->load());
    repaint();
}
