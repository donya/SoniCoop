#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>
#include <initializer_list>

namespace
{
void randomizeParameterGroup(
    juce::AudioProcessorValueTreeState& parameters,
    std::initializer_list<const char*> parameterIds)
{
    juce::Random randomizer;
    for (const auto* parameterId : parameterIds)
        if (auto* rangedParameter = dynamic_cast<juce::RangedAudioParameter*>(
                parameters.getParameter(parameterId)))
            rangedParameter->setValueNotifyingHost(randomizer.nextFloat());
}
}

PluckyAudioProcessor::PluckyAudioProcessor()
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
}

juce::AudioProcessorValueTreeState::ParameterLayout
PluckyAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "attack", "Attack",
        juce::NormalisableRange<float>(0.001f, 0.25f, 0.001f), 0.05f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "decay", "Decay", juce::NormalisableRange<float>(0.001f, 0.25f, 0.001f), 0.1f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sustain", "Sustain Level",
        juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.8f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sustainDecayTime", "Sustain Decay Time",
        juce::NormalisableRange<float>(0.0f, 30.0f, 0.01f), 4.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sustainDecayShape", "Sustain Decay Shape",
        juce::NormalisableRange<float>(0.05f, 2.0f, 0.01f), 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sinePhase", "Sine Phase",
        juce::NormalisableRange<float>(0.0f, 360.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sinePhaseDistortion", "Sine Phase Distortion",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sineStartVolume", "Sine Start Volume",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sineEndVolume", "Sine End Volume",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sineVolumeTime", "Sine Volume Ramp Time",
        juce::NormalisableRange<float>(0.01f, 3.0f, 0.01f), 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sawPhase", "Saw Phase",
        juce::NormalisableRange<float>(0.0f, 360.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sawStartVolume", "Saw Start Volume",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sawEndVolume", "Saw End Volume",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sawVolumeTime", "Saw Volume Ramp Time",
        juce::NormalisableRange<float>(0.01f, 3.0f, 0.01f), 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sawShape", "Saw Shape",
        juce::NormalisableRange<float>(0.05f, 0.95f, 0.001f), 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "squarePhase", "Square Phase",
        juce::NormalisableRange<float>(0.0f, 360.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "squareStartVolume", "Square Start Volume",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "squareEndVolume", "Square End Volume",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "squareVolumeTime", "Square Volume Ramp Time",
        juce::NormalisableRange<float>(0.01f, 3.0f, 0.01f), 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "squarePwm", "Square PWM",
        juce::NormalisableRange<float>(0.05f, 0.95f, 0.001f), 0.5f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sineFineTune", "Sine Fine Tune",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "sawFineTune", "Saw Fine Tune",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "squareFineTune", "Square Fine Tune",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "release", "Release",
        juce::NormalisableRange<float>(0.001f, 3.0f, 0.001f), 0.25f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "masterVolume", "Master Volume",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 75.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "bitcrushDepth", "Bitcrush Bit Depth",
        juce::NormalisableRange<float>(1.0f, 16.0f, 1.0f), 16.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "bitcrushRate", "Bitcrush Rate", juce::NormalisableRange<float>(1.0f, 64.0f, 1.0f),
        1.0f));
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
        juce::NormalisableRange<float>(0.0f, 10.0f, 0.01f), 5.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "chorusDetune", "Chorus Detune",
        juce::NormalisableRange<float>(-50.0f, 50.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "chorusMix", "Chorus Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        "chorusBeforeEffects", "Chorus Before Other Effects", false));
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
    return layout;
}

int PluckyAudioProcessor::secondsToSamples(float seconds, double sampleRate) noexcept
{
    if (seconds <= 0.0f)
        return 0;

    return juce::jmax(1, juce::roundToInt(seconds * sampleRate));
}

void PluckyAudioProcessor::beginSegment(Voice& voice, EnvelopeStage stage,
                                        float targetLevel, int durationSamples,
                                        float curve) noexcept
{
    voice.stage = stage;
    voice.segmentStartLevel = voice.envelopeLevel;
    voice.segmentTargetLevel = targetLevel;
    voice.segmentLengthSamples = juce::jmax(0, durationSamples);
    voice.segmentPositionSamples = 0;
    voice.segmentCurve = curve;

    if (voice.segmentLengthSamples == 0)
    {
        voice.envelopeLevel = targetLevel;
        advanceEnvelopeStage(voice);
    }
}

void PluckyAudioProcessor::advanceEnvelopeStage(Voice& voice) noexcept
{
    switch (voice.stage)
    {
        case EnvelopeStage::attack:
            beginSegment(voice, EnvelopeStage::decay, voice.sustainLevel,
                         voice.decaySamples);
            break;
        case EnvelopeStage::decay:
            beginSegment(voice, EnvelopeStage::sustainDecay, 0.0f,
                         voice.sustainDecaySamples, voice.sustainDecayShape);
            break;
        case EnvelopeStage::sustainDecay:
        case EnvelopeStage::release:
            voice.stage = EnvelopeStage::idle;
            voice.envelopeLevel = 0.0f;
            voice.note = -1;
            voice.held = false;
            break;
        case EnvelopeStage::idle:
            break;
    }
}

float PluckyAudioProcessor::getNextEnvelopeSample(Voice& voice) noexcept
{
    while (voice.stage != EnvelopeStage::idle
           && voice.segmentLengthSamples == 0)
        advanceEnvelopeStage(voice);

    if (voice.stage == EnvelopeStage::idle)
        return 0.0f;

    ++voice.segmentPositionSamples;
    const auto proportion = juce::jlimit(
        0.0f, 1.0f,
        static_cast<float>(voice.segmentPositionSamples)
            / static_cast<float>(voice.segmentLengthSamples));
    const auto shapedProportion = std::pow(proportion, voice.segmentCurve);
    voice.envelopeLevel = voice.segmentStartLevel
        + (voice.segmentTargetLevel - voice.segmentStartLevel) * shapedProportion;

    if (voice.segmentPositionSamples >= voice.segmentLengthSamples)
        advanceEnvelopeStage(voice);

    return voice.envelopeLevel;
}

void PluckyAudioProcessor::startRelease(Voice& voice, int releaseSamples) noexcept
{
    if (voice.stage == EnvelopeStage::idle)
        return;

    if (releaseSamples == 0)
    {
        voice.stage = EnvelopeStage::idle;
        voice.envelopeLevel = 0.0f;
        voice.note = -1;
        return;
    }

    beginSegment(voice, EnvelopeStage::release, 0.0f, releaseSamples);
}

void PluckyAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    bitcrushing.prepare(sampleRate, samplesPerBlock, getTotalNumOutputChannels());
    fuzz.prepare(sampleRate, samplesPerBlock, getTotalNumOutputChannels());
    chorus.prepare(sampleRate, samplesPerBlock, getTotalNumOutputChannels());
    masterGain.reset(sampleRate, 0.05);
    masterGain.setCurrentAndTargetValue(
        parameters.getRawParameterValue("masterVolume")->load() / 100.0f);
    voiceMixGain.reset(sampleRate, 0.05);
    voiceMixGain.setCurrentAndTargetValue(1.0f);
    peakActiveVoiceCount = 0;
    pitchBendValues.fill(0.0f);
    modWheelValues.fill(0.0f);

    for (auto& voice : voices)
        voice = Voice {};

    for (auto& channel : midiNoteCounts)
        for (auto& noteCount : channel)
            noteCount.store(0, std::memory_order_relaxed);

    keyboardMidiCollector.reset(sampleRate);
    keyboardMidiCollector.ensureStorageAllocated(1024);
}

void PluckyAudioProcessor::releaseResources()
{
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool PluckyAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused(layouts);
    return true;
#else
    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono()
        || output == juce::AudioChannelSet::stereo();
#endif
}
#endif

void PluckyAudioProcessor::processBlock(
    juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumSamples() > 0)
        keyboardMidiCollector.removeNextBlockOfMessages(midiMessages, buffer.getNumSamples());

    if (allNotesOffRequested.exchange(false, std::memory_order_acq_rel))
    {
        for (auto& voice : voices)
        {
            voice.held = false;
            voice.stage = EnvelopeStage::idle;
            voice.envelopeLevel = 0.0f;
            voice.note = -1;
            voice.velocity = 0.0f;
        }

        for (auto& channel : midiNoteCounts)
            for (auto& noteCount : channel)
                noteCount.store(0, std::memory_order_relaxed);
    }

    const auto fineTuneCents = parameters.getRawParameterValue("fineTune")->load();
    const auto maxRandomCents =
        parameters.getRawParameterValue("pitchRandomization")->load();
    const auto glideTimeMilliseconds = parameters.getRawParameterValue("glideTime")->load();
    const auto glideSamples = secondsToSamples(
        glideTimeMilliseconds * 0.001f, currentSampleRate);
    const auto bendDepthSemitones = parameters.getRawParameterValue("bendDepth")->load();
    const auto modDepthSemitones = parameters.getRawParameterValue("modDepth")->load();
    const auto subOctaveLevel =
        parameters.getRawParameterValue("subOctaveLevel")->load() / 100.0f;
    const auto subTwoOctavesLevel =
        parameters.getRawParameterValue("subTwoOctavesLevel")->load() / 100.0f;
    const auto subOctaveStartPhase =
        parameters.getRawParameterValue("subOctavePhase")->load() / 360.0f;
    const auto subTwoOctavesStartPhase =
        parameters.getRawParameterValue("subTwoOctavesPhase")->load() / 360.0f;

    const auto attackSamples = secondsToSamples(
        parameters.getRawParameterValue("attack")->load(), currentSampleRate);
    const auto decaySamples = secondsToSamples(
        parameters.getRawParameterValue("decay")->load(), currentSampleRate);
    const auto sustainLevel = parameters.getRawParameterValue("sustain")->load();
    const auto sustainDecaySamples = secondsToSamples(
        parameters.getRawParameterValue("sustainDecayTime")->load(), currentSampleRate);
    const auto sustainDecayShape =
        parameters.getRawParameterValue("sustainDecayShape")->load();
    const auto sinePhase = parameters.getRawParameterValue("sinePhase")->load() / 360.0f;
    const auto sinePhaseDistortion =
        parameters.getRawParameterValue("sinePhaseDistortion")->load() / 100.0f;
    const auto sawPhase = parameters.getRawParameterValue("sawPhase")->load() / 360.0f;
    const auto sawShape = parameters.getRawParameterValue("sawShape")->load();
    const auto squarePhase = parameters.getRawParameterValue("squarePhase")->load() / 360.0f;
    const auto squarePwm = parameters.getRawParameterValue("squarePwm")->load();
    const std::array<double, 3> oscillatorFrequencyRatios {
        std::pow(2.0, parameters.getRawParameterValue("sineFineTune")->load() / 1200.0),
        std::pow(2.0, parameters.getRawParameterValue("sawFineTune")->load() / 1200.0),
        std::pow(2.0, parameters.getRawParameterValue("squareFineTune")->load() / 1200.0)
    };
    const std::array<float, 3> oscillatorStartVolumes {
        parameters.getRawParameterValue("sineStartVolume")->load() / 100.0f,
        parameters.getRawParameterValue("sawStartVolume")->load() / 100.0f,
        parameters.getRawParameterValue("squareStartVolume")->load() / 100.0f
    };
    const std::array<float, 3> oscillatorEndVolumes {
        parameters.getRawParameterValue("sineEndVolume")->load() / 100.0f,
        parameters.getRawParameterValue("sawEndVolume")->load() / 100.0f,
        parameters.getRawParameterValue("squareEndVolume")->load() / 100.0f
    };
    const std::array<int, 3> oscillatorRampSamples {
        secondsToSamples(parameters.getRawParameterValue("sineVolumeTime")->load(),
                         currentSampleRate),
        secondsToSamples(parameters.getRawParameterValue("sawVolumeTime")->load(),
                         currentSampleRate),
        secondsToSamples(parameters.getRawParameterValue("squareVolumeTime")->load(),
                         currentSampleRate)
    };
    const auto releaseSamples = secondsToSamples(
        parameters.getRawParameterValue("release")->load(), currentSampleRate);
    const auto handleMessage = [this, attackSamples, decaySamples, sustainLevel,
                                sustainDecaySamples, sustainDecayShape,
                                oscillatorStartVolumes, oscillatorEndVolumes,
                                oscillatorRampSamples, releaseSamples, fineTuneCents,
                                maxRandomCents, glideSamples, subOctaveStartPhase,
                                subTwoOctavesStartPhase](
                                   const juce::MidiMessage& message)
    {
        if (message.isNoteOn() && message.getFloatVelocity() > 0.0f)
        {
            midiActivityRequested.store(true, std::memory_order_release);
            Voice* targetVoice = nullptr;
            for (auto& voice : voices)
                if (voice.held && voice.note == message.getNoteNumber()
                    && voice.channel == message.getChannel())
                {
                    targetVoice = &voice;
                    break;
                }

            if (targetVoice == nullptr)
                for (auto& voice : voices)
                    if (voice.stage == EnvelopeStage::idle)
                    {
                        targetVoice = &voice;
                        break;
                    }

            if (targetVoice == nullptr)
                targetVoice = &*std::min_element(
                    voices.begin(), voices.end(),
                    [](const Voice& left, const Voice& right)
                    {
                        return left.age < right.age;
                    });

            targetVoice->oscillatorPhases.fill(0.0);
            targetVoice->subOctavePhase = subOctaveStartPhase;
            targetVoice->subTwoOctavesPhase = subTwoOctavesStartPhase;
            targetVoice->vibratoPhase = 0.0;
            targetVoice->velocity = message.getFloatVelocity();
            targetVoice->note = message.getNoteNumber();
            targetVoice->channel = message.getChannel();
            targetVoice->held = true;
            targetVoice->age = ++nextVoiceAge;
            targetVoice->sustainLevel = sustainLevel;
            targetVoice->decaySamples = decaySamples;
            targetVoice->sustainDecaySamples = sustainDecaySamples;
            targetVoice->sustainDecayShape = sustainDecayShape;
            targetVoice->oscillatorVolumeStart = oscillatorStartVolumes;
            targetVoice->oscillatorVolumeEnd = oscillatorEndVolumes;
            targetVoice->oscillatorVolumeRampSamples = oscillatorRampSamples;
            targetVoice->oscillatorVolumeRampPosition.fill(0);
            targetVoice->envelopeLevel = 0.0f;
            const auto randomCents = (2.0f * random.nextFloat() - 1.0f)
                * maxRandomCents;
            targetVoice->targetFrequency =
                juce::MidiMessage::getMidiNoteInHertz(message.getNoteNumber())
                * std::pow(2.0, (fineTuneCents + randomCents) / 1200.0);
            if (targetVoice->frequency > 0.0 && glideSamples > 0)
            {
                targetVoice->glideSamplesRemaining = glideSamples;
                targetVoice->glideRatio = std::pow(
                    targetVoice->targetFrequency / targetVoice->frequency,
                    1.0 / static_cast<double>(glideSamples));
            }
            else
            {
                targetVoice->frequency = targetVoice->targetFrequency;
                targetVoice->glideSamplesRemaining = 0;
            }
            beginSegment(*targetVoice, EnvelopeStage::attack, 1.0f, attackSamples);
        }
        else if (message.isNoteOff()
                 || (message.isNoteOn() && message.getFloatVelocity() <= 0.0f))
        {
            for (auto& voice : voices)
                if (voice.held && voice.note == message.getNoteNumber()
                    && voice.channel == message.getChannel())
                {
                    voice.held = false;
                    startRelease(voice, releaseSamples);
                    break;
                }
        }
        else if (message.isAllNotesOff() || message.isAllSoundOff())
        {
            for (auto& voice : voices)
            {
                voice.held = false;
                if (message.isAllSoundOff())
                {
                    voice.stage = EnvelopeStage::idle;
                    voice.envelopeLevel = 0.0f;
                    voice.note = -1;
                }
                else
                {
                    startRelease(voice, releaseSamples);
                }
            }
        }
        else if (message.isPitchWheel())
        {
            const auto channelIndex = static_cast<size_t>(
                juce::jlimit(0, 15, message.getChannel() - 1));
            const auto wheelValue = message.getPitchWheelValue();
            pitchBendValues[channelIndex] = wheelValue < 8192
                ? static_cast<float>(wheelValue - 8192) / 8192.0f
                : static_cast<float>(wheelValue - 8192) / 8191.0f;
        }
        else if (message.isController() && message.getControllerNumber() == 1)
        {
            const auto channelIndex = static_cast<size_t>(
                juce::jlimit(0, 15, message.getChannel() - 1));
            modWheelValues[channelIndex] = message.getControllerValue() / 127.0f;
        }
    };

    buffer.clear();
    const auto renderRange = [this, &buffer, sinePhase, sawPhase, sawShape,
                              sinePhaseDistortion, squarePhase, squarePwm, bendDepthSemitones,
                              modDepthSemitones, subOctaveLevel, subTwoOctavesLevel,
                              oscillatorFrequencyRatios](
                                 int startSample, int endSample)
    {
        for (int sample = startSample; sample < endSample; ++sample)
        {
            float mixedSample = 0.0f;
            int activeVoiceCount = 0;
            for (auto& voice : voices)
            {
                if (voice.stage == EnvelopeStage::idle)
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
                const auto pitchBendSemitones =
                    pitchBendValues[channelIndex] * bendDepthSemitones;
                const auto vibratoSemitones =
                    std::sin(voice.vibratoPhase) * modDepthSemitones
                    * modWheelValues[channelIndex];
                const auto tunedFrequency = voice.frequency
                    * std::pow(2.0, (pitchBendSemitones + vibratoSemitones) / 12.0);
                voice.vibratoPhase += 2.0 * juce::MathConstants<double>::pi
                    * 5.0 / currentSampleRate;
                if (voice.vibratoPhase >= 2.0 * juce::MathConstants<double>::pi)
                    voice.vibratoPhase -= 2.0 * juce::MathConstants<double>::pi;

                for (size_t oscillator = 0;
                     oscillator < voice.oscillatorPhases.size(); ++oscillator)
                {
                    auto& phase = voice.oscillatorPhases[oscillator];
                    phase += tunedFrequency * oscillatorFrequencyRatios[oscillator]
                        / currentSampleRate;
                    phase -= std::floor(phase);
                }
                voice.subOctavePhase += tunedFrequency / (2.0 * currentSampleRate);
                voice.subOctavePhase -= std::floor(voice.subOctavePhase);
                voice.subTwoOctavesPhase += tunedFrequency / (4.0 * currentSampleRate);
                voice.subTwoOctavesPhase -= std::floor(voice.subTwoOctavesPhase);

                const auto sineCycle = static_cast<float>(voice.oscillatorPhases[0]);
                const auto sawBaseCycle = static_cast<float>(voice.oscillatorPhases[1]);
                const auto squareBaseCycle = static_cast<float>(voice.oscillatorPhases[2]);
                std::array<float, 3> oscillatorVolumes {};
                for (size_t oscillator = 0; oscillator < oscillatorVolumes.size(); ++oscillator)
                {
                    const auto rampSamples = voice.oscillatorVolumeRampSamples[oscillator];
                    const auto proportion = rampSamples == 0 ? 1.0f
                        : juce::jmin(1.0f,
                            static_cast<float>(voice.oscillatorVolumeRampPosition[oscillator])
                                / static_cast<float>(rampSamples));
                    oscillatorVolumes[oscillator] = voice.oscillatorVolumeStart[oscillator]
                        + (voice.oscillatorVolumeEnd[oscillator]
                           - voice.oscillatorVolumeStart[oscillator]) * proportion;
                    if (voice.oscillatorVolumeRampPosition[oscillator] < rampSamples)
                        ++voice.oscillatorVolumeRampPosition[oscillator];
                }

                const auto sinePhaseCycle = sineCycle + sinePhase
                    - std::floor(sineCycle + sinePhase);
                const auto distortedSinePhase = sinePhaseCycle
                    + sinePhaseDistortion
                        * std::sin(juce::MathConstants<float>::twoPi * sinePhaseCycle)
                        / juce::MathConstants<float>::twoPi;
                const auto sine = std::sin(juce::MathConstants<float>::twoPi
                                           * distortedSinePhase) * oscillatorVolumes[0];
                const auto sawCycle = sawBaseCycle + sawPhase
                    - std::floor(sawBaseCycle + sawPhase);
                const auto saw = (sawCycle < sawShape
                    ? -1.0f + 2.0f * sawCycle / sawShape
                    : 1.0f - 2.0f * (sawCycle - sawShape) / (1.0f - sawShape))
                    * oscillatorVolumes[1];
                const auto squareCycle = squareBaseCycle + squarePhase
                    - std::floor(squareBaseCycle + squarePhase);
                const auto square = (squareCycle < squarePwm ? 1.0f : -1.0f)
                    * oscillatorVolumes[2];
                const auto subOctave = std::sin(
                    juce::MathConstants<float>::twoPi
                    * static_cast<float>(voice.subOctavePhase));
                const auto subTwoOctaves = std::sin(
                    juce::MathConstants<float>::twoPi
                    * static_cast<float>(voice.subTwoOctavesPhase));
                const auto subharmonicMixGain =
                    1.0f / (1.0f + subOctaveLevel + subTwoOctavesLevel);
                const auto oscillatorMix = ((sine + saw + square) / 3.0f
                    + subOctave * subOctaveLevel
                    + subTwoOctaves * subTwoOctavesLevel) * subharmonicMixGain;
                const auto envelope = getNextEnvelopeSample(voice);
                mixedSample += oscillatorMix * envelope * voice.velocity;
            }

            peakActiveVoiceCount = activeVoiceCount == 0
                ? 0 : juce::jmax(peakActiveVoiceCount, activeVoiceCount);
            const auto targetMixGain = peakActiveVoiceCount > 1
                ? 1.0f / std::sqrt(static_cast<float>(peakActiveVoiceCount)) : 1.0f;
            voiceMixGain.setTargetValue(targetMixGain);
            mixedSample *= voiceMixGain.getNextValue();

            for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
                buffer.setSample(channel, sample, mixedSample);
        }
    };

    int renderedThrough = 0;
    for (const auto metadata : midiMessages)
    {
        const auto eventPosition = juce::jlimit(
            renderedThrough, buffer.getNumSamples(), metadata.samplePosition);
        renderRange(renderedThrough, eventPosition);

        const auto& message = metadata.getMessage();
        const auto channelIndex = message.getChannel() - 1;
        if (channelIndex >= 0 && channelIndex < static_cast<int>(midiNoteCounts.size()))
        {
            auto& channelNotes = midiNoteCounts[static_cast<size_t>(channelIndex)];
            if (message.isNoteOn() && message.getFloatVelocity() > 0.0f)
            {
                auto& noteCount = channelNotes[static_cast<size_t>(message.getNoteNumber())];
                auto currentCount = noteCount.load(std::memory_order_relaxed);
                while (currentCount < 32767
                       && ! noteCount.compare_exchange_weak(
                           currentCount, currentCount + 1, std::memory_order_relaxed))
                {
                }
            }
            else if (message.isNoteOff()
                     || (message.isNoteOn() && message.getFloatVelocity() <= 0.0f))
            {
                auto& noteCount = channelNotes[static_cast<size_t>(message.getNoteNumber())];
                auto currentCount = noteCount.load(std::memory_order_relaxed);
                while (currentCount > 0
                       && ! noteCount.compare_exchange_weak(
                           currentCount, currentCount - 1, std::memory_order_relaxed))
                {
                }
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

    renderRange(renderedThrough, buffer.getNumSamples());
    midiMessages.clear();

    chorus.setParameters(parameters.getRawParameterValue("chorusRate")->load(),
                         parameters.getRawParameterValue("chorusDepth")->load(),
                         parameters.getRawParameterValue("chorusDetune")->load(),
                         parameters.getRawParameterValue("chorusMix")->load() / 100.0f);
    const bool chorusBeforeEffects =
        parameters.getRawParameterValue("chorusBeforeEffects")->load() > 0.5f;
    if (chorusBeforeEffects)
        chorus.process(buffer);

    bitcrushing.setParameters(
        parameters.getRawParameterValue("bitcrushDepth")->load(),
        juce::roundToInt(parameters.getRawParameterValue("bitcrushRate")->load()),
        parameters.getRawParameterValue("bitcrushMix")->load() / 100.0f);
    bitcrushing.process(buffer);
    fuzz.setParameters(parameters.getRawParameterValue("fuzzDrive")->load(),
                       parameters.getRawParameterValue("fuzzBias")->load() / 100.0f,
                       parameters.getRawParameterValue("fuzzMix")->load() / 100.0f);
    fuzz.process(buffer);
    if (! chorusBeforeEffects)
        chorus.process(buffer);

    masterGain.setTargetValue(
        parameters.getRawParameterValue("masterVolume")->load() / 100.0f);
    for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
    {
        const auto gain = masterGain.getNextValue();
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.setSample(channel, sample, buffer.getSample(channel, sample) * gain);
    }
}

juce::AudioProcessorEditor* PluckyAudioProcessor::createEditor()
{
    return new PluckyAudioProcessorEditor(*this);
}

bool PluckyAudioProcessor::hasEditor() const
{
    return true;
}

const juce::String PluckyAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool PluckyAudioProcessor::acceptsMidi() const
{
    return JucePlugin_WantsMidiInput != 0;
}

bool PluckyAudioProcessor::producesMidi() const
{
    return JucePlugin_ProducesMidiOutput != 0;
}

bool PluckyAudioProcessor::isMidiEffect() const
{
    return JucePlugin_IsMidiEffect != 0;
}

double PluckyAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int PluckyAudioProcessor::getNumPrograms()
{
    return 1;
}

int PluckyAudioProcessor::getCurrentProgram()
{
    return 0;
}

void PluckyAudioProcessor::setCurrentProgram(int index)
{
    juce::ignoreUnused(index);
}

const juce::String PluckyAudioProcessor::getProgramName(int index)
{
    juce::ignoreUnused(index);
    return {};
}

void PluckyAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void PluckyAudioProcessor::getStateInformation(juce::MemoryBlock& destination)
{
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary(*xml, destination);
}

void PluckyAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(parameters.state.getType()))
            parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

void PluckyAudioProcessor::enqueueKeyboardMidiMessage(const juce::MidiMessage& message)
{
    auto timedMessage = message;
    timedMessage.setTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001);
    keyboardMidiCollector.addMessageToQueue(timedMessage);
}

std::array<bool, 128> PluckyAudioProcessor::getActiveMidiNotes() const noexcept
{
    std::array<bool, 128> activeNotes {};
    for (size_t note = 0; note < activeNotes.size(); ++note)
        for (const auto& channel : midiNoteCounts)
            if (channel[note].load(std::memory_order_relaxed) > 0)
            {
                activeNotes[note] = true;
                break;
            }

    return activeNotes;
}

bool PluckyAudioProcessor::consumeMidiActivity() noexcept
{
    return midiActivityRequested.exchange(false, std::memory_order_acq_rel);
}

void PluckyAudioProcessor::randomizeParameters()
{
    juce::Random randomizer;
    const auto* masterVolumeParameter = parameters.getParameter("masterVolume");
    for (auto* parameter : getParameters())
        if (auto* rangedParameter = dynamic_cast<juce::RangedAudioParameter*>(parameter))
            if (rangedParameter != masterVolumeParameter)
                rangedParameter->setValueNotifyingHost(randomizer.nextFloat());
}

void PluckyAudioProcessor::randomizeOscillators()
{
    randomizeParameterGroup(parameters, {
        "sinePhase", "sinePhaseDistortion",
        "sineStartVolume", "sineEndVolume", "sineVolumeTime",
        "sawPhase", "sawStartVolume", "sawEndVolume", "sawVolumeTime", "sawShape",
        "squarePhase", "squareStartVolume", "squareEndVolume", "squareVolumeTime",
        "squarePwm"
    });
}

void PluckyAudioProcessor::randomizeAdsr()
{
    randomizeParameterGroup(parameters, {
        "attack", "decay", "sustain", "sustainDecayTime", "sustainDecayShape",
        "release", "masterVolume"
    });
}

void PluckyAudioProcessor::randomizeEffects()
{
    randomizeParameterGroup(parameters, {
        "bitcrushDepth", "bitcrushRate", "bitcrushMix",
        "fuzzDrive", "fuzzBias", "fuzzMix",
        "chorusRate", "chorusDepth", "chorusDetune", "chorusMix",
        "chorusBeforeEffects"
    });
}

void PluckyAudioProcessor::stopAllNotes() noexcept
{
    allNotesOffRequested.store(true, std::memory_order_release);
}

bool PluckyAudioProcessor::savePreset(const juce::File& file, juce::String& errorMessage)
{
    const auto xml = parameters.copyState().createXml();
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

bool PluckyAudioProcessor::loadPreset(const juce::File& file, juce::String& errorMessage)
{
    const auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr)
    {
        errorMessage = "The selected file is not valid preset XML.";
        return false;
    }

    if (! xml->hasTagName(parameters.state.getType()))
    {
        errorMessage = "The selected file is not a Plucky preset.";
        return false;
    }

    auto newState = juce::ValueTree::fromXml(*xml);
    if (! newState.isValid())
    {
        errorMessage = "The preset data could not be loaded.";
        return false;
    }

    parameters.replaceState(newState);
    errorMessage.clear();
    return true;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new PluckyAudioProcessor();
}
