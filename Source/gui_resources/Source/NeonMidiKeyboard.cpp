#include "NeonMidiKeyboard.h"

#include <limits>

NeonMidiKeyboard::NeonMidiKeyboard()
{
    setMouseCursor(juce::MouseCursor::PointingHandCursor);
}

void NeonMidiKeyboard::paint(juce::Graphics& graphics)
{
    const auto bounds = getLocalBounds().toFloat();
    if (bounds.isEmpty())
        return;

    const auto keyWidth = bounds.getWidth() / static_cast<float>(numMidiNotes);

    for (int note = 0; note < numMidiNotes; ++note)
    {
        const auto keyBounds = juce::Rectangle<float>(
            bounds.getX() + static_cast<float>(note) * keyWidth,
            bounds.getY(), keyWidth, bounds.getHeight());
        const auto active = isNoteActive(note);
        const auto baseFill = isAccidental(note) ? accidentalKeyColour : naturalKeyColour;
        const auto fill = active
            ? activeKeyColour
            : (highlightedNotes[static_cast<size_t>(note)]
                ? highlightedKeyColour
                : baseFill);
        const auto outline = active
            ? activeKeyColour.withMultipliedBrightness(1.2f)
            : (highlightedNotes[static_cast<size_t>(note)]
                ? highlightedOutlineColour
                : (isAccidental(note) ? accidentalOutlineColour : naturalOutlineColour));

        graphics.setColour(fill);
        graphics.fillRect(keyBounds);
        graphics.setColour(outline);
        graphics.drawRect(keyBounds, 0.8f);
    }

    graphics.setColour(juce::Colours::black);
    graphics.drawLine(0.5f, 0.0f, 0.5f, bounds.getBottom(), 1.5f);
    graphics.drawLine(bounds.getRight() - 0.5f, 0.0f,
                      bounds.getRight() - 0.5f, bounds.getBottom(), 1.5f);
    graphics.drawLine(0.0f, bounds.getBottom() - 0.5f,
                      bounds.getRight(), bounds.getBottom() - 0.5f, 1.5f);
}

void NeonMidiKeyboard::mouseDown(const juce::MouseEvent& event)
{
    if (! event.mods.isLeftButtonDown())
        return;

    startMouseNote(getNoteForPosition(event.position.x),
                   getVelocityForPosition(event.position.y,
                                          static_cast<float>(getHeight())));
}

void NeonMidiKeyboard::mouseDrag(const juce::MouseEvent& event)
{
    if (mouseNote < 0)
        return;

    const auto note = getNoteForPosition(event.position.x);
    if (note != mouseNote)
        startMouseNote(note, getVelocityForPosition(
            event.position.y, static_cast<float>(getHeight())));
}

void NeonMidiKeyboard::mouseUp(const juce::MouseEvent& event)
{
    juce::ignoreUnused(event);
    stopMouseNote();
}

void NeonMidiKeyboard::handleMidiMessage(const juce::MidiMessage& message)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());

    const auto channelIndex = message.getChannel() - 1;
    if (channelIndex < 0 || channelIndex >= static_cast<int>(midiNoteCounts.size()))
        return;

    if (message.isNoteOn())
    {
        const auto note = message.getNoteNumber();
        auto& count = midiNoteCounts[static_cast<size_t>(channelIndex)]
                                    [static_cast<size_t>(note)];
        if (count < std::numeric_limits<unsigned char>::max())
            ++count;
        repaint();
        return;
    }

    if (message.isNoteOff())
    {
        const auto note = message.getNoteNumber();
        auto& count = midiNoteCounts[static_cast<size_t>(channelIndex)]
                                    [static_cast<size_t>(note)];
        if (count > 0)
            --count;
        repaint();
        return;
    }

    if (message.isController()
        && (message.getControllerNumber() == 120
            || message.getControllerNumber() == 123))
    {
        midiNoteCounts[static_cast<size_t>(channelIndex)].fill(0);
        repaint();
    }
}

void NeonMidiKeyboard::clearMidiNotes()
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    for (auto& channel : midiNoteCounts)
        channel.fill(0);
    repaint();
}

void NeonMidiKeyboard::setActiveNotes(
    const std::array<bool, numMidiNotes>& activeNotes)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    if (externallyActiveNotes == activeNotes)
        return;

    externallyActiveNotes = activeNotes;
    repaint();
}

void NeonMidiKeyboard::setMidiMessageCallback(MidiMessageCallback callback)
{
    midiMessageCallback = std::move(callback);
}

void NeonMidiKeyboard::setOutputChannel(int channel) noexcept
{
    outputChannel = juce::jlimit(1, 16, channel);
}

void NeonMidiKeyboard::setKeyColours(
    juce::Colour naturalKey, juce::Colour accidentalKey,
    juce::Colour activeKey, juce::Colour naturalOutline,
    juce::Colour accidentalOutline) noexcept
{
    naturalKeyColour = naturalKey;
    accidentalKeyColour = accidentalKey;
    activeKeyColour = activeKey;
    naturalOutlineColour = naturalOutline;
    accidentalOutlineColour = accidentalOutline;
    repaint();
}

void NeonMidiKeyboard::setHighlightedKeyColours(
    juce::Colour key, juce::Colour outline) noexcept
{
    highlightedKeyColour = key;
    highlightedOutlineColour = outline;
    repaint();
}

void NeonMidiKeyboard::setHighlightedNotes(
    const std::array<bool, numMidiNotes>& newHighlightedNotes)
{
    jassert(juce::MessageManager::getInstance()->isThisTheMessageThread());
    if (highlightedNotes == newHighlightedNotes)
        return;

    highlightedNotes = newHighlightedNotes;
    repaint();
}

bool NeonMidiKeyboard::isAccidental(int noteNumber) noexcept
{
    switch (noteNumber % 12)
    {
        case 1:
        case 3:
        case 6:
        case 8:
        case 10:
            return true;
        default:
            return false;
    }
}

int NeonMidiKeyboard::getVelocityForPosition(float y, float height) noexcept
{
    if (height <= 0.0f)
        return 20;

    const auto verticalProportion = juce::jlimit(
        0.0f, 1.0f, y / juce::jmax(1.0f, height - 1.0f));
    return 20 + juce::roundToInt(verticalProportion * 107.0f);
}

int NeonMidiKeyboard::getNoteForPosition(float x) const noexcept
{
    const auto proportion = x / static_cast<float>(juce::jmax(1, getWidth()));
    return juce::jlimit(0, numMidiNotes - 1,
                        static_cast<int>(proportion * numMidiNotes));
}

bool NeonMidiKeyboard::isNoteActive(int noteNumber) const noexcept
{
    if (noteNumber == mouseNote || externallyActiveNotes[static_cast<size_t>(noteNumber)])
        return true;

    for (const auto& channel : midiNoteCounts)
        if (channel[static_cast<size_t>(noteNumber)] > 0)
            return true;

    return false;
}

void NeonMidiKeyboard::startMouseNote(int noteNumber, int velocity)
{
    if (noteNumber == mouseNote)
        return;

    stopMouseNote();
    mouseNote = noteNumber;
    sendMidiMessage(juce::MidiMessage::noteOn(
        outputChannel, mouseNote, static_cast<juce::uint8>(velocity)));
    repaint();
}

void NeonMidiKeyboard::stopMouseNote()
{
    if (mouseNote < 0)
        return;

    const auto note = mouseNote;
    mouseNote = -1;
    sendMidiMessage(juce::MidiMessage::noteOff(outputChannel, note));
    repaint();
}

void NeonMidiKeyboard::sendMidiMessage(const juce::MidiMessage& message)
{
    if (midiMessageCallback != nullptr)
        midiMessageCallback(message);
}
