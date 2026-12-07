#include "PluginEditor.h"
#include "BinaryData.h"

#include <algorithm>
#include <vector>

namespace
{
    const juce::Colour backgroundColour(0xff000000);
    const juce::Colour panelColour(0xff20232c);
    const juce::Colour textColour(0xffe6e8ef);
    const juce::Colour midiRoutingColour(0xff55c8e8);
    const juce::Colour kickPitchColour(0xff72d6c2);
    const juce::Colour kickBodyColour(0xffffb45f);
    const juce::Colour kickClickColour(0xff9b8cff);
    const juce::Colour kickDriveColour(0xffff718a);
    const juce::Colour kickOutputColour(0xff55c8e8);
    const juce::Colour snareBodyColour(0xffffb45f);
    const juce::Colour snareNoiseColour(0xff9b8cff);
    const juce::Colour snareFilterColour(0xff72d6c2);
    const juce::Colour snareOutputColour(0xff55c8e8);
    const juce::Colour hatPitchColour(0xffffb45f);
    const juce::Colour hatNoiseColour(0xff72d6c2);
    const juce::Colour hatDecayColour(0xff9b8cff);
    const juce::Colour hatOutputColour(0xffff718a);
    const juce::Colour cymbalResonatorColour(0xffffb45f);
    const juce::Colour cymbalNoiseColour(0xff9b8cff);
    const juce::Colour cymbalFilterColour(0xff72d6c2);
    const juce::Colour cymbalControlColour(0xffff718a);

    enum class ControlType
    {
        rotary,
        linear,
        toggle
    };

    constexpr int standardControlRowHeight = 104;
    constexpr int midiControlRowHeight = 76;
    constexpr int controlGroupChromeHeight = 36;

    struct ControlSpec
    {
        const char* id;
        const char* name;
        const char* suffix;
        ControlType type = ControlType::rotary;
        int decimalPlaces = 1;
        juce::Colour colour {};
    };

    struct ControlGroupSpec
    {
        const char* name;
        juce::Colour colour;
        std::vector<ControlSpec> controls;
        int controlsPerRow = 2;
        bool midiGroup = false;
        int minimumHeight = 0;
    };

    enum class MidiPanelLayout
    {
        fullWidthBelow,
        rightOfFirstPanel,
        belowFirstTwoPanels
    };

    const juce::Colour inactiveTabColour(0xff20232c);

    class ParameterControl : public juce::Component
    {
    public:
        ParameterControl(juce::AudioProcessorValueTreeState& state,
                         const ControlSpec& spec, juce::Colour groupColour,
                         const juce::String& knobSvg, const juce::String& scaleSvg)
            : type(spec.type)
        {
            const auto colour = spec.colour.isTransparent()
                ? groupColour : spec.colour;
            if (type == ControlType::toggle)
            {
                toggle.setButtonText(spec.name);
                toggle.setColour(juce::ToggleButton::textColourId, textColour);
                toggle.setColour(juce::ToggleButton::tickColourId, colour);
                addAndMakeVisible(toggle);
                buttonAttachment =
                    std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(
                        state, spec.id, toggle);
                return;
            }

            label.setText(spec.name, juce::dontSendNotification);
            label.setFont(juce::Font(juce::FontOptions(10.5f)));
            label.setJustificationType(juce::Justification::centred);
            label.setColour(juce::Label::textColourId, textColour);
            addAndMakeVisible(label);

            slider.setSliderStyle(type == ControlType::linear
                ? juce::Slider::LinearHorizontal
                : juce::Slider::RotaryHorizontalVerticalDrag);
            slider.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 68, 16);
            slider.setColour(juce::Slider::textBoxTextColourId, textColour);
            slider.setColour(juce::Slider::textBoxBackgroundColourId, panelColour);
            slider.setColour(juce::Slider::rotarySliderFillColourId, colour);
            slider.setColour(juce::Slider::rotarySliderOutlineColourId,
                             colour.withAlpha(0.35f));
            slider.setColour(juce::Slider::thumbColourId, colour);
            slider.setColour(juce::Slider::trackColourId, colour.withAlpha(0.45f));
            slider.setTextValueSuffix(spec.suffix);
            slider.setNumDecimalPlacesToDisplay(spec.decimalPlaces);
            if (type == ControlType::rotary)
            {
                if (! slider.setSvgAssets(
                        knobSvg, scaleSvg, juce::Colours::black, colour,
                        colour.withMultipliedBrightness(0.5f).withAlpha(0.75f),
                        { 0.5f, 0.5f }))
                    juce::Logger::writeToLog(
                        "FlogItKit: failed to load SVG rotary slider artwork.");
            }
            addAndMakeVisible(slider);
            sliderAttachment =
                std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
                    state, spec.id, slider);
        }

        void resized() override
        {
            if (type == ControlType::toggle)
            {
                toggle.setBounds(getLocalBounds().reduced(8, 18));
                return;
            }

            label.setBounds(2, 0, getWidth() - 4, 18);
            slider.setBounds(4, 18, getWidth() - 8, getHeight() - 20);
        }

    private:
        ControlType type;
        juce::Label label;
        SvgRotarySlider slider;
        juce::ToggleButton toggle;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>
            sliderAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>
            buttonAttachment;
    };

    class ControlGrid : public juce::Component
    {
    public:
        ControlGrid(juce::AudioProcessorValueTreeState& state,
                    const std::vector<ControlSpec>& specs, juce::Colour colour,
                    int controlsPerRow, bool midiGroup,
                    const juce::String& knobSvg, const juce::String& scaleSvg)
            : columns(controlsPerRow),
              rowHeight(midiGroup ? midiControlRowHeight
                                  : standardControlRowHeight)
        {
            controls.reserve(specs.size());
            for (const auto& spec : specs)
            {
                auto control = std::make_unique<ParameterControl>(
                    state, spec, colour, knobSvg, scaleSvg);
                addAndMakeVisible(*control);
                controls.push_back(std::move(control));
            }
        }

        int getRequiredHeight() const
        {
            const auto rows = static_cast<int>((controls.size() + columns - 1) / columns);
            return rows * rowHeight;
        }

        void resized() override
        {
            const auto cellWidth = getWidth() / columns;
            for (size_t index = 0; index < controls.size(); ++index)
            {
                const auto column = static_cast<int>(index % columns);
                const auto row = static_cast<int>(index / columns);
                controls[index]->setBounds(column * cellWidth + 2,
                    row * rowHeight + 2, cellWidth - 4, rowHeight - 4);
            }
        }

    private:
        int columns;
        int rowHeight;
        std::vector<std::unique_ptr<ParameterControl>> controls;
    };

    class ControlGroup : public juce::Component
    {
    public:
        ControlGroup(juce::AudioProcessorValueTreeState& state,
                     const ControlGroupSpec& spec,
                     const juce::String& knobSvg, const juce::String& scaleSvg)
            : colour(spec.colour),
              title(spec.name),
              minimumHeight(spec.minimumHeight),
              grid(state, spec.controls, spec.colour,
                   spec.controlsPerRow, spec.midiGroup, knobSvg, scaleSvg)
        {
            addAndMakeVisible(grid);
        }

        void paint(juce::Graphics& graphics) override
        {
            graphics.setColour(panelColour);
            graphics.fillRoundedRectangle(getLocalBounds().toFloat(), 8.0f);
            graphics.setColour(colour.withAlpha(0.8f));
            graphics.drawRoundedRectangle(getLocalBounds().toFloat(), 8.0f, 1.0f);
            graphics.setColour(colour);
            graphics.setFont(juce::FontOptions(11.0f, juce::Font::bold));
            graphics.drawText(title, 10, 5, getWidth() - 20, 18,
                              juce::Justification::centredLeft);
        }

        void resized() override
        {
            grid.setBounds(8, 28, getWidth() - 16, grid.getRequiredHeight());
        }

        int getRequiredHeight() const
        {
            return juce::jmax(minimumHeight,
                              grid.getRequiredHeight() + controlGroupChromeHeight);
        }

    private:
        juce::Colour colour;
        juce::String title;
        int minimumHeight;
        ControlGrid grid;
    };

    class InstrumentContents : public juce::Component
    {
    public:
        InstrumentContents(juce::AudioProcessorValueTreeState& state,
                          const std::vector<ControlGroupSpec>& groups,
                          const juce::String& knobSvg, const juce::String& scaleSvg,
                          MidiPanelLayout midiPanelLayout)
            : midiPanelLayout(midiPanelLayout)
        {
            groupPanels.reserve(groups.size());
            for (const auto& group : groups)
            {
                auto panel = std::make_unique<ControlGroup>(
                    state, group, knobSvg, scaleSvg);
                addAndMakeVisible(*panel);
                groupPanels.push_back(std::move(panel));
            }
        }

        int getRequiredHeight() const
        {
            if (groupPanels.empty())
                return 0;

            constexpr int gap = 8;
            const auto mainGroupCount = static_cast<int>(groupPanels.size()) - 1;
            int tallestMainGroup = 0;
            int tallestGroupBesideFirstPanel = 0;
            int tallestFirstTwoGroups = 0;
            for (int index = 0; index < mainGroupCount; ++index)
            {
                const auto panelHeight =
                    groupPanels[static_cast<size_t>(index)]->getRequiredHeight();
                tallestMainGroup = juce::jmax(tallestMainGroup, panelHeight);
                if (index > 0)
                    tallestGroupBesideFirstPanel =
                        juce::jmax(tallestGroupBesideFirstPanel, panelHeight);
                if (index < 2)
                    tallestFirstTwoGroups =
                        juce::jmax(tallestFirstTwoGroups, panelHeight);
            }

            auto midiY = gap + tallestMainGroup + gap;
            if (midiPanelLayout == MidiPanelLayout::rightOfFirstPanel)
                midiY = gap + tallestGroupBesideFirstPanel + gap;
            else if (midiPanelLayout == MidiPanelLayout::belowFirstTwoPanels)
                midiY = gap + tallestFirstTwoGroups + gap;

            const auto mainPanelsBottom = gap + tallestMainGroup;
            const auto midiPanelBottom =
                midiY + groupPanels.back()->getRequiredHeight();
            return juce::jmax(mainPanelsBottom, midiPanelBottom) + 12;
        }

        void resized() override
        {
            if (groupPanels.empty())
                return;

            constexpr int gap = 8;
            const auto mainGroupCount = static_cast<int>(groupPanels.size()) - 1;
            const auto width = getWidth() - 2 * gap;
            const auto panelWidth = (width - (mainGroupCount - 1) * gap)
                / mainGroupCount;
            int tallestMainGroup = 0;
            int tallestGroupBesideFirstPanel = 0;
            int tallestFirstTwoGroups = 0;
            for (int index = 0; index < mainGroupCount; ++index)
            {
                auto& panel = *groupPanels[static_cast<size_t>(index)];
                const auto panelHeight = panel.getRequiredHeight();
                tallestMainGroup = juce::jmax(tallestMainGroup, panelHeight);
                if (index > 0)
                    tallestGroupBesideFirstPanel =
                        juce::jmax(tallestGroupBesideFirstPanel, panelHeight);
                if (index < 2)
                    tallestFirstTwoGroups =
                        juce::jmax(tallestFirstTwoGroups, panelHeight);
                panel.setBounds(gap + index * (panelWidth + gap), gap,
                                panelWidth, panelHeight);
            }

            auto& midiPanel = *groupPanels.back();
            auto midiY = gap + tallestMainGroup + gap;
            if (midiPanelLayout == MidiPanelLayout::rightOfFirstPanel)
            {
                midiY = gap + tallestGroupBesideFirstPanel + gap;
                const auto midiX = gap + panelWidth + gap;
                midiPanel.setBounds(midiX, midiY,
                    getWidth() - midiX - gap, midiPanel.getRequiredHeight());
                groupPanels.front()->setBounds(
                    gap, gap, panelWidth, midiY + midiPanel.getRequiredHeight() - gap);
            }
            else if (midiPanelLayout == MidiPanelLayout::belowFirstTwoPanels)
            {
                midiY = gap + tallestFirstTwoGroups + gap;
                midiPanel.setBounds(gap, midiY,
                    2 * panelWidth + gap, midiPanel.getRequiredHeight());
                const auto lastPanelX =
                    gap + (mainGroupCount - 1) * (panelWidth + gap);
                groupPanels[static_cast<size_t>(mainGroupCount - 1)]->setBounds(
                    lastPanelX, gap, panelWidth,
                    midiY + midiPanel.getRequiredHeight() - gap);
            }
            else
            {
                midiPanel.setBounds(gap, midiY,
                                    width, midiPanel.getRequiredHeight());
            }
        }

    private:
        MidiPanelLayout midiPanelLayout;
        std::vector<std::unique_ptr<ControlGroup>> groupPanels;
    };

    class InstrumentTab : public juce::Component
    {
    public:
        InstrumentTab(juce::AudioProcessorValueTreeState& state,
                      const std::vector<ControlGroupSpec>& groups,
                      const juce::String& knobSvg, const juce::String& scaleSvg,
                      MidiPanelLayout midiPanelLayout =
                          MidiPanelLayout::fullWidthBelow)
            : contents(state, groups, knobSvg, scaleSvg, midiPanelLayout)
        {
            viewport.setViewedComponent(&contents, false);
            viewport.setScrollBarsShown(false, false);
            viewport.setScrollBarThickness(12);
            addAndMakeVisible(viewport);
        }

        void paint(juce::Graphics& graphics) override
        {
            graphics.fillAll(backgroundColour);
        }

        void resized() override
        {
            viewport.setBounds(getLocalBounds().reduced(6));
            contents.setSize(viewport.getWidth(),
                             juce::jmax(viewport.getHeight(),
                                        contents.getRequiredHeight()));
        }

    private:
        InstrumentContents contents;
        juce::Viewport viewport;
    };

    const std::vector<ControlGroupSpec> kickGroups {
        { "PITCH SWEEP", kickPitchColour, {
            { "kickPitchStart", "PITCH START", " Hz", ControlType::rotary, 1 },
            { "kickBodyPitch", "BODY PITCH", " Hz", ControlType::rotary, 1 },
            { "kickSweepTime", "SWEEP TIME", " ms", ControlType::rotary, 1 },
            { "kickSweepCurve", "SWEEP CURVE", " %", ControlType::rotary, 1 }
        } },
        { "CLICK TRANSIENT", kickClickColour, {
            { "kickClickAmount", "CLICK AMOUNT", " %", ControlType::rotary, 1 },
            { "kickClickTone", "CLICK TONE", " Hz", ControlType::rotary, 0 },
            { "kickClickDecay", "CLICK DECAY", " ms", ControlType::rotary, 1 }
        } },
        { "BODY & OUTPUT", kickBodyColour, {
            { "kickDecay", "DECAY", " s", ControlType::rotary, 2 },
            { "kickDrive", "DRIVE", " dB", ControlType::rotary, 1,
              kickDriveColour },
            { "kickOutput", "OUTPUT", " %", ControlType::rotary, 1,
              kickOutputColour }
        } },
        { "MIDI PITCH ROUTING", midiRoutingColour, {
            { "kickTriggerPitch", "TRIGGER PITCH", "", ControlType::linear, 0 },
            { "kickHomePitch", "HOME PITCH", "", ControlType::linear, 0 },
            { "kickRespondToAllPitches", "RESPOND TO ALL PITCHES", "",
              ControlType::toggle, 0 }
        }, 3, true }
    };

    const std::vector<ControlGroupSpec> snareGroups {
        { "DRUM MODES", snareBodyColour, {
            { "snareBodyLevel", "BODY LEVEL", " %", ControlType::rotary, 1 },
            { "snareBodyPitch", "BODY PITCH", " Hz", ControlType::rotary, 1 },
            { "snarePitchDrop", "PITCH DROP", " st", ControlType::rotary, 1 },
            { "snarePitchDropTime", "DROP TIME", " ms", ControlType::rotary, 1 },
            { "snareBodyAttack", "BODY ATTACK", " ms", ControlType::rotary, 2 },
            { "snareBodyDecay", "BODY DECAY", " ms", ControlType::rotary, 1 },
            { "snareUpperModeLevel", "UPPER MODE", " %", ControlType::rotary, 1 }
        } },
        { "SIZZLE ADSR", snareNoiseColour, {
            { "snareNoiseLevel", "NOISE LEVEL", " %", ControlType::rotary, 1 },
            { "snareNoiseAttack", "NOISE ATTACK", " ms", ControlType::rotary, 2 },
            { "snareNoiseDecay", "NOISE DECAY", " ms", ControlType::rotary, 1 },
            { "snareNoiseSustain", "NOISE SUSTAIN", " %", ControlType::rotary, 1 },
            { "snareNoiseSustainTime", "SUSTAIN TIME", " ms", ControlType::rotary, 1 },
            { "snareNoiseRelease", "NOISE RELEASE", " ms", ControlType::rotary, 1 }
        } },
        { "NOISE FILTERS", snareFilterColour, {
            { "snareFilterOneFrequency", "NOTCH 1 FREQ", " Hz",
              ControlType::rotary, 0 },
            { "snareFilterOneQ", "NOTCH 1 Q", "", ControlType::rotary, 2 },
            { "snareFilterTwoFrequency", "NOTCH 2 FREQ", " Hz",
              ControlType::rotary, 0 },
            { "snareFilterTwoQ", "NOTCH 2 Q", "", ControlType::rotary, 2 },
            { "snareNoiseLowPass", "NOISE LOW-PASS", " Hz", ControlType::rotary, 0 }
        } },
        { "IMPACT / OUTPUT", snareOutputColour, {
            { "snareImpactSensitivity", "IMPACT SENSITIVITY", " %",
              ControlType::rotary, 1 },
            { "snareMasterPitch", "MASTER PITCH", " st", ControlType::rotary, 1 },
            { "snareDrive", "DRIVE", " dB", ControlType::rotary, 1 },
            { "snareOutput", "OUTPUT", " %", ControlType::rotary, 1 }
        }, 2, false, 3 * standardControlRowHeight + controlGroupChromeHeight },
        { "MIDI PITCH ROUTING", midiRoutingColour, {
            { "snareTriggerPitch", "TRIGGER PITCH", "", ControlType::linear, 0 },
            { "snareHomePitch", "HOME PITCH", "", ControlType::linear, 0 },
            { "snareRespondToAllPitches", "RESPOND TO ALL PITCHES", "",
              ControlType::toggle, 0 }
        }, 3, true }
    };

    const std::vector<ControlGroupSpec> hatGroups {
        { "HIGH-PASS NOISE", hatNoiseColour, {
            { "hatNoiseLevel", "NOISE LEVEL", " %", ControlType::rotary, 1 },
            { "hatNoiseTone", "NOISE TONE", " Hz", ControlType::rotary, 0 }
        } },
        { "CLOSED / OPEN DECAY", hatDecayColour, {
            { "hatClosedDecay", "CLOSED DECAY", " ms", ControlType::rotary, 1 },
            { "hatOpenDecay", "OPEN DECAY", " ms", ControlType::rotary, 1 }
        } },
        { "OUTPUT", hatOutputColour, {
            { "hatDrive", "DRIVE", " dB", ControlType::rotary, 1 },
            { "hatOutput", "OUTPUT", " %", ControlType::rotary, 1 }
        } },
        { "MIDI PITCH ROUTING", midiRoutingColour, {
            { "hatClosedTriggerPitch", "CLOSED HAT PITCH", "",
              ControlType::linear, 0 },
            { "hatOpenTriggerPitch", "OPEN HAT PITCH", "",
              ControlType::linear, 0 },
            { "hatHomePitch", "HOME PITCH", "", ControlType::linear, 0 },
            { "hatRespondToAllPitches", "RESPOND TO ALL PITCHES", "",
              ControlType::toggle, 0 }
        }, 4, true }
    };

    const std::vector<ControlGroupSpec> cymbalGroups {
        { "RESONATOR BANK", cymbalResonatorColour, {
            { "cymbalResonatorCount", "RESONATOR COUNT", "",
              ControlType::rotary, 0 },
            { "cymbalFrequencyLow", "LOW FREQUENCY", " Hz",
              ControlType::rotary, 0 },
            { "cymbalFrequencyHigh", "HIGH FREQUENCY", " Hz",
              ControlType::rotary, 0 },
            { "cymbalResonatorDecay", "RING DECAY", " s",
              ControlType::rotary, 2 },
            { "cymbalResonatorDecayMultiplier", "DECAY MULT", "x",
              ControlType::rotary, 2 },
            { "cymbalResonatorLevel", "RESONATOR LEVEL", " %",
              ControlType::rotary, 1 }
        } },
        { "NOISE / BRIGHTNESS", cymbalNoiseColour, {
            { "cymbalBuildTime", "BRIGHTNESS BUILD", " ms",
              ControlType::rotary, 1 },
            { "cymbalNoiseDecay", "NOISE DECAY", " s", ControlType::rotary, 2 },
            { "cymbalLowPassStart", "LP START", " Hz", ControlType::rotary, 0 },
            { "cymbalLowPassPeak", "LP PEAK", " Hz", ControlType::rotary, 0 },
            { "cymbalLowPassEnd", "LP END", " Hz", ControlType::rotary, 0 },
            { "cymbalShimmer", "SHIMMER", " %", ControlType::rotary, 1 }
        } },
        { "HIT / ENVELOPE / OUTPUT", cymbalFilterColour, {
            { "cymbalOverallDecay", "OVERALL DECAY", " s", ControlType::rotary, 2 },
            { "cymbalDecayShape", "DECAY SHAPE", " %", ControlType::rotary, 1 },
            { "cymbalImpact", "STICK IMPACT", " %", ControlType::rotary, 1 },
            { "cymbalVelocitySensitivity", "VELOCITY RESPONSE", " %",
              ControlType::rotary, 1 },
            { "cymbalRandomness", "RANDOMNESS", " %", ControlType::rotary, 1 },
            { "cymbalNoiseSeed", "NOISE SEED", "", ControlType::linear, 0 },
            { "cymbalDrive", "DRIVE", " dB", ControlType::rotary, 1,
              cymbalControlColour },
            { "cymbalOutput", "OUTPUT", " %", ControlType::rotary, 1,
              cymbalControlColour }
        } },
        { "MIDI PITCH ROUTING", midiRoutingColour, {
            { "cymbalTriggerPitch", "TRIGGER PITCH", "", ControlType::linear, 0 },
            { "cymbalHomePitch", "HOME PITCH", "", ControlType::linear, 0 },
            { "cymbalRespondToAllPitches", "RESPOND TO ALL PITCHES", "",
              ControlType::toggle, 0 }
        }, 3, true }
    };

    std::vector<juce::String> parameterIdsForGroups(
        const std::vector<ControlGroupSpec>& groups)
    {
        std::vector<juce::String> ids;
        for (const auto& group : groups)
            for (const auto& control : group.controls)
                ids.emplace_back(control.id);
        return ids;
    }

    const std::array<std::vector<juce::String>, 4> tabParameterIds {
        parameterIdsForGroups(kickGroups),
        parameterIdsForGroups(snareGroups),
        parameterIdsForGroups(hatGroups),
        parameterIdsForGroups(cymbalGroups)
    };

    juce::String presetFileExtension(bool currentTab, int tabIndex)
    {
        if (! currentTab)
            return ".flogkit";

        constexpr std::array<const char*, 4> extensions {
            ".flogit", ".peckit", ".flapit", ".smashit"
        };
        return extensions[static_cast<size_t>(juce::jlimit(0, 3, tabIndex))];
    }

    juce::String presetRootTag(bool currentTab)
    {
        return currentTab ? "FlogItKitTabPreset" : "FlogItKitKitPreset";
    }
}

void FlogItKitAudioProcessorEditor::TabLookAndFeel::drawTabButton(
    juce::TabBarButton& button, juce::Graphics& graphics,
    bool isMouseOver, bool isMouseDown)
{
    auto activeArea = button.getActiveArea();
    const auto tabColour = button.isFrontTab()
        ? kickBodyColour
        : inactiveTabColour;
    graphics.setColour(tabColour);
    graphics.fillRect(activeArea);

    graphics.setColour(button.isFrontTab()
        ? tabColour.brighter(0.25f)
        : tabColour.brighter(0.12f));
    graphics.fillRect(activeArea.removeFromTop(1));

    auto tabTextColour = button.isFrontTab() ? juce::Colours::black : textColour;
    if (! button.isEnabled())
        tabTextColour = tabTextColour.withAlpha(0.45f);
    else if (isMouseOver || isMouseDown)
        tabTextColour = tabTextColour.brighter(0.2f);

    const auto textArea = button.getTextArea().toFloat();
    auto length = textArea.getWidth();
    auto depth = textArea.getHeight();
    if (button.getTabbedButtonBar().isVertical())
        std::swap(length, depth);

    juce::TextLayout textLayout;
    juce::LookAndFeel_V3::createTabTextLayout(
        button, length, depth, tabTextColour, textLayout);
    graphics.saveState();
    textLayout.draw(graphics, textArea);
    graphics.restoreState();
}

FlogItKitAudioProcessorEditor::FlogItKitAudioProcessorEditor(
    FlogItKitAudioProcessor& processor)
    : AudioProcessorEditor(&processor), audioProcessor(processor)
{
    titleTypeface = juce::Typeface::createSystemTypefaceFor(
        BinaryData::OrbitronBold_ttf, BinaryData::OrbitronBold_ttfSize);
    if (titleTypeface == nullptr)
        juce::Logger::writeToLog("FlogItKit: failed to load embedded Orbitron font.");

    const auto knobSvg = juce::String::fromUTF8(
        reinterpret_cast<const char*>(BinaryData::knob_slider_fixed_narrow_svg),
        BinaryData::knob_slider_fixed_narrow_svgSize);
    const auto scaleSvg = juce::String::fromUTF8(
        reinterpret_cast<const char*>(BinaryData::knob_scale_fixed_svg),
        BinaryData::knob_scale_fixed_svgSize);
    const auto roosterImage = juce::ImageCache::getFromMemory(
        BinaryData::rooster_solid_jpg, BinaryData::rooster_solid_jpgSize);
    if (roosterImage.isNull())
        juce::Logger::writeToLog("FlogItKit: failed to load rooster artwork.");
    roosterImageComponent.setImage(roosterImage);
    roosterImageComponent.setImagePlacement(
        juce::RectanglePlacement::centred
            | juce::RectanglePlacement::onlyReduceInSize);
    roosterImageComponent.setAlpha(0.5f);
    addAndMakeVisible(roosterImageComponent);

    setSize(1100, 706);
    tabs.setLookAndFeel(&tabLookAndFeel);
    tabs.setTabBarDepth(38);
    tabs.setColour(juce::TabbedComponent::backgroundColourId, backgroundColour);
    tabs.setColour(juce::TabbedComponent::outlineColourId, panelColour);
    tabs.setColour(juce::TabbedButtonBar::tabTextColourId, textColour);
    tabs.setColour(juce::TabbedButtonBar::frontTextColourId, textColour);
    tabs.setColour(juce::TabbedButtonBar::tabOutlineColourId, panelColour);
    tabs.setColour(juce::TabbedButtonBar::frontOutlineColourId, kickPitchColour);
    tabs.addTab("FlogIt", kickPitchColour, new InstrumentTab(
        audioProcessor.parameters, kickGroups, knobSvg, scaleSvg), true);
    tabs.addTab("PeckIt", snareBodyColour, new InstrumentTab(
        audioProcessor.parameters, snareGroups, knobSvg, scaleSvg,
        MidiPanelLayout::rightOfFirstPanel), true);
    tabs.addTab("FlapIt", hatNoiseColour, new InstrumentTab(
        audioProcessor.parameters, hatGroups, knobSvg, scaleSvg), true);
    tabs.addTab("SmashIt", cymbalResonatorColour, new InstrumentTab(
        audioProcessor.parameters, cymbalGroups, knobSvg, scaleSvg,
        MidiPanelLayout::belowFirstTwoPanels), true);
    addAndMakeVisible(tabs);

    loadPresetButton.onClick = [this] { choosePreset(false, false); };
    savePresetButton.onClick = [this] { choosePreset(true, false); };
    loadTabPresetButton.onClick = [this] { choosePreset(false, true); };
    saveTabPresetButton.onClick = [this] { choosePreset(true, true); };

    for (auto* button : { &loadPresetButton, &savePresetButton,
                          &loadTabPresetButton, &saveTabPresetButton })
    {
        button->setColour(juce::TextButton::buttonColourId, panelColour);
        button->setColour(juce::TextButton::buttonOnColourId,
                          kickBodyColour.darker(0.2f));
        button->setColour(juce::TextButton::textColourOffId, textColour);
        button->setColour(juce::TextButton::textColourOnId, juce::Colours::black);
        addAndMakeVisible(*button);
    }

    allNotesOffButton.setColour(juce::TextButton::buttonColourId,
                                juce::Colour(0xff7a252c));
    allNotesOffButton.setColour(juce::TextButton::textColourOffId, textColour);
    allNotesOffButton.setColour(juce::TextButton::buttonOnColourId,
                                juce::Colour(0xff9a3038));
    allNotesOffButton.setColour(juce::TextButton::textColourOnId, textColour);
    allNotesOffButton.onClick = [this] { audioProcessor.stopAllNotes(); };
    addAndMakeVisible(allNotesOffButton);

    tabDefaultsButton.setColour(juce::TextButton::buttonColourId,
                                juce::Colour(0xff7a252c));
    tabDefaultsButton.setColour(juce::TextButton::textColourOffId, textColour);
    tabDefaultsButton.setColour(juce::TextButton::buttonOnColourId,
                                juce::Colour(0xff9a3038));
    tabDefaultsButton.setColour(juce::TextButton::textColourOnId, textColour);
    tabDefaultsButton.onClick = [this]
    {
        const auto tabIndex = juce::jlimit(0, 3, tabs.getCurrentTabIndex());
        for (const auto& id : tabParameterIds[static_cast<size_t>(tabIndex)])
        {
            auto* parameter = audioProcessor.parameters.getParameter(id);
            parameter->setValueNotifyingHost(parameter->getDefaultValue());
        }
    };
    addAndMakeVisible(tabDefaultsButton);

    keyboard.setKeyColours(juce::Colour(0xff0d3545), juce::Colour(0xff102753),
                           juce::Colour(0xffffb45f), juce::Colour(0xff007f99),
                           juce::Colour(0xff23468f));
    keyboard.setHighlightedKeyColours(juce::Colour(0xff9a6b00),
                                      juce::Colour(0xffffc857));
    keyboard.setMidiMessageCallback([this](const juce::MidiMessage& message)
    {
        audioProcessor.enqueueKeyboardMidiMessage(message);
    });
    addAndMakeVisible(keyboard);
    startTimerHz(20);
}

FlogItKitAudioProcessorEditor::~FlogItKitAudioProcessorEditor()
{
    stopTimer();
    tabs.setLookAndFeel(nullptr);
}

void FlogItKitAudioProcessorEditor::timerCallback()
{
    enforceExclusiveRespondToAllPitches();
    keyboard.setActiveNotes(audioProcessor.getActiveMidiNotes());
    keyboard.setHighlightedNotes(getHighlightedNotes());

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

void FlogItKitAudioProcessorEditor::enforceExclusiveRespondToAllPitches()
{
    constexpr std::array<const char*, 4> parameterIds {
        "kickRespondToAllPitches", "snareRespondToAllPitches",
        "hatRespondToAllPitches", "cymbalRespondToAllPitches"
    };

    auto activeIndex = -1;
    for (size_t index = 0; index < parameterIds.size(); ++index)
    {
        if (audioProcessor.parameters.getRawParameterValue(parameterIds[index])->load() > 0.5f)
        {
            activeIndex = static_cast<int>(index);
            break;
        }
    }

    if (activeIndex < 0)
        return;

    for (size_t index = 0; index < parameterIds.size(); ++index)
        if (static_cast<int>(index) != activeIndex)
            audioProcessor.parameters.getParameter(parameterIds[index])
                ->setValueNotifyingHost(0.0f);
}

std::array<bool, NeonMidiKeyboard::numMidiNotes>
FlogItKitAudioProcessorEditor::getHighlightedNotes() const
{
    std::array<bool, NeonMidiKeyboard::numMidiNotes> highlighted {};
    constexpr std::array<const char*, 4> respondParameterIds {
        "kickRespondToAllPitches", "snareRespondToAllPitches",
        "hatRespondToAllPitches", "cymbalRespondToAllPitches"
    };

    for (const auto* parameterId : respondParameterIds)
        if (audioProcessor.parameters.getRawParameterValue(parameterId)->load() > 0.5f)
            return highlighted;

    constexpr std::array<const char*, 4> triggerParameterIds {
        "kickTriggerPitch", "snareTriggerPitch",
        "hatClosedTriggerPitch", "cymbalTriggerPitch"
    };
    const auto addPitch = [&highlighted, this](const char* parameterId)
    {
        const auto pitch = juce::jlimit(
            0, NeonMidiKeyboard::numMidiNotes - 1,
            static_cast<int>(audioProcessor.parameters
                .getRawParameterValue(parameterId)->load()));
        highlighted[static_cast<size_t>(pitch)] = true;
    };

    for (const auto* parameterId : triggerParameterIds)
        addPitch(parameterId);

    const auto openHatPitch = juce::jlimit(
        0, NeonMidiKeyboard::numMidiNotes - 1,
        static_cast<int>(audioProcessor.parameters
            .getRawParameterValue("hatOpenTriggerPitch")->load()));
    highlighted[static_cast<size_t>(openHatPitch)] = true;
    return highlighted;
}

void FlogItKitAudioProcessorEditor::choosePreset(bool save, bool currentTab)
{
    const auto tabIndex = juce::jlimit(0, 3, tabs.getCurrentTabIndex());
    const auto tabName = tabs.getCurrentTabName().replaceCharacter(' ', '_');
    const auto extension = presetFileExtension(currentTab, tabIndex);
    const auto defaultName = currentTab
        ? juce::String("FlogItKit_") + tabName + extension
        : "FlogItKit" + extension;
    const auto title = save
        ? (currentTab ? "Save FlogItKit Tab Preset" : "Save FlogItKit Kit Preset")
        : (currentTab ? "Load FlogItKit Tab Preset" : "Load FlogItKit Kit Preset");
    const auto wildcard = currentTab
        ? "*" + extension + ";*.flogtab"
        : "*" + extension;
    const auto location = juce::File::getSpecialLocation(
        juce::File::userDocumentsDirectory).getChildFile(defaultName);
    presetFileChooser = std::make_unique<juce::FileChooser>(title, location, wildcard);
    const juce::Component::SafePointer<FlogItKitAudioProcessorEditor> safeThis(this);
    const auto chooserFlags = save
        ? juce::FileBrowserComponent::saveMode
            | juce::FileBrowserComponent::canSelectFiles
            | juce::FileBrowserComponent::warnAboutOverwriting
        : juce::FileBrowserComponent::openMode
            | juce::FileBrowserComponent::canSelectFiles;
    presetFileChooser->launchAsync(chooserFlags,
        [safeThis, save, currentTab, tabIndex, extension](
            const juce::FileChooser& chooser)
        {
            if (safeThis == nullptr)
                return;

            auto file = chooser.getResult();
            if (file == juce::File{})
                return;

            if (save)
            {
                if (! file.getFileExtension().equalsIgnoreCase(
                        extension))
                    file = file.withFileExtension(extension);
                safeThis->savePreset(file, currentTab, tabIndex);
            }
            else
            {
                safeThis->loadPreset(file, currentTab, tabIndex);
            }
        });
}

void FlogItKitAudioProcessorEditor::savePreset(
    const juce::File& file, bool currentTab, int tabIndex)
{
    auto state = audioProcessor.parameters.copyState();
    if (currentTab)
    {
        const auto& ids = tabParameterIds[static_cast<size_t>(tabIndex)];
        std::vector<juce::Identifier> propertiesToRemove;
        for (int propertyIndex = 0;
             propertyIndex < state.getNumProperties(); ++propertyIndex)
        {
            const auto property = state.getPropertyName(propertyIndex);
            const auto id = property.toString();
            if (std::find(ids.begin(), ids.end(), id) == ids.end())
                propertiesToRemove.push_back(property);
        }
        for (const auto& property : propertiesToRemove)
        {
            state.removeProperty(property, nullptr);
        }
    }

    const auto xml = state.createXml();
    if (xml == nullptr)
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon, "Preset Save Failed",
            "The preset could not be created.");
        return;
    }

    xml->setTagName(presetRootTag(currentTab));
    if (! file.replaceWithText(xml->toString()))
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon, "Preset Save Failed",
            "The preset could not be written.");
}

void FlogItKitAudioProcessorEditor::loadPreset(
    const juce::File& file, bool currentTab, int tabIndex)
{
    if (currentTab
        && ! file.getFileExtension().equalsIgnoreCase(
                presetFileExtension(true, tabIndex))
        && ! file.getFileExtension().equalsIgnoreCase(".flogtab"))
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon, "Preset Load Failed",
            "This file is not a preset for the selected instrument tab.");
        return;
    }

    const auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr || ! xml->hasTagName(presetRootTag(currentTab)))
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon, "Preset Load Failed",
            "The selected file is not a valid FlogItKit preset.");
        return;
    }

    xml->setTagName(audioProcessor.parameters.state.getType());
    const auto loadedState = juce::ValueTree::fromXml(*xml);
    if (! loadedState.isValid())
    {
        juce::AlertWindow::showMessageBoxAsync(
            juce::AlertWindow::WarningIcon, "Preset Load Failed",
            "The selected preset could not be read.");
        return;
    }

    if (! currentTab)
    {
        audioProcessor.parameters.replaceState(loadedState);
        return;
    }

    if (file.getFileExtension().equalsIgnoreCase(".flogtab"))
    {
        auto sourceTabIndex = -1;
        for (size_t index = 0; index < tabParameterIds.size(); ++index)
        {
            for (const auto& id : tabParameterIds[index])
                if (loadedState.hasProperty(id))
                {
                    if (sourceTabIndex >= 0
                        && sourceTabIndex != static_cast<int>(index))
                    {
                        sourceTabIndex = -2;
                        break;
                    }
                    sourceTabIndex = static_cast<int>(index);
                }
            if (sourceTabIndex == -2)
                break;
        }

        if (sourceTabIndex != tabIndex)
        {
            juce::AlertWindow::showMessageBoxAsync(
                juce::AlertWindow::WarningIcon, "Preset Load Failed",
                "This legacy tab preset belongs to a different instrument tab "
                "or its tab could not be identified.");
            return;
        }
    }

    for (const auto& id : tabParameterIds[static_cast<size_t>(tabIndex)])
        if (loadedState.hasProperty(id))
            audioProcessor.parameters.state.setProperty(
                id, loadedState.getProperty(id), nullptr);
}

void FlogItKitAudioProcessorEditor::paint(juce::Graphics& graphics)
{
    graphics.fillAll(backgroundColour);
    graphics.setColour(textColour);
    graphics.setFont(titleTypeface != nullptr
        ? juce::FontOptions(40.0f).withTypeface(titleTypeface)
        : juce::FontOptions(40.0f, juce::Font::bold));
    graphics.drawText("FLOGITKIT", 24, 8, 370, 48,
                      juce::Justification::centredLeft);
    graphics.setColour(kickOutputColour);
    graphics.setFont(juce::FontOptions(13.0f));
    graphics.drawText("KICK  /  SNARE  /  OPEN + CLOSED HI-HAT  /  CYMBAL",
                      28, 58, 380, 18, juce::Justification::centredLeft);
    graphics.setColour(panelColour);
    graphics.fillRect(20, 88, getWidth() - 40, 1);
}

void FlogItKitAudioProcessorEditor::resized()
{
    constexpr int buttonWidth = 160;
    constexpr int buttonGap = 8;
    constexpr int buttonRightMargin = 16;
    constexpr int buttonHeight = 30;
    constexpr int topRowY = 12;
    constexpr int bottomRowY = 50;
    const auto firstButtonX = getWidth() - buttonRightMargin
        - 3 * buttonWidth - 2 * buttonGap;
    roosterImageComponent.setBounds(423, 8, 150, 76);
    const auto setButtonRow = [firstButtonX, buttonWidth, buttonGap, buttonHeight](
                                  int y, juce::TextButton& first,
                                  juce::TextButton& second,
                                  juce::TextButton& third)
    {
        first.setBounds(firstButtonX, y, buttonWidth, buttonHeight);
        second.setBounds(firstButtonX + buttonWidth + buttonGap,
                         y, buttonWidth, buttonHeight);
        third.setBounds(firstButtonX + 2 * (buttonWidth + buttonGap),
                        y, buttonWidth, buttonHeight);
    };
    setButtonRow(topRowY, loadPresetButton, savePresetButton, allNotesOffButton);
    setButtonRow(bottomRowY, loadTabPresetButton, saveTabPresetButton,
                 tabDefaultsButton);
    constexpr int keyboardHeight = 52;
    constexpr int keyboardBottomMargin = 12;
    const auto keyboardY = getHeight() - keyboardHeight - keyboardBottomMargin;
    tabs.setBounds(16, 96, getWidth() - 32, keyboardY - 96 - 8);
    keyboard.setBounds(20, keyboardY, getWidth() - 40, keyboardHeight);
}
