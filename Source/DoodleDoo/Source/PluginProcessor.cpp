#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace
{
    constexpr double minimumRetriggerGlideMilliseconds = 5.0;
    constexpr double vibratoRateHz = 5.0;

    constexpr float pi = 3.14159265358979323846f;

    float readSource(const DoodleDooAudioProcessor::WaveformSource& source, double phase)
    {
        phase -= std::floor(phase);
        const double position = phase * source.size();
        const int index = static_cast<int>(position);
        const int nextIndex = (index + 1) % static_cast<int>(source.size());
        const float proportion = static_cast<float>(position - index);
        return source[static_cast<size_t>(index)] * (1.0f - proportion)
            + source[static_cast<size_t>(nextIndex)] * proportion;
    }

    juce::String encodeWaveform(const DoodleDooAudioProcessor::WaveformSource& source)
    {
        juce::String encoded;
        for (size_t i = 0; i < source.size(); ++i)
        {
            if (i != 0)
                encoded += ",";
            encoded += juce::String(juce::roundToInt(
                juce::jlimit(-1.0f, 1.0f, source[i]) * 32767.0f));
        }
        return encoded;
    }

    bool decodeWaveform(const juce::String& encoded,
                       DoodleDooAudioProcessor::WaveformSource& source)
    {
        const auto values = juce::StringArray::fromTokens(encoded, ",", {});
        if (values.size() != static_cast<int>(source.size()))
            return false;

        for (int i = 0; i < values.size(); ++i)
        {
            int value = 0;
            if (! values[i].getIntValue())
            {
                const auto text = values[i].trim();
                if (text.isEmpty() || text != "0")
                    return false;
            }
            value = values[i].getIntValue();
            source[static_cast<size_t>(i)] = juce::jlimit(-1.0f, 1.0f, value / 32767.0f);
        }
        return true;
    }

    juce::String encodeWaveformTrace(
        const DoodleDooAudioProcessor::WaveformTrace& trace)
    {
        juce::String encoded;
        for (size_t i = 0; i < trace.size(); ++i)
        {
            if (i != 0)
                encoded += ",";
            encoded += juce::String(juce::roundToInt(trace[i].x * 1000000.0f));
            encoded += ":";
            encoded += juce::String(juce::roundToInt(trace[i].y * 1000000.0f));
        }
        return encoded;
    }

    bool decodeWaveformTrace(const juce::String& encoded,
                             DoodleDooAudioProcessor::WaveformTrace& trace)
    {
        trace.clear();
        if (encoded.isEmpty())
            return true;

        constexpr int maxTracePoints = 4096;
        const auto points = juce::StringArray::fromTokens(encoded, ",", {});
        if (points.size() > maxTracePoints)
            return false;

        trace.reserve(static_cast<size_t>(points.size()));
        for (const auto& point : points)
        {
            const auto coordinates = juce::StringArray::fromTokens(point, ":", {});
            if (coordinates.size() != 2)
                return false;

            const int phase = coordinates[0].getIntValue();
            const int amplitude = coordinates[1].getIntValue();
            if (phase < 0 || phase > 1000000 || amplitude < -1000000 || amplitude > 1000000)
                return false;

            trace.emplace_back(phase / 1000000.0f, amplitude / 1000000.0f);
        }
        return true;
    }
}

DoodleDooAudioProcessor::DoodleDooAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor(BusesProperties()
#if ! JucePlugin_IsMidiEffect
#if ! JucePlugin_IsSynth
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
#endif
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)
#endif
    )
#endif
    , parameters(*this, nullptr, "Parameters", createParameterLayout())
{
    setWaveform(makeDefaultWaveform(), {}, 16);
    keyboardMidiCollector.reset(currentSampleRate);
    keyboardMidiCollector.ensureStorageAllocated(8192);
    parameters.addParameterListener("splineDetail", this);
}

DoodleDooAudioProcessor::~DoodleDooAudioProcessor()
{
    parameters.removeParameterListener("splineDetail", this);
    cancelPendingUpdate();
}

juce::AudioProcessorValueTreeState::ParameterLayout
DoodleDooAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "attack", "Attack", juce::NormalisableRange<float>(0.001f, 5.0f, 0.001f), 0.05f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "decay", "Decay", juce::NormalisableRange<float>(0.001f, 5.0f, 0.001f), 0.1f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sustain", "Sustain", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.8f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "release", "Release", juce::NormalisableRange<float>(0.001f, 10.0f, 0.001f), 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "fineTune", "Fine Tune",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "pitchRandomization", "Pitch Randomization",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "glideTime", "PolyGlide",
        juce::NormalisableRange<float>(0.0f, 2000.0f, 1.0f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "bendDepth", "Bend Depth",
        juce::NormalisableRange<float>(1.0f, 12.0f, 0.1f), 2.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "modDepth", "Mod Depth",
        juce::NormalisableRange<float>(0.0f, 2.0f, 0.01f), 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "subOctaveLevel", "Subharmonic One Octave",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 35.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "subTwoOctavesLevel", "Subharmonic Two Octaves",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 15.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "subOctavePhase", "Subharmonic One Octave Phase",
        juce::NormalisableRange<float>(0.0f, 360.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "subTwoOctavesPhase", "Subharmonic Two Octaves Phase",
        juce::NormalisableRange<float>(0.0f, 360.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        "monoMode", "Mono Mode", true));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        "mpeMode", "MPE Mode", false));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        "aftertouchToModWheel", "Aftertouch to Mod Wheel", false));
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "splineDetail", "Spline Detail", 4, 64, 16));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "bitcrushDepth", "Bitcrush Bit Depth",
        juce::NormalisableRange<float>(1.0f, 16.0f, 1.0f), 16.0f));
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "bitcrushRate", "Bitcrush Rate", 1, 64, 1));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "bitcrushMix", "Bitcrush Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "fuzzDrive", "Fuzz Drive",
        juce::NormalisableRange<float>(0.0f, 36.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "fuzzBias", "Fuzz Bias",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "fuzzMix", "Fuzz Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "chorusRate", "Chorus Rate",
        juce::NormalisableRange<float>(0.1f, 5.0f, 0.01f), 0.8f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "chorusDepth", "Chorus Depth",
        juce::NormalisableRange<float>(0.0f, 10.0f, 0.1f), 5.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "chorusDetune", "Chorus Detune",
        juce::NormalisableRange<float>(-50.0f, 50.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "chorusMix", "Chorus Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        "chorusBeforeEffects", "Chorus Before Other Effects", false));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "masterVolume", "Master Volume",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 75.0f));
    return layout;
}

DoodleDooAudioProcessor::WaveformSource DoodleDooAudioProcessor::makeDefaultWaveform()
{
    WaveformSource source {};
    for (size_t i = 0; i < source.size(); ++i)
        source[i] = std::sin(2.0f * pi * static_cast<float>(i) / source.size());
    return source;
}

const juce::String DoodleDooAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool DoodleDooAudioProcessor::acceptsMidi() const
{
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}

bool DoodleDooAudioProcessor::producesMidi() const
{
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}

bool DoodleDooAudioProcessor::isMidiEffect() const
{
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

double DoodleDooAudioProcessor::getTailLengthSeconds() const
{
    return 10.1;
}

int DoodleDooAudioProcessor::getNumPrograms()
{
    return 1;
}

int DoodleDooAudioProcessor::getCurrentProgram()
{
    return 0;
}

void DoodleDooAudioProcessor::setCurrentProgram(int index)
{
    juce::ignoreUnused(index);
}

const juce::String DoodleDooAudioProcessor::getProgramName(int index)
{
    juce::ignoreUnused(index);
    return {};
}

void DoodleDooAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void DoodleDooAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    masterGain.reset(sampleRate, 0.05);
    masterGain.setCurrentAndTargetValue(
        parameters.getRawParameterValue("masterVolume")->load() / 100.0f);
    voiceMixGain.reset(sampleRate, 0.05);
    voiceMixGain.setCurrentAndTargetValue(1.0f);
    peakActiveVoiceCount = 0;
    juce::ADSR::Parameters envelopeParameters;
    envelopeParameters.attack = parameters.getRawParameterValue("attack")->load();
    envelopeParameters.decay = parameters.getRawParameterValue("decay")->load();
    envelopeParameters.sustain = parameters.getRawParameterValue("sustain")->load();
    envelopeParameters.release = parameters.getRawParameterValue("release")->load();
    for (auto& voice : voices)
    {
        voice = Voice {};
        voice.envelope.setSampleRate(currentSampleRate);
        voice.envelope.setParameters(envelopeParameters);
    }
    heldNotes = {};
    pitchBendValues.fill(0.0f);
    modWheelValues.fill(0.0f);
    channelAftertouchValues.fill(0.0f);
    for (auto& channel : polyAftertouchValues)
        channel.fill(0.0f);
    nextNoteOrder = 0;
    currentMonoMode = parameters.getRawParameterValue("monoMode")->load() > 0.5f
        && parameters.getRawParameterValue("mpeMode")->load() <= 0.5f;
    for (auto& channel : midiNoteCounts)
        for (auto& noteCount : channel)
            noteCount.store(0, std::memory_order_relaxed);
    keyboardMidiCollector.reset(sampleRate);
    keyboardMidiCollector.ensureStorageAllocated(8192);
    bitcrushing.prepare(sampleRate, samplesPerBlock, getTotalNumOutputChannels());
    fuzz.prepare(sampleRate, samplesPerBlock, getTotalNumOutputChannels());
    chorus.prepare(sampleRate, samplesPerBlock, getTotalNumOutputChannels());
}

void DoodleDooAudioProcessor::releaseResources()
{
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool DoodleDooAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused(layouts);
    return true;
#else
    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo();
#endif
}
#endif

void DoodleDooAudioProcessor::stopAllNotes() noexcept
{
    allNotesOffRequested.store(true, std::memory_order_release);
}

bool DoodleDooAudioProcessor::consumeMidiActivity() noexcept
{
    return midiActivityRequested.exchange(false, std::memory_order_acq_rel);
}

void DoodleDooAudioProcessor::enqueueKeyboardMidiMessage(
    const juce::MidiMessage& message)
{
    auto timedMessage = message;
    timedMessage.setTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001);
    keyboardMidiCollector.addMessageToQueue(timedMessage);
}

std::array<bool, 128> DoodleDooAudioProcessor::getActiveMidiNotes() const noexcept
{
    std::array<bool, 128> activeNotes {};
    for (size_t note = 0; note < activeNotes.size(); ++note)
    {
        for (const auto& channel : midiNoteCounts)
        {
            if (channel[note].load(std::memory_order_relaxed) > 0)
            {
                activeNotes[note] = true;
                break;
            }
        }
    }
    return activeNotes;
}

void DoodleDooAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                            juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    if (buffer.getNumSamples() > 0)
        keyboardMidiCollector.removeNextBlockOfMessages(midiMessages, buffer.getNumSamples());

    juce::ADSR::Parameters envelopeParameters;
    envelopeParameters.attack = parameters.getRawParameterValue("attack")->load();
    envelopeParameters.decay = parameters.getRawParameterValue("decay")->load();
    envelopeParameters.sustain = parameters.getRawParameterValue("sustain")->load();
    envelopeParameters.release = parameters.getRawParameterValue("release")->load();
    const double fineTuneCents = parameters.getRawParameterValue("fineTune")->load();
    const double maxRandomCents = parameters.getRawParameterValue("pitchRandomization")->load();
    const double glideMilliseconds = parameters.getRawParameterValue("glideTime")->load();
    const double bendDepthSemitones = parameters.getRawParameterValue("bendDepth")->load();
    const double modDepthSemitones = parameters.getRawParameterValue("modDepth")->load();
    const float subOctaveLevel =
        parameters.getRawParameterValue("subOctaveLevel")->load() / 100.0f;
    const float subTwoOctavesLevel =
        parameters.getRawParameterValue("subTwoOctavesLevel")->load() / 100.0f;
    const double subOctaveStartPhase =
        parameters.getRawParameterValue("subOctavePhase")->load() / 360.0;
    const double subTwoOctavesStartPhase =
        parameters.getRawParameterValue("subTwoOctavesPhase")->load() / 360.0;
    const float subharmonicMixGain =
        1.0f / (1.0f + subOctaveLevel + subTwoOctavesLevel);

    const auto frequencyForNote = [this, fineTuneCents, maxRandomCents](int note)
    {
        const double randomCents = (2.0 * random.nextFloat() - 1.0) * maxRandomCents;
        return juce::MidiMessage::getMidiNoteInHertz(note)
            * std::pow(2.0, (fineTuneCents + randomCents) / 1200.0);
    };

    const auto resetVoices = [this]
    {
        for (auto& voice : voices)
        {
            voice.envelope.reset();
            voice.phase = 0.0;
            voice.subOctavePhase = 0.0;
            voice.subTwoOctavesPhase = 0.0;
            voice.frequency = 0.0;
            voice.targetFrequency = 0.0;
            voice.vibratoPhase = 0.0;
            voice.glideSamplesRemaining = 0;
            voice.held = false;
            voice.note = -1;
        }
    };

    if (allNotesOffRequested.exchange(false, std::memory_order_acq_rel))
    {
        for (auto& heldNote : heldNotes)
            heldNote.active = false;
        for (auto& channel : midiNoteCounts)
            for (auto& noteCount : channel)
                noteCount.store(0, std::memory_order_relaxed);
        resetVoices();
    }

    const auto findMostRecentHeldNote = [this]() -> HeldNote*
    {
        HeldNote* newest = nullptr;
        for (auto& heldNote : heldNotes)
            if (heldNote.active && (newest == nullptr || heldNote.order > newest->order))
                newest = &heldNote;
        return newest;
    };

    const auto allocateVoice = [this]() -> Voice*
    {
        for (auto& voice : voices)
            if (! voice.envelope.isActive())
                return &voice;

        return &*std::min_element(voices.begin(), voices.end(),
            [](const Voice& a, const Voice& b) { return a.age < b.age; });
    };

    const auto findMostRecentHeldVoice = [this]() -> Voice*
    {
        Voice* newest = nullptr;
        for (auto& voice : voices)
            if (voice.held && voice.envelope.isActive()
                && (newest == nullptr || voice.age > newest->age))
                newest = &voice;
        return newest;
    };

    const auto startVoice = [this, &envelopeParameters,
                             subOctaveStartPhase, subTwoOctavesStartPhase](
                                Voice& voice, const HeldNote& note,
                                double glideTimeMilliseconds, bool retriggerEnvelope)
    {
        const bool preserveOscillatorPhase =
            voice.envelope.isActive() && voice.frequency > 0.0;
        const bool canGlide = glideTimeMilliseconds > 0.0 && voice.frequency > 0.0;
        voice.note = note.note;
        voice.channel = note.channel;
        voice.age = note.order;
        voice.held = true;
        voice.velocity = note.velocity;
        if (! preserveOscillatorPhase)
        {
            voice.phase = 0.0;
            voice.subOctavePhase = subOctaveStartPhase;
            voice.subTwoOctavesPhase = subTwoOctavesStartPhase;
            voice.vibratoPhase = 0.0;
        }
        voice.targetFrequency = note.frequency;

        if (canGlide)
        {
            voice.glideSamplesRemaining = juce::jmax(
                1, juce::roundToInt(
                    currentSampleRate * glideTimeMilliseconds / 1000.0));
            voice.glideRatio = std::pow(voice.targetFrequency / voice.frequency,
                                        1.0 / voice.glideSamplesRemaining);
        }
        else
        {
            voice.frequency = note.frequency;
            voice.glideSamplesRemaining = 0;
        }

        const auto& currentParameters = voice.envelope.getParameters();
        const bool parametersChanged = currentParameters.attack != envelopeParameters.attack
            || currentParameters.decay != envelopeParameters.decay
            || currentParameters.sustain != envelopeParameters.sustain
            || currentParameters.release != envelopeParameters.release;
        if (parametersChanged)
        {
            if (voice.envelope.isActive())
                voice.envelope.reset();
            voice.envelope.setParameters(envelopeParameters);
        }
        if (retriggerEnvelope)
            voice.envelope.noteOn();
    };

    const bool mpeMode = parameters.getRawParameterValue("mpeMode")->load() > 0.5f;
    const bool aftertouchToModWheel =
        parameters.getRawParameterValue("aftertouchToModWheel")->load() > 0.5f;
    const bool monoMode = ! mpeMode
        && parameters.getRawParameterValue("monoMode")->load() > 0.5f;
    if (monoMode != currentMonoMode)
    {
        resetVoices();
        currentMonoMode = monoMode;

        if (monoMode)
        {
            if (auto* newest = findMostRecentHeldNote())
                startVoice(voices.front(), *newest, 0.0, true);
        }
        else
        {
            for (const auto& heldNote : heldNotes)
                if (heldNote.active)
                    startVoice(*allocateVoice(), heldNote, 0.0, true);
        }
    }

    const auto handleNoteOff = [this, monoMode, glideMilliseconds,
                                &findMostRecentHeldNote, &startVoice](
                                   int note, int channel)
    {
        HeldNote* released = nullptr;
        for (auto& heldNote : heldNotes)
            if (heldNote.active && heldNote.note == note && heldNote.channel == channel
                && (released == nullptr || heldNote.order > released->order))
                released = &heldNote;

        const auto releasedOrder = released != nullptr ? released->order : 0;
        if (released != nullptr)
            released->active = false;

        if (monoMode)
        {
            if (releasedOrder != 0 && voices.front().age == releasedOrder)
            {
                if (auto* newest = findMostRecentHeldNote())
                    startVoice(voices.front(), *newest, glideMilliseconds, false);
                else
                {
                    voices.front().held = false;
                    voices.front().envelope.noteOff();
                }
            }
        }
        else
        {
            for (auto& voice : voices)
                if (voice.held && voice.age == releasedOrder)
                {
                    voice.held = false;
                    voice.envelope.noteOff();
                    break;
                }
        }
    };

    const auto handleMessage = [this, monoMode, glideMilliseconds, &startVoice, &frequencyForNote,
                                &findMostRecentHeldNote, &findMostRecentHeldVoice,
                                &allocateVoice, &handleNoteOff](
                                   const juce::MidiMessage& message)
    {
        mpeZoneLayout.processNextMidiEvent(message);

        if (message.isNoteOn() && message.getFloatVelocity() > 0.0f)
        {
            const auto channelIndex = static_cast<size_t>(
                juce::jlimit(0, 15, message.getChannel() - 1));
            const auto noteIndex = static_cast<size_t>(
                juce::jlimit(0, 127, message.getNoteNumber()));
            polyAftertouchValues[channelIndex][noteIndex] = 0.0f;

            Voice* matchingVoice = nullptr;
            if (! monoMode)
                for (auto& voice : voices)
                    if (voice.envelope.isActive()
                        && voice.note == message.getNoteNumber()
                        && voice.channel == message.getChannel()
                        && (matchingVoice == nullptr || voice.age > matchingVoice->age))
                        matchingVoice = &voice;

            const auto* mostRecentHeldVoice = monoMode ? nullptr : findMostRecentHeldVoice();
            const auto glideStartFrequency = mostRecentHeldVoice != nullptr
                ? mostRecentHeldVoice->frequency : 0.0;

            for (auto& heldNote : heldNotes)
                if (heldNote.active && heldNote.note == message.getNoteNumber()
                    && heldNote.channel == message.getChannel())
                    heldNote.active = false;

            auto freeNote = std::find_if(heldNotes.begin(), heldNotes.end(),
                [](const HeldNote& item) { return ! item.active; });
            if (freeNote == heldNotes.end())
                freeNote = std::min_element(heldNotes.begin(), heldNotes.end(),
                    [](const HeldNote& a, const HeldNote& b) { return a.order < b.order; });

            const bool hadHeldNotes = findMostRecentHeldNote() != nullptr;
            const bool continuingRelease = ! hadHeldNotes
                && voices.front().envelope.isActive() && ! voices.front().held;
            *freeNote = { frequencyForNote(message.getNoteNumber()),
                          message.getFloatVelocity(), message.getNoteNumber(),
                          message.getChannel(), true, ++nextNoteOrder };

            if (monoMode)
            {
                const auto glideTime = hadHeldNotes
                    ? glideMilliseconds
                    : continuingRelease && glideMilliseconds > 0.0
                        ? juce::jmin(glideMilliseconds, minimumRetriggerGlideMilliseconds)
                        : 0.0;
                startVoice(voices.front(), *freeNote, glideTime, true);
            }
            else if (matchingVoice != nullptr)
                startVoice(*matchingVoice, *freeNote, 0.0, true);
            else
            {
                auto* voice = allocateVoice();
                const auto glideTime = glideStartFrequency > 0.0
                    ? glideMilliseconds : 0.0;
                if (glideTime > 0.0)
                    voice->frequency = glideStartFrequency;
                startVoice(*voice, *freeNote, glideTime, true);
            }
        }
        else if (message.isNoteOff()
                 || (message.isNoteOn() && message.getFloatVelocity() <= 0.0f))
        {
            handleNoteOff(message.getNoteNumber(), message.getChannel());
        }
        else if (message.isAllNotesOff())
        {
            for (auto& heldNote : heldNotes)
                heldNote.active = false;
            for (auto& voice : voices)
            {
                voice.held = false;
                voice.envelope.noteOff();
            }
        }
        else if (message.isAllSoundOff())
        {
            for (auto& heldNote : heldNotes)
                heldNote.active = false;
            for (auto& voice : voices)
            {
                voice.held = false;
                voice.envelope.reset();
            }
        }
        else if (message.isPitchWheel())
        {
            const auto channelIndex = static_cast<size_t>(
                juce::jlimit(0, 15, message.getChannel() - 1));
            const auto wheelValue = message.getPitchWheelValue();
            pitchBendValues[channelIndex] = wheelValue < 8192
                ? (wheelValue - 8192) / 8192.0f
                : (wheelValue - 8192) / 8191.0f;
        }
        else if (message.isController() && message.getControllerNumber() == 1)
        {
            const auto channelIndex = static_cast<size_t>(
                juce::jlimit(0, 15, message.getChannel() - 1));
            modWheelValues[channelIndex] = message.getControllerValue() / 127.0f;
        }
        else if (message.isAftertouch())
        {
            const auto channelIndex = static_cast<size_t>(
                juce::jlimit(0, 15, message.getChannel() - 1));
            const auto noteIndex = static_cast<size_t>(
                juce::jlimit(0, 127, message.getNoteNumber()));
            polyAftertouchValues[channelIndex][noteIndex] =
                message.getAfterTouchValue() / 127.0f;
        }
        else if (message.isChannelPressure())
        {
            const auto channelIndex = static_cast<size_t>(
                juce::jlimit(0, 15, message.getChannel() - 1));
            channelAftertouchValues[channelIndex] =
                message.getChannelPressureValue() / 127.0f;
        }
    };

    masterGain.setTargetValue(
        parameters.getRawParameterValue("masterVolume")->load() / 100.0f);
    const double piValue = juce::MathConstants<double>::pi;
    const auto renderRange = [this, &buffer, subOctaveLevel, subTwoOctavesLevel,
                              subharmonicMixGain, bendDepthSemitones,
                              modDepthSemitones, mpeMode, aftertouchToModWheel, piValue](
                                 int firstSample, int endSample)
    {
        const auto lowerMpeZone = mpeZoneLayout.getLowerZone();
        const auto upperMpeZone = mpeZoneLayout.getUpperZone();
        const auto hasConfiguredMpeZones = mpeZoneLayout.isActive();

        for (int sample = firstSample; sample < endSample; ++sample)
        {
            float mixedSample = 0.0f;
            int activeVoiceCount = 0;
            for (auto& voice : voices)
            {
                if (! voice.envelope.isActive())
                    continue;

                ++activeVoiceCount;
                if (voice.glideSamplesRemaining > 0)
                {
                    voice.frequency *= voice.glideRatio;
                    if (--voice.glideSamplesRemaining == 0)
                        voice.frequency = voice.targetFrequency;
                }

                const auto channelIndex = static_cast<size_t>(
                    juce::jlimit(0, 15, voice.channel - 1));
                auto pitchBendSemitones = pitchBendValues[channelIndex]
                    * bendDepthSemitones;
                auto modWheel = modWheelValues[channelIndex];
                auto aftertouch = channelAftertouchValues[channelIndex];
                if (voice.note >= 0 && voice.note < 128)
                    aftertouch = juce::jmax(
                        aftertouch,
                        polyAftertouchValues[channelIndex][static_cast<size_t>(voice.note)]);

                if (mpeMode)
                {
                    const auto isDefaultLowerMember = ! hasConfiguredMpeZones
                        && voice.channel >= 2 && voice.channel <= 16;
                    const juce::MPEZone* memberZone = nullptr;

                    if (lowerMpeZone.isUsingChannelAsMemberChannel(voice.channel))
                        memberZone = &lowerMpeZone;
                    else if (upperMpeZone.isUsingChannelAsMemberChannel(voice.channel))
                        memberZone = &upperMpeZone;

                    if (memberZone != nullptr || isDefaultLowerMember)
                    {
                        const auto masterChannel = memberZone != nullptr
                            ? memberZone->getMasterChannel() : 1;
                        const auto masterIndex = static_cast<size_t>(masterChannel - 1);
                        const auto perNoteRange = memberZone != nullptr
                            ? static_cast<double>(memberZone->perNotePitchbendRange)
                            : bendDepthSemitones;
                        const auto masterRange = memberZone != nullptr
                            ? static_cast<double>(memberZone->masterPitchbendRange)
                            : 2.0;
                        pitchBendSemitones =
                            pitchBendValues[channelIndex] * perNoteRange
                            + pitchBendValues[masterIndex] * masterRange;
                        modWheel = juce::jmax(modWheel, modWheelValues[masterIndex]);
                        aftertouch = juce::jmax(
                            aftertouch, channelAftertouchValues[masterIndex]);
                    }
                }

                if (aftertouchToModWheel)
                    modWheel = juce::jmax(modWheel, aftertouch);

                const auto vibratoSemitones = std::sin(voice.vibratoPhase)
                    * modDepthSemitones * modWheel;
                const auto pitchSemitones = pitchBendSemitones + vibratoSemitones;
                const auto tunedFrequency = voice.frequency
                    * std::pow(2.0, pitchSemitones / 12.0);
                voice.vibratoPhase += 2.0 * piValue * vibratoRateHz / currentSampleRate;
                if (voice.vibratoPhase >= 2.0 * piValue)
                    voice.vibratoPhase -= 2.0 * piValue;

                voice.phase += tunedFrequency / currentSampleRate;
                voice.phase -= std::floor(voice.phase);
                voice.subOctavePhase += tunedFrequency / (2.0 * currentSampleRate);
                voice.subOctavePhase -= std::floor(voice.subOctavePhase);
                voice.subTwoOctavesPhase += tunedFrequency / (4.0 * currentSampleRate);
                voice.subTwoOctavesPhase -= std::floor(voice.subTwoOctavesPhase);
                const float waveformSample = getWaveformSample(voice.phase);
                const float subOctave = getWaveformSample(voice.subOctavePhase);
                const float subTwoOctaves =
                    getWaveformSample(voice.subTwoOctavesPhase);
                const float oscillatorSample =
                    (waveformSample + subOctave * subOctaveLevel
                     + subTwoOctaves * subTwoOctavesLevel) * subharmonicMixGain;
                mixedSample += oscillatorSample * voice.envelope.getNextSample() * voice.velocity;
            }

            peakActiveVoiceCount = activeVoiceCount == 0
                ? 0 : juce::jmax(peakActiveVoiceCount, activeVoiceCount);
            const auto targetMixGain = peakActiveVoiceCount > 1
                ? 1.0f / std::sqrt(static_cast<float>(peakActiveVoiceCount)) : 1.0f;
            voiceMixGain.setTargetValue(targetMixGain);
            const float output = mixedSample * voiceMixGain.getNextValue();
            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                buffer.setSample(channel, sample, output);
        }
    };

    int renderedThrough = 0;
    for (const auto metadata : midiMessages)
    {
        const int eventPosition = juce::jlimit(
            renderedThrough, buffer.getNumSamples(), metadata.samplePosition);
        renderRange(renderedThrough, eventPosition);
        const auto& message = metadata.getMessage();
        const auto channelIndex = message.getChannel() - 1;
        if (channelIndex >= 0 && channelIndex < static_cast<int>(midiNoteCounts.size()))
        {
            auto& channelNotes = midiNoteCounts[static_cast<size_t>(channelIndex)];
            if (message.isNoteOn() && message.getFloatVelocity() > 0.0f)
            {
                auto& noteCount =
                    channelNotes[static_cast<size_t>(message.getNoteNumber())];
                const auto currentCount = noteCount.load(std::memory_order_relaxed);
                if (currentCount < 32767)
                    noteCount.store(currentCount + 1, std::memory_order_relaxed);
            }
            else if (message.isNoteOff()
                     || (message.isNoteOn() && message.getFloatVelocity() <= 0.0f))
            {
                auto& noteCount =
                    channelNotes[static_cast<size_t>(message.getNoteNumber())];
                const auto currentCount = noteCount.load(std::memory_order_relaxed);
                if (currentCount > 0)
                    noteCount.store(currentCount - 1, std::memory_order_relaxed);
            }
            else if (message.isAllNotesOff() || message.isAllSoundOff()
                     || (message.isController()
                         && (message.getControllerNumber() == 120
                             || message.getControllerNumber() == 123)))
            {
                for (auto& noteCount : channelNotes)
                    noteCount.store(0, std::memory_order_relaxed);
            }
        }
        if (message.isNoteOn() && message.getFloatVelocity() > 0.0f)
            midiActivityRequested.store(true, std::memory_order_release);
        handleMessage(message);
        renderedThrough = eventPosition;
    }
    renderRange(renderedThrough, buffer.getNumSamples());
    midiMessages.clear();

    const bool chorusBeforeEffects =
        parameters.getRawParameterValue("chorusBeforeEffects")->load() > 0.5f;
    chorus.setParameters(parameters.getRawParameterValue("chorusRate")->load(),
                         parameters.getRawParameterValue("chorusDepth")->load(),
                         parameters.getRawParameterValue("chorusDetune")->load(),
                         parameters.getRawParameterValue("chorusMix")->load() / 100.0f);
    if (chorusBeforeEffects)
        chorus.process(buffer);

    bitcrushing.setParameters(parameters.getRawParameterValue("bitcrushDepth")->load(),
                              juce::roundToInt(parameters.getRawParameterValue("bitcrushRate")->load()),
                              parameters.getRawParameterValue("bitcrushMix")->load() / 100.0f);
    bitcrushing.process(buffer);
    fuzz.setParameters(parameters.getRawParameterValue("fuzzDrive")->load(),
                       parameters.getRawParameterValue("fuzzBias")->load() / 100.0f,
                       parameters.getRawParameterValue("fuzzMix")->load() / 100.0f);
    fuzz.process(buffer);
    if (! chorusBeforeEffects)
        chorus.process(buffer);

    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const float gain = masterGain.getNextValue();
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, buffer.getSample(channel, sample) * gain);
    }
}

void DoodleDooAudioProcessor::setWaveform(const WaveformSource& source,
                                           const WaveformTrace& trace, int detail)
{
    const auto boundedDetail = juce::jlimit(4, 64, detail);
    {
        const juce::ScopedLock lock(waveformStateLock);
        for (size_t i = 0; i < source.size(); ++i)
            waveformSource[i] = juce::jlimit(-1.0f, 1.0f, source[i]);
        waveformTrace = trace;
    }
    renderWaveform(source, boundedDetail);
    waveformVersion.fetch_add(1, std::memory_order_release);
}

DoodleDooAudioProcessor::WaveformSource DoodleDooAudioProcessor::getWaveformSource() const
{
    const juce::ScopedLock lock(waveformStateLock);
    return waveformSource;
}

DoodleDooAudioProcessor::WaveformTrace DoodleDooAudioProcessor::getWaveformTrace() const
{
    const juce::ScopedLock lock(waveformStateLock);
    return waveformTrace;
}

float DoodleDooAudioProcessor::getWaveformSample(double phase) const
{
    phase -= std::floor(phase);
    const double tablePosition = phase * wavetableSize;
    const int index = static_cast<int>(tablePosition);
    const int nextIndex = (index + 1) % wavetableSize;
    const float proportion = static_cast<float>(tablePosition - index);
    const float first = wavetable[static_cast<size_t>(index)].load(std::memory_order_relaxed);
    const float second = wavetable[static_cast<size_t>(nextIndex)].load(std::memory_order_relaxed);
    return first + (second - first) * proportion;
}

int DoodleDooAudioProcessor::getWaveformVersion() const
{
    return waveformVersion.load(std::memory_order_acquire);
}

void DoodleDooAudioProcessor::parameterChanged(const juce::String& parameterID, float newValue)
{
    juce::ignoreUnused(newValue);
    if (parameterID == "splineDetail")
        triggerAsyncUpdate();
}

void DoodleDooAudioProcessor::handleAsyncUpdate()
{
    const auto source = getWaveformSource();
    renderWaveform(source,
        juce::roundToInt(parameters.getRawParameterValue("splineDetail")->load()));
    waveformVersion.fetch_add(1, std::memory_order_release);
}

void DoodleDooAudioProcessor::renderWaveform(const WaveformSource& source, int detail)
{
    std::array<float, 64> knots {};
    for (int i = 0; i < detail; ++i)
        knots[static_cast<size_t>(i)] = readSource(source, static_cast<double>(i) / detail);

    for (int i = 0; i < wavetableSize; ++i)
    {
        const double knotPosition = static_cast<double>(i) * detail / wavetableSize;
        const int knotIndex = static_cast<int>(knotPosition);
        const float t = static_cast<float>(knotPosition - knotIndex);
        const float p0 = knots[static_cast<size_t>((knotIndex + detail - 1) % detail)];
        const float p1 = knots[static_cast<size_t>(knotIndex % detail)];
        const float p2 = knots[static_cast<size_t>((knotIndex + 1) % detail)];
        const float p3 = knots[static_cast<size_t>((knotIndex + 2) % detail)];
        const float t2 = t * t;
        const float t3 = t2 * t;
        const float value = 0.5f * ((2.0f * p1) + (-p0 + p2) * t
            + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t2
            + (-p0 + 3.0f * p1 - 3.0f * p2 + p3) * t3);
        wavetable[static_cast<size_t>(i)].store(juce::jlimit(-1.0f, 1.0f, value),
                                                 std::memory_order_relaxed);
    }
}

bool DoodleDooAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* DoodleDooAudioProcessor::createEditor()
{
    return new DoodleDooAudioProcessorEditor(*this);
}

void DoodleDooAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    const auto state = createFullState();
    if (auto xml = state.createXml())
        copyXmlToBinary(*xml, destData);
}

void DoodleDooAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml == nullptr || ! xml->hasTagName(parameters.state.getType()))
        return;

    restoreFullState(juce::ValueTree::fromXml(*xml));
}

juce::ValueTree DoodleDooAudioProcessor::createFullState()
{
    auto state = parameters.copyState();
    const juce::ScopedLock lock(waveformStateLock);
    state.setProperty("waveformData", encodeWaveform(waveformSource), nullptr);
    state.setProperty("waveformTrace", encodeWaveformTrace(waveformTrace), nullptr);
    return state;
}

bool DoodleDooAudioProcessor::restoreFullState(const juce::ValueTree& state)
{
    if (! state.isValid() || ! state.hasType(parameters.state.getType()))
        return false;

    auto restoredSource = makeDefaultWaveform();
    WaveformTrace restoredTrace;
    const auto encoded = state.getProperty("waveformData").toString();
    if (! encoded.isEmpty() && ! decodeWaveform(encoded, restoredSource))
        restoredSource = makeDefaultWaveform();
    if (! decodeWaveformTrace(state.getProperty("waveformTrace").toString(), restoredTrace))
        restoredTrace.clear();

    parameters.replaceState(state);
    {
        const juce::ScopedLock lock(waveformStateLock);
        waveformSource = restoredSource;
        waveformTrace = std::move(restoredTrace);
    }
    renderWaveform(restoredSource,
        juce::roundToInt(parameters.getRawParameterValue("splineDetail")->load()));
    waveformVersion.fetch_add(1, std::memory_order_release);
    return true;
}

bool DoodleDooAudioProcessor::savePatch(const juce::File& file, juce::String& errorMessage)
{
    const auto xml = createFullState().createXml();
    if (xml == nullptr)
    {
        errorMessage = "Could not create preset data.";
        return false;
    }

    if (! file.replaceWithText(xml->toString()))
    {
        errorMessage = "Could not write the preset file.";
        return false;
    }

    errorMessage.clear();
    return true;
}

bool DoodleDooAudioProcessor::loadPatch(const juce::File& file, juce::String& errorMessage)
{
    const auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr)
    {
        errorMessage = "The selected file is not valid preset XML.";
        return false;
    }

    if (! xml->hasTagName(parameters.state.getType()))
    {
        errorMessage = "The selected file is not a DoodleDoo preset.";
        return false;
    }

    if (! restoreFullState(juce::ValueTree::fromXml(*xml)))
    {
        errorMessage = "The preset data could not be loaded.";
        return false;
    }

    errorMessage.clear();
    return true;
}

void DoodleDooAudioProcessor::randomizeParameters()
{
    juce::Random randomizer;
    const auto* masterVolumeParameter = parameters.getParameter("masterVolume");
    for (auto* parameter : getParameters())
        if (auto* rangedParameter = dynamic_cast<juce::RangedAudioParameter*>(parameter))
            if (rangedParameter != masterVolumeParameter)
                rangedParameter->setValueNotifyingHost(randomizer.nextFloat());
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DoodleDooAudioProcessor();
}
