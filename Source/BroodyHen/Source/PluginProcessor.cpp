#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr double minimumRetriggerGlideMilliseconds = 5.0;
    constexpr double velocityTransitionMilliseconds = 5.0;
    constexpr double vibratoRateHz = 5.0;

    double applyEdgeSlant(double position, double slant)
    {
        const double midpoint = 0.5 + 0.45 * slant;
        const double shapedPosition = position < midpoint
            ? 0.5 * position / midpoint
            : 0.5 + 0.5 * (position - midpoint) / (1.0 - midpoint);
        return shapedPosition * shapedPosition * (3.0 - 2.0 * shapedPosition);
    }
}

BroodyHenAudioProcessor::BroodyHenAudioProcessor()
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
    , sampleRate(44100.0)
    , parameters(*this, nullptr, "Parameters", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout BroodyHenAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "attack", "Attack", juce::NormalisableRange<float>(0.0005f, 1.5f, 0.0005f), 0.05f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "decay", "Decay", juce::NormalisableRange<float>(0.001f, 1.0f, 0.001f), 0.1f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sustain", "Sustain", juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.8f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "release", "Release", juce::NormalisableRange<float>(0.001f, 5.0f, 0.001f), 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "fineTune", "Fine Tune", juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "pulseWidth", "Pulse Width",
        juce::NormalisableRange<float>(5.0f, 95.0f, 0.1f), 50.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "pitchRandomization", "Pitch Randomization",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "edgeRounding", "Edge Rounding",
        juce::NormalisableRange<float>(0.0f, 45.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "riseSlant", "Rising Edge Slant",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "fallSlant", "Falling Edge Slant",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "subOctaveLevel", "Subharmonic One Octave",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 35.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "subTwoOctavesLevel", "Subharmonic Two Octaves",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 15.0f));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        "perfectSquare", "Perfect Square", true));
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
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "glideTime", "PolyGlide",
        juce::NormalisableRange<float>(0.0f, 2000.0f, 1.0f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "bendDepth", "Bend Depth",
        juce::NormalisableRange<float>(1.0f, 12.0f, 0.1f), 2.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "modDepth", "Mod Depth",
        juce::NormalisableRange<float>(0.0f, 2.0f, 0.01f), 0.5f));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        "chorusBeforeEffects", "Chorus Before Other Effects", false));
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
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "masterVolume", "Master Volume",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    return layout;
}

BroodyHenAudioProcessor::~BroodyHenAudioProcessor()
{
}

const juce::String BroodyHenAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool BroodyHenAudioProcessor::acceptsMidi() const
{
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}

bool BroodyHenAudioProcessor::producesMidi() const
{
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}

bool BroodyHenAudioProcessor::isMidiEffect() const
{
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

double BroodyHenAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int BroodyHenAudioProcessor::getNumPrograms()
{
    return 1;
}

int BroodyHenAudioProcessor::getCurrentProgram()
{
    return 0;
}

void BroodyHenAudioProcessor::setCurrentProgram(int index)
{
}

const juce::String BroodyHenAudioProcessor::getProgramName(int index)
{
    return {};
}

void BroodyHenAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
}

void BroodyHenAudioProcessor::prepareToPlay(double newSampleRate, int samplesPerBlock)
{
    sampleRate = newSampleRate;
    masterGain.reset(sampleRate, 0.05);
    masterGain.setCurrentAndTargetValue(
        parameters.getRawParameterValue("masterVolume")->load() / 100.0f);
    voiceMixGain.reset(sampleRate, 0.05);
    voiceMixGain.setCurrentAndTargetValue(1.0f);
    peakActiveVoiceCount = 0;
    bitcrushing.prepare(sampleRate, samplesPerBlock, getTotalNumOutputChannels());
    fuzz.prepare(sampleRate, samplesPerBlock, getTotalNumOutputChannels());
    chorus.prepare(sampleRate, samplesPerBlock, getTotalNumOutputChannels());
    nextNoteOrder = 0;
    currentMonoMode = parameters.getRawParameterValue("monoMode")->load() > 0.5f;
    currentMonoMode = currentMonoMode
        && parameters.getRawParameterValue("mpeMode")->load() <= 0.5f;
    pitchBendValues.fill(0.0f);
    modWheelValues.fill(0.0f);
    channelAftertouchValues.fill(0.0f);
    for (auto& channel : polyAftertouchValues)
        channel.fill(0.0f);
    for (auto& channel : midiNoteCounts)
        for (auto& noteCount : channel)
            noteCount.store(0, std::memory_order_relaxed);
    keyboardMidiCollector.reset(sampleRate);
    keyboardMidiCollector.ensureStorageAllocated(8192);

    for (auto& voice : voices)
    {
        voice = Voice {};
        voice.envelope.setSampleRate(sampleRate);
        voice.velocity.reset(sampleRate, velocityTransitionMilliseconds / 1000.0);
        voice.velocity.setCurrentAndTargetValue(0.0f);
    }

    heldNotes = {};
}

void BroodyHenAudioProcessor::releaseResources()
{
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool BroodyHenAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused(layouts);
    return true;
#else
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

    return true;
#endif
}
#endif

void BroodyHenAudioProcessor::stopAllNotes() noexcept
{
    allNotesOffRequested.store(true, std::memory_order_release);
}

bool BroodyHenAudioProcessor::consumeMidiActivity() noexcept
{
    return midiActivityRequested.exchange(false, std::memory_order_acq_rel);
}

void BroodyHenAudioProcessor::enqueueKeyboardMidiMessage(
    const juce::MidiMessage& message)
{
    auto timedMessage = message;
    timedMessage.setTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001);
    keyboardMidiCollector.addMessageToQueue(timedMessage);
}

std::array<bool, 128> BroodyHenAudioProcessor::getActiveMidiNotes() const noexcept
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

void BroodyHenAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumSamples() > 0)
        keyboardMidiCollector.removeNextBlockOfMessages(midiMessages, buffer.getNumSamples());

    juce::ADSR::Parameters adsrParameters;
    adsrParameters.attack = parameters.getRawParameterValue("attack")->load();
    adsrParameters.decay = parameters.getRawParameterValue("decay")->load();
    adsrParameters.sustain = parameters.getRawParameterValue("sustain")->load();
    adsrParameters.release = parameters.getRawParameterValue("release")->load();

    const bool mpeMode = parameters.getRawParameterValue("mpeMode")->load() > 0.5f;
    const bool aftertouchToModWheel =
        parameters.getRawParameterValue("aftertouchToModWheel")->load() > 0.5f;
    const bool monoMode = ! mpeMode
        && parameters.getRawParameterValue("monoMode")->load() > 0.5f;
    const double fineTuneCents = parameters.getRawParameterValue("fineTune")->load();
    const double maxRandomCents =
        parameters.getRawParameterValue("pitchRandomization")->load();
    const double polyGlideMilliseconds = parameters.getRawParameterValue("glideTime")->load();
    const double bendDepthSemitones = parameters.getRawParameterValue("bendDepth")->load();
    const double modDepthSemitones = parameters.getRawParameterValue("modDepth")->load();
    const double pi = juce::MathConstants<double>::pi;
    const double subOctaveStartPhase =
        parameters.getRawParameterValue("subOctavePhase")->load() * pi / 180.0;
    const double subTwoOctavesStartPhase =
        parameters.getRawParameterValue("subTwoOctavesPhase")->load() * pi / 180.0;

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
        resetVoices();
        for (auto& channel : midiNoteCounts)
            for (auto& noteCount : channel)
                noteCount.store(0, std::memory_order_relaxed);
    }

    const auto startVoice = [this, &adsrParameters,
                             subOctaveStartPhase, subTwoOctavesStartPhase](
                                Voice& voice, const HeldNote& note,
                                double glideTimeMilliseconds, bool retriggerEnvelope)
    {
        const bool voiceWasActive = voice.envelope.isActive();
        const bool preserveOscillatorPhase =
            voiceWasActive && voice.frequency > 0.0;
        const bool canGlide = glideTimeMilliseconds > 0.0 && voice.frequency > 0.0;
        if (! preserveOscillatorPhase)
        {
            voice.phase = 0.0;
            voice.subOctavePhase = subOctaveStartPhase;
            voice.subTwoOctavesPhase = subTwoOctavesStartPhase;
            voice.vibratoPhase = 0.0;
        }

        voice.note = note.note;
        voice.channel = note.channel;
        voice.order = note.order;
        voice.held = true;
        if (voiceWasActive)
            voice.velocity.setTargetValue(note.velocity);
        else
            voice.velocity.setCurrentAndTargetValue(note.velocity);
        voice.targetFrequency = note.frequency;

        if (canGlide)
        {
            voice.glideSamplesRemaining = juce::jmax(
                1, juce::roundToInt(sampleRate * glideTimeMilliseconds / 1000.0));
            voice.glideRatio = std::pow(voice.targetFrequency / voice.frequency,
                                        1.0 / voice.glideSamplesRemaining);
        }
        else
        {
            voice.frequency = note.frequency;
            voice.glideSamplesRemaining = 0;
        }

        if (retriggerEnvelope)
        {
            const auto& currentParameters = voice.envelope.getParameters();
            const bool parametersChanged = currentParameters.attack != adsrParameters.attack
                || currentParameters.decay != adsrParameters.decay
                || currentParameters.sustain != adsrParameters.sustain
                || currentParameters.release != adsrParameters.release;
            if (parametersChanged)
            {
                if (voice.envelope.isActive())
                    voice.envelope.reset();
                voice.envelope.setParameters(adsrParameters);
            }
            voice.envelope.noteOn();
        }
    };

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
            if (!voice.envelope.isActive())
                return &voice;

        return &*std::min_element(voices.begin(), voices.end(),
            [](const Voice& a, const Voice& b) { return a.order < b.order; });
    };

    const auto findMostRecentHeldVoice = [this]() -> Voice*
    {
        Voice* newest = nullptr;
        for (auto& voice : voices)
            if (voice.held && voice.envelope.isActive()
                && (newest == nullptr || voice.order > newest->order))
                newest = &voice;
        return newest;
    };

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
                {
                    auto& voice = *allocateVoice();
                    voice.phase = 0.0;
                    voice.subOctavePhase = 0.0;
                    voice.subTwoOctavesPhase = 0.0;
                    startVoice(voice, heldNote, 0.0, true);
                }
        }
    }

    const auto handleNoteOff = [this, &monoMode, polyGlideMilliseconds,
                                &findMostRecentHeldNote,
                                &startVoice](int note, int channel)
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
            if (releasedOrder != 0 && voices.front().order == releasedOrder)
            {
                if (auto* newest = findMostRecentHeldNote())
                    startVoice(voices.front(), *newest, polyGlideMilliseconds, false);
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
                if (voice.held && voice.order == releasedOrder)
                {
                    voice.held = false;
                    voice.envelope.noteOff();
                    break;
                }
        }
    };

    const auto handleMessage = [this, monoMode, polyGlideMilliseconds,
                                &startVoice, &frequencyForNote,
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
                        && (matchingVoice == nullptr || voice.order > matchingVoice->order))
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
                    ? polyGlideMilliseconds
                    : continuingRelease && polyGlideMilliseconds > 0.0
                        ? juce::jmin(polyGlideMilliseconds,
                                     minimumRetriggerGlideMilliseconds)
                        : 0.0;
                startVoice(voices.front(), *freeNote, glideTime, true);
            }
            else if (matchingVoice != nullptr)
                startVoice(*matchingVoice, *freeNote, 0.0, true);
            else
            {
                auto& voice = *allocateVoice();
                voice.phase = 0.0;
                voice.subOctavePhase = 0.0;
                voice.subTwoOctavesPhase = 0.0;
                const auto glideTime = glideStartFrequency > 0.0
                    ? polyGlideMilliseconds : 0.0;
                if (glideTime > 0.0)
                    voice.frequency = glideStartFrequency;
                startVoice(voice, *freeNote, glideTime, true);
            }
        }
        else if (message.isNoteOff() || (message.isNoteOn() && message.getFloatVelocity() <= 0.0f))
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

    buffer.clear();
    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();
    const double pulseWidth = parameters.getRawParameterValue("pulseWidth")->load() / 100.0;
    const double subOctaveLevel =
        parameters.getRawParameterValue("subOctaveLevel")->load() / 100.0;
    const double subTwoOctavesLevel =
        parameters.getRawParameterValue("subTwoOctavesLevel")->load() / 100.0;
    const double requestedEdgeWidth =
        parameters.getRawParameterValue("edgeRounding")->load() / 100.0;
    const double riseSlant = parameters.getRawParameterValue("riseSlant")->load() / 100.0;
    const double fallSlant = parameters.getRawParameterValue("fallSlant")->load() / 100.0;
    const double maxEdgeWidth = std::min(pulseWidth, 1.0 - pulseWidth);
    const double riseEdgeWidth = std::max(
        std::min(requestedEdgeWidth, maxEdgeWidth), std::abs(riseSlant) * maxEdgeWidth);
    const double fallEdgeWidth = std::max(
        std::min(requestedEdgeWidth, maxEdgeWidth), std::abs(fallSlant) * maxEdgeWidth);
    const auto waveformAtPhase = [
        pulseWidth, pi, riseSlant, fallSlant, riseEdgeWidth, fallEdgeWidth](double phase)
    {
        const double cyclePhase = phase / (2.0 * pi);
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
                wave = -1.0 + 2.0 * applyEdgeSlant(proportion, riseSlant);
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
                wave = 1.0 - 2.0 * applyEdgeSlant(proportion, fallSlant);
            }
        }
        return wave;
    };
    const bool perfectSquare =
        parameters.getRawParameterValue("perfectSquare")->load() > 0.5f;
    const auto renderRange = [this, &buffer, &waveformAtPhase, numChannels, pi,
                              bendDepthSemitones, modDepthSemitones, subOctaveLevel,
                              subTwoOctavesLevel, perfectSquare, mpeMode,
                              aftertouchToModWheel](
                                 int firstSample, int endSample)
    {
        const auto lowerMpeZone = mpeZoneLayout.getLowerZone();
        const auto upperMpeZone = mpeZoneLayout.getUpperZone();
        const auto hasConfiguredMpeZones = mpeZoneLayout.isActive();

        for (int sample = firstSample; sample < endSample; ++sample)
        {
            double mixedSample = 0.0;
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
                voice.vibratoPhase += 2.0 * pi * vibratoRateHz / sampleRate;
                if (voice.vibratoPhase >= 2.0 * pi)
                    voice.vibratoPhase -= 2.0 * pi;

                voice.phase += tunedFrequency * 2.0 * pi / sampleRate;
                if (voice.phase >= 2.0 * pi)
                    voice.phase = std::fmod(voice.phase, 2.0 * pi);
                voice.subOctavePhase += tunedFrequency * pi / sampleRate;
                if (voice.subOctavePhase >= 2.0 * pi)
                    voice.subOctavePhase = std::fmod(voice.subOctavePhase, 2.0 * pi);
                voice.subTwoOctavesPhase += tunedFrequency * pi / (2.0 * sampleRate);
                if (voice.subTwoOctavesPhase >= 2.0 * pi)
                    voice.subTwoOctavesPhase = std::fmod(voice.subTwoOctavesPhase, 2.0 * pi);

                const auto wave = waveformAtPhase(voice.phase);
                const auto subOctave = perfectSquare
                    ? (voice.subOctavePhase < pi ? 1.0 : -1.0)
                    : waveformAtPhase(voice.subOctavePhase);
                const auto subTwoOctaves = perfectSquare
                    ? (voice.subTwoOctavesPhase < pi ? 1.0 : -1.0)
                    : waveformAtPhase(voice.subTwoOctavesPhase);
                const auto voiceSample = wave + subOctave * subOctaveLevel
                    + subTwoOctaves * subTwoOctavesLevel;
                mixedSample += voiceSample * 0.2 * voice.envelope.getNextSample()
                    * voice.velocity.getNextValue();
            }

            peakActiveVoiceCount = activeVoiceCount == 0
                ? 0 : juce::jmax(peakActiveVoiceCount, activeVoiceCount);
            const auto targetMixGain = peakActiveVoiceCount > 1
                ? 1.0f / std::sqrt(static_cast<float>(peakActiveVoiceCount)) : 1.0f;
            voiceMixGain.setTargetValue(targetMixGain);
            const auto outputSample = static_cast<float>(
                mixedSample * voiceMixGain.getNextValue());
            for (int channel = 0; channel < numChannels; ++channel)
                buffer.setSample(channel, sample, outputSample);
        }
    };

    int renderedThrough = 0;
    for (const auto metadata : midiMessages)
    {
        const auto eventPosition = juce::jlimit(
            renderedThrough, numSamples, metadata.samplePosition);
        renderRange(renderedThrough, eventPosition);
        const auto& message = metadata.getMessage();
        if (message.isNoteOn() && message.getFloatVelocity() > 0.0f)
            midiActivityRequested.store(true, std::memory_order_release);
        const auto channelIndex = message.getChannel() - 1;
        if (channelIndex >= 0 && channelIndex < static_cast<int>(midiNoteCounts.size()))
        {
            auto& channelNotes = midiNoteCounts[static_cast<size_t>(channelIndex)];
            if (message.isNoteOn() && message.getFloatVelocity() > 0.0f)
            {
                auto& noteCount = channelNotes[static_cast<size_t>(message.getNoteNumber())];
                const auto currentCount = noteCount.load(std::memory_order_relaxed);
                if (currentCount < 32767)
                    noteCount.store(currentCount + 1, std::memory_order_relaxed);
            }
            else if (message.isNoteOff()
                     || (message.isNoteOn() && message.getFloatVelocity() <= 0.0f))
            {
                auto& noteCount = channelNotes[static_cast<size_t>(message.getNoteNumber())];
                const auto currentCount = noteCount.load(std::memory_order_relaxed);
                if (currentCount > 0)
                    noteCount.store(currentCount - 1, std::memory_order_relaxed);
            }
            else if (message.isController()
                     && (message.getControllerNumber() == 120
                         || message.getControllerNumber() == 123))
            {
                for (auto& noteCount : channelNotes)
                    noteCount.store(0, std::memory_order_relaxed);
            }
        }
        handleMessage(message);
        renderedThrough = eventPosition;
    }
    renderRange(renderedThrough, numSamples);
    midiMessages.clear();

    chorus.setParameters(parameters.getRawParameterValue("chorusRate")->load(),
                         parameters.getRawParameterValue("chorusDepth")->load(),
                         parameters.getRawParameterValue("chorusDetune")->load(),
                         parameters.getRawParameterValue("chorusMix")->load() / 100.0f);
    const bool chorusBeforeEffects =
        parameters.getRawParameterValue("chorusBeforeEffects")->load() > 0.5f;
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

    masterGain.setTargetValue(parameters.getRawParameterValue("masterVolume")->load() / 100.0f);
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const float gain = masterGain.getNextValue();
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, buffer.getSample(channel, sample) * gain);
    }
}

bool BroodyHenAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* BroodyHenAudioProcessor::createEditor()
{
    return new BroodyHenAudioProcessorEditor(*this);
}

void BroodyHenAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void BroodyHenAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(parameters.state.getType()))
        parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

bool BroodyHenAudioProcessor::savePatch(const juce::File& file, juce::String& errorMessage)
{
    const auto state = parameters.copyState();
    const auto xml = state.createXml();
    if (xml == nullptr)
    {
        errorMessage = "Could not create patch data.";
        return false;
    }

    if (! file.replaceWithText(xml->toString()))
    {
        errorMessage = "Could not write the patch file.";
        return false;
    }

    errorMessage.clear();
    return true;
}

bool BroodyHenAudioProcessor::loadPatch(const juce::File& file, juce::String& errorMessage)
{
    const auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr)
    {
        errorMessage = "The selected file is not valid patch XML.";
        return false;
    }

    if (! xml->hasTagName(parameters.state.getType()))
    {
        errorMessage = "The selected file is not a BroodyHen patch.";
        return false;
    }

    auto newState = juce::ValueTree::fromXml(*xml);
    if (! newState.isValid())
    {
        errorMessage = "The patch data could not be loaded.";
        return false;
    }

    parameters.replaceState(newState);
    errorMessage.clear();
    return true;
}

void BroodyHenAudioProcessor::randomizeParameters(RandomizationScope scope)
{
    juce::Random randomizer;
    if (scope == RandomizationScope::all)
    {
        const auto* masterVolumeParameter = parameters.getParameter("masterVolume");
        for (auto* parameter : getParameters())
            if (auto* rangedParameter = dynamic_cast<juce::RangedAudioParameter*>(parameter))
                if (rangedParameter != masterVolumeParameter)
                    rangedParameter->setValueNotifyingHost(randomizer.nextFloat());
        return;
    }

    static constexpr std::array<const char*, 9> oscillatorParameterIDs = {
        "pulseWidth", "edgeRounding", "riseSlant", "fallSlant",
        "subOctaveLevel", "subTwoOctavesLevel", "perfectSquare",
        "subOctavePhase", "subTwoOctavesPhase"
    };
    static constexpr std::array<const char*, 11> effectParameterIDs = {
        "bitcrushDepth", "bitcrushRate", "bitcrushMix",
        "fuzzDrive", "fuzzBias", "fuzzMix",
        "chorusRate", "chorusDepth", "chorusDetune", "chorusMix",
        "chorusBeforeEffects"
    };

    const auto randomizeParameterIDs = [this, &randomizer](const auto& parameterIDs)
    {
        for (const auto* parameterID : parameterIDs)
            if (auto* parameter = parameters.getParameter(parameterID))
                parameter->setValueNotifyingHost(randomizer.nextFloat());
    };

    if (scope == RandomizationScope::oscillator)
        randomizeParameterIDs(oscillatorParameterIDs);
    else if (scope == RandomizationScope::effects)
        randomizeParameterIDs(effectParameterIDs);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BroodyHenAudioProcessor();
}