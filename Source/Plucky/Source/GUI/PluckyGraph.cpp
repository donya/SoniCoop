#include "PluckyGraph.h"

#include <cmath>

namespace
{
    const juce::Colour gridColour(0xff24303c);
    const juce::Colour sineColour(0xffffe66d);
    const juce::Colour sawColour(0xffffc247);
    const juce::Colour squareColour(0xffff9138);
    const juce::Colour mixedColour(0xff55d68b);
    const juce::Colour envelopeColour(0xff55c8e8);

    juce::Colour getGraphColour(PluckyGraph::Type type)
    {
        if (type == PluckyGraph::Type::sine || type == PluckyGraph::Type::sineVolume)
            return sineColour;
        if (type == PluckyGraph::Type::sawtooth || type == PluckyGraph::Type::sawVolume)
            return sawColour;
        if (type == PluckyGraph::Type::square || type == PluckyGraph::Type::squareVolume)
            return squareColour;
        return type == PluckyGraph::Type::mixed ? mixedColour : envelopeColour;
    }
}

PluckyGraph::PluckyGraph(Type graphType)
    : type(graphType)
{
}

void PluckyGraph::setWaveformControls(float newSinePhase, float newSineStartVolume,
                                      float newSawPhase, float newSawStartVolume,
                                      float newSawShape, float newSquarePhase,
                                      float newSquareStartVolume, float newSquarePwm,
                                      float newSinePhaseDistortion)
{
    sinePhase = newSinePhase;
    sinePhaseDistortion = newSinePhaseDistortion;
    sineVolume = newSineStartVolume;
    sawPhase = newSawPhase;
    sawVolume = newSawStartVolume;
    sawShape = newSawShape;
    squarePhase = newSquarePhase;
    squareVolume = newSquareStartVolume;
    squarePwm = newSquarePwm;
}

void PluckyGraph::setVolumeCurve(float startVolume, float endVolume, float duration)
{
    volumeStart = startVolume;
    volumeEnd = endVolume;
    volumeRampTime = duration;
}

void PluckyGraph::setEnvelope(float attack, float decay, float sustain,
                              float sustainDecay, float shape)
{
    attackTime = attack;
    decayTime = decay;
    sustainLevel = sustain;
    sustainDecayTime = sustainDecay;
    sustainDecayShape = shape;
}

void PluckyGraph::paint(juce::Graphics& graphics)
{
    const auto graphColour = getGraphColour(type);

    const auto title = type == Type::sine ? "SINE"
        : type == Type::sawtooth ? "SAWTOOTH"
        : type == Type::square ? "SQUARE"
        : type == Type::mixed ? "MIXED WAVE"
        : type == Type::sineVolume ? "SINE VOLUME"
        : type == Type::sawVolume ? "SAW VOLUME"
        : type == Type::squareVolume ? "SQUARE VOLUME"
        : "ADSR+";
    graphics.setColour(graphColour);
    graphics.setFont(juce::Font(juce::FontOptions(type == Type::envelope ? 12.0f : 11.0f,
                                                   juce::Font::bold)));
    auto titleBounds = getLocalBounds().reduced(9, 5).removeFromTop(19);
    graphics.drawText(title, titleBounds, juce::Justification::centredLeft);
    if (type == Type::sineVolume || type == Type::sawVolume || type == Type::squareVolume)
        graphics.drawText(juce::String(volumeRampTime, 2) + " s",
                          titleBounds, juce::Justification::centredRight);

    auto plot = getLocalBounds().toFloat().reduced(12.0f, 8.0f);
    plot.removeFromTop(23.0f);
    if (type == Type::envelope)
        drawEnvelope(graphics, plot);
    else if (type == Type::sineVolume || type == Type::sawVolume
             || type == Type::squareVolume)
        drawVolumeCurve(graphics, plot);
    else
        drawWaveform(graphics, plot);
}

void PluckyGraph::drawWaveform(juce::Graphics& graphics,
                               juce::Rectangle<float> area) const
{
    graphics.setColour(gridColour);
    graphics.drawHorizontalLine(juce::roundToInt(area.getCentreY()),
                                area.getX(), area.getRight());
    graphics.drawVerticalLine(juce::roundToInt(area.getX() + area.getWidth() * 0.5f),
                              area.getY(), area.getBottom());

    juce::Path waveform;
    constexpr int pointCount = 512;
    const auto cycleCount = type == Type::mixed ? 4.0f : 2.0f;
    for (int i = 0; i <= pointCount; ++i)
    {
        const auto basePhase = cycleCount * static_cast<float>(i)
            / static_cast<float>(pointCount);
        const auto getCyclePhase = [basePhase](float phaseOffset)
        {
            const auto phase = basePhase + phaseOffset;
            return phase - std::floor(phase);
        };
        const auto sinePhaseCycle = getCyclePhase(sinePhase);
        const auto distortedSinePhase = sinePhaseCycle
            + sinePhaseDistortion
                * std::sin(juce::MathConstants<float>::twoPi * sinePhaseCycle)
                / juce::MathConstants<float>::twoPi;
        const auto sine = std::sin(juce::MathConstants<float>::twoPi
                                   * distortedSinePhase);
        const auto sawCycle = getCyclePhase(sawPhase);
        const auto saw = (sawCycle < sawShape
            ? -1.0f + 2.0f * sawCycle / sawShape
            : 1.0f - 2.0f * (sawCycle - sawShape) / (1.0f - sawShape));
        const auto squareCycle = getCyclePhase(squarePhase);
        const auto square = squareCycle < squarePwm ? 1.0f : -1.0f;
        const auto value = type == Type::sine ? sine
            : type == Type::sawtooth ? saw
            : type == Type::square ? square
            : (sine * sineVolume + saw * sawVolume + square * squareVolume) / 3.0f;
        const auto x = area.getX() + static_cast<float>(i) / static_cast<float>(pointCount)
            * area.getWidth();
        const auto y = area.getCentreY() - value * area.getHeight() * 0.44f;
        if (i == 0)
            waveform.startNewSubPath(x, y);
        else
            waveform.lineTo(x, y);
    }

    graphics.setColour(getGraphColour(type));
    graphics.strokePath(waveform, juce::PathStrokeType(2.0f));
}

void PluckyGraph::drawVolumeCurve(juce::Graphics& graphics,
                                  juce::Rectangle<float> area) const
{
    graphics.setColour(gridColour);
    for (int line = 0; line <= 4; ++line)
    {
        const auto y = area.getY() + area.getHeight() * static_cast<float>(line) / 4.0f;
        graphics.drawHorizontalLine(juce::roundToInt(y), area.getX(), area.getRight());
    }

    constexpr float visibleDuration = 3.0f;
    for (int line = 1; line < 4; ++line)
    {
        const auto x = area.getX()
            + area.getWidth() * static_cast<float>(line) / 4.0f;
        graphics.drawVerticalLine(juce::roundToInt(x), area.getY(), area.getBottom());
    }

    const auto rampEndX = area.getX()
        + area.getWidth()
            * juce::jlimit(0.0f, 1.0f, volumeRampTime / visibleDuration);
    const auto yForVolume = [&area](float volume)
    {
        return area.getBottom() - juce::jlimit(0.0f, 1.0f, volume) * area.getHeight();
    };

    juce::Path curve;
    curve.startNewSubPath(area.getX(), yForVolume(volumeStart));
    curve.lineTo(rampEndX, yForVolume(volumeEnd));
    curve.lineTo(area.getRight(), yForVolume(volumeEnd));

    graphics.setColour(getGraphColour(type));
    graphics.strokePath(curve, juce::PathStrokeType(2.2f));
}

void PluckyGraph::drawEnvelope(juce::Graphics& graphics,
                               juce::Rectangle<float> area) const
{
    graphics.setColour(gridColour);
    for (int line = 0; line <= 4; ++line)
    {
        const auto y = area.getY() + area.getHeight() * static_cast<float>(line) / 4.0f;
        graphics.drawHorizontalLine(juce::roundToInt(y), area.getX(), area.getRight());
    }

    const auto safeAttack = juce::jmax(0.001f, attackTime);
    const auto safeDecay = juce::jmax(0.001f, decayTime);
    const auto safeSustainDecay = juce::jmax(0.03f, sustainDecayTime);
    const auto visibleDuration = safeAttack + safeDecay + safeSustainDecay;
    const auto xForTime = [&area, visibleDuration](float time)
    {
        return area.getX() + area.getWidth() * time / visibleDuration;
    };
    const auto yForLevel = [&area](float level)
    {
        return area.getBottom() - juce::jlimit(0.0f, 1.0f, level) * area.getHeight();
    };

    const auto attackEnd = xForTime(safeAttack);
    const auto decayEnd = xForTime(safeAttack + safeDecay);
    juce::Path envelope;
    envelope.startNewSubPath(area.getX(), yForLevel(0.0f));
    envelope.lineTo(attackEnd, yForLevel(1.0f));
    envelope.lineTo(decayEnd, yForLevel(sustainLevel));

    constexpr int curvePoints = 100;
    for (int i = 1; i <= curvePoints; ++i)
    {
        const auto proportion = static_cast<float>(i) / static_cast<float>(curvePoints);
        const auto curvedLevel = sustainLevel
            * (1.0f - std::pow(proportion, sustainDecayShape));
        envelope.lineTo(xForTime(safeAttack + safeDecay
                                 + proportion * safeSustainDecay),
                        yForLevel(curvedLevel));
    }

    graphics.setColour(envelopeColour);
    graphics.strokePath(envelope, juce::PathStrokeType(2.2f));

    graphics.setColour(juce::Colour(0xff8a97a6));
    graphics.setFont(juce::Font(juce::FontOptions(9.0f)));
    graphics.drawText("A", juce::Rectangle<float>(area.getX(), area.getBottom() - 13.0f, 20.0f, 12.0f)
                          .toNearestInt(), juce::Justification::centredLeft);
    graphics.drawText("D", juce::Rectangle<float>(attackEnd, area.getBottom() - 13.0f, 20.0f, 12.0f)
                          .toNearestInt(), juce::Justification::centredLeft);
    graphics.drawText("S DECAY", juce::Rectangle<float>(decayEnd, area.getBottom() - 13.0f,
                                                         60.0f, 12.0f).toNearestInt(),
                      juce::Justification::centredLeft);
}
