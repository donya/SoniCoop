#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr double twoPi = juce::MathConstants<double>::twoPi;
    // A conservative per-voice level leaves headroom when notes are layered.
    constexpr float voiceGain = 0.2f;
}

InstrumentTemplateAudioProcessor::InstrumentTemplateAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    // This is a MIDI instrument, so it has an output bus but no audio input.
    : AudioProcessor(BusesProperties()
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
#else
    :
#endif
      parameters(*this, nullptr, "Parameters", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout
InstrumentTemplateAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    // Parameter IDs are saved in plug-in state and referenced by the editor's
    // SliderAttachments. Change them only with a state-compatibility plan.
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "attack", "Attack",
        juce::NormalisableRange<float>(0.001f, 2.0f, 0.001f), 0.01f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "release", "Release",
        juce::NormalisableRange<float>(0.001f, 5.0f, 0.001f), 0.3f));
    return layout;
}

void InstrumentTemplateAudioProcessor::prepareToPlay(double sampleRate,
                                                      int samplesPerBlock)
{
    juce::ignoreUnused(samplesPerBlock);
    currentSampleRate = sampleRate;
    // A host may stop and restart playback; do not carry old oscillator or
    // envelope state into a new run.
    for (auto& voice : voices)
        voice = Voice {};
}

void InstrumentTemplateAudioProcessor::releaseResources()
{
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool InstrumentTemplateAudioProcessor::isBusesLayoutSupported(
    const BusesLayout& layouts) const
{
    // The same mono signal is copied to every output channel, and stereo is
    // the normal host configuration. Other layouts are intentionally refused.
    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono()
        || output == juce::AudioChannelSet::stereo();
}
#endif

void InstrumentTemplateAudioProcessor::processBlock(
    juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    // This is a synth: its output is generated from MIDI rather than from an
    // input signal, so begin with a silent output block.
    buffer.clear();

    // Start the release from the current level. This is important if the key
    // is released during attack; restarting release at full level would jump.
    const auto startRelease = [this](Voice& voice, float releaseSeconds)
    {
        if (voice.stage == EnvelopeStage::idle)
            return;

        voice.held = false;
        voice.envelopeStart = voice.envelope;
        voice.envelopeLength = juce::jmax(
            1, juce::roundToInt(releaseSeconds * currentSampleRate));
        voice.envelopePosition = 0;
        voice.stage = EnvelopeStage::release;
    };

    // MIDI messages are handled between rendering spans below. Keeping this
    // logic separate makes it clear where each event changes voice state.
    const auto handleMidi = [this, &startRelease](const juce::MidiMessage& message)
    {
        const auto channel = message.getChannel();
        if (message.isNoteOn() && message.getFloatVelocity() > 0.0f)
        {
            auto* target = static_cast<Voice*>(nullptr);

            // Reuse a fully idle slot first. A release tail is not idle: it
            // must keep sounding when a same-pitch note is retriggered.
            for (auto& voice : voices)
                if (voice.stage == EnvelopeStage::idle)
                {
                    target = &voice;
                    break;
                }

            // If all slots are occupied, discard the oldest quieting tail
            // before interrupting a key that is still held.
            if (target == nullptr)
                for (auto& voice : voices)
                    if (voice.stage == EnvelopeStage::release
                        && (target == nullptr || voice.age < target->age))
                        target = &voice;

            if (target == nullptr)
                target = &*std::min_element(
                    voices.begin(), voices.end(),
                    [](const Voice& left, const Voice& right)
                    {
                        return left.age < right.age;
                    });

            // More held notes than the fixed polyphony can represent, so
            // steal the oldest remaining voice as a bounded fallback.);

            const auto attackSeconds =
                parameters.getRawParameterValue("attack")->load();
            *target = Voice {};

            // MIDI note numbers use equal temperament with A4 = 440 Hz.
            target->frequency =
                juce::MidiMessage::getMidiNoteInHertz(message.getNoteNumber());
            target->velocity = message.getFloatVelocity();
            target->note = message.getNoteNumber();
            target->channel = channel;
            target->held = true;
            target->stage = EnvelopeStage::attack;
            target->envelopeLength = juce::jmax(
                1, juce::roundToInt(attackSeconds * currentSampleRate));
            target->age = ++nextVoiceAge;
        }
        else if (message.isNoteOff()
                 || (message.isNoteOn() && message.getFloatVelocity() <= 0.0f))
        {
            Voice* target = nullptr;

            // Some devices send repeated note-ons for one pitch before either
            // note-off. Pair this note-off with the oldest still-held match.
            for (auto& voice : voices)
                if (voice.held && voice.note == message.getNoteNumber()
                    && voice.channel == channel
                    && (target == nullptr || voice.age < target->age))
                    target = &voice;

            if (target != nullptr)
                startRelease(*target,
                    parameters.getRawParameterValue("release")->load());
        }
        else if (message.isAllNotesOff() || message.isAllSoundOff())
        {
            // MIDI channel-mode messages apply only to their own channel.
            // All Notes Off honors release; All Sound Off stops immediately.
            for (auto& voice : voices)
                if (voice.channel == channel && voice.stage != EnvelopeStage::idle)
                {
                    if (message.isAllSoundOff())
                        voice = Voice {};
                    else
                        startRelease(voice,
                            parameters.getRawParameterValue("release")->load());
                }
        }
    };

    const auto renderTo = [this, &buffer](int startSample, int endSample)
    {
        // Render one sample at a time so MIDI event positions can split the
        // block exactly at note-on/note-off timestamps.
        for (auto sample = startSample; sample < endSample; ++sample)
        {
            float voiceSum = 0.0f;
            int activeVoices = 0;
            for (auto& voice : voices)
            {
                if (voice.stage == EnvelopeStage::idle)
                    continue;

                if (voice.stage == EnvelopeStage::attack)
                {
                    // A linear ramp is simple to understand: progress divided
                    // by segment length moves the envelope from 0 to 1.
                    ++voice.envelopePosition;
                    voice.envelope = juce::jmin(
                        1.0f, static_cast<float>(voice.envelopePosition)
                            / static_cast<float>(voice.envelopeLength));
                    if (voice.envelopePosition >= voice.envelopeLength)
                    {
                        voice.envelope = 1.0f;
                        voice.stage = EnvelopeStage::sustain;
                    }
                }
                else if (voice.stage == EnvelopeStage::release)
                {
                    // Scale the level captured at note-off down to zero. This
                    // also gives a smooth release when note-off interrupts A.
                    ++voice.envelopePosition;
                    const auto proportion = juce::jmin(
                        1.0f, static_cast<float>(voice.envelopePosition)
                            / static_cast<float>(voice.envelopeLength));
                    voice.envelope = voice.envelopeStart * (1.0f - proportion);
                    if (voice.envelopePosition >= voice.envelopeLength)
                    {
                        voice = Voice {};
                        continue;
                    }
                }

                voiceSum += static_cast<float>(std::sin(voice.phase))
                    * voice.envelope * voice.velocity;
                ++activeVoices;
                voice.phase += twoPi * voice.frequency / currentSampleRate;
                if (voice.phase >= twoPi)
                    voice.phase -= twoPi * std::floor(voice.phase / twoPi);
            }

            // Mild square-root normalization helps chords stay controlled
            // without making each additional voice reduce level linearly.
            const auto output = voiceSum * voiceGain
                / std::sqrt(static_cast<float>(juce::jmax(1, activeVoices)));

            // This template is intentionally mono at the synthesis stage;
            // duplicate it to every supported output channel.
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                buffer.setSample(channel, sample, output);
        }
    };

    // Render up to each MIDI event, apply it, then continue. MIDI offsets are
    // sample positions within this block, not elapsed seconds.
    auto samplePosition = 0;
    for (const auto metadata : midiMessages)
    {
        const auto eventPosition = juce::jlimit(
            samplePosition, buffer.getNumSamples(), metadata.samplePosition);
        renderTo(samplePosition, eventPosition);
        samplePosition = eventPosition;
        handleMidi(metadata.getMessage());
    }
    renderTo(samplePosition, buffer.getNumSamples());
}

juce::AudioProcessorEditor* InstrumentTemplateAudioProcessor::createEditor()
{
    return new InstrumentTemplateAudioProcessorEditor(*this);
}

bool InstrumentTemplateAudioProcessor::hasEditor() const
{
    return true;
}

const juce::String InstrumentTemplateAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool InstrumentTemplateAudioProcessor::acceptsMidi() const
{
    return true;
}

bool InstrumentTemplateAudioProcessor::producesMidi() const
{
    return false;
}

bool InstrumentTemplateAudioProcessor::isMidiEffect() const
{
    return false;
}

double InstrumentTemplateAudioProcessor::getTailLengthSeconds() const
{
    return parameters.getRawParameterValue("release")->load();
}

int InstrumentTemplateAudioProcessor::getNumPrograms()
{
    return 1;
}

int InstrumentTemplateAudioProcessor::getCurrentProgram()
{
    return 0;
}

void InstrumentTemplateAudioProcessor::setCurrentProgram(int index)
{
    juce::ignoreUnused(index);
}

const juce::String InstrumentTemplateAudioProcessor::getProgramName(int index)
{
    juce::ignoreUnused(index);
    return {};
}

void InstrumentTemplateAudioProcessor::changeProgramName(
    int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void InstrumentTemplateAudioProcessor::getStateInformation(
    juce::MemoryBlock& destination)
{
    // APVTS creates an XML snapshot containing parameter values; JUCE's helper
    // wraps that XML in the binary format expected by AudioProcessor hosts.
    if (const auto state = parameters.copyState().createXml())
        copyXmlToBinary(*state, destination);
}

void InstrumentTemplateAudioProcessor::setStateInformation(
    const void* data, int sizeInBytes)
{
    // Check the root tag before replacing state so unrelated/corrupt host data
    // cannot be interpreted as this plug-in's parameter tree.
    if (const auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(parameters.state.getType()))
            parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new InstrumentTemplateAudioProcessor();
}
