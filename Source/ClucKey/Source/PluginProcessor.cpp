#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr double twoPi = juce::MathConstants<double>::twoPi;

    float phaseDistortedSine(double phase, float phaseDistortion) noexcept
    {
        const auto phaseInCycles = phase / twoPi;
        const auto phaseCycle = phaseInCycles - std::floor(phaseInCycles);
        const auto distortedPhase = phaseCycle
            + static_cast<double>(phaseDistortion)
                * std::sin(twoPi * phaseCycle) / twoPi;
        return static_cast<float>(std::sin(twoPi * distortedPhase));
    }

    void addFloat(juce::AudioProcessorValueTreeState::ParameterLayout& layout,
                  const char* id, const char* name, float minimum, float maximum,
                  float step, float defaultValue)
    {
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            id, name, juce::NormalisableRange<float>(minimum, maximum, step),
            defaultValue));
    }

    void randomizeParameterGroup(
        juce::AudioProcessorValueTreeState& parameters,
        std::initializer_list<const char*> parameterIds)
    {
        juce::Random randomizer;
        for (const auto* parameterId : parameterIds)
            if (auto* parameter = dynamic_cast<juce::RangedAudioParameter*>(
                    parameters.getParameter(parameterId)))
                parameter->setValueNotifyingHost(randomizer.nextFloat());
    }
}

ClucKeyAudioProcessor::ClucKeyAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor(BusesProperties()
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
#endif
      parameters(*this, nullptr, "Parameters", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout
ClucKeyAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    addFloat(layout, "masterLevel", "Master Level", 0.0f, 100.0f, 0.1f, 75.0f);

    addFloat(layout, "attack", "Attack", 0.001f, 0.5f, 0.001f, 0.01f);
    addFloat(layout, "decay", "Decay", 0.001f, 0.5f, 0.001f, 0.1f);
    addFloat(layout, "sustain", "Sustain", 0.0f, 1.0f, 0.001f, 0.8f);
    addFloat(layout, "sustainDecayTime", "Sustain Decay Time",
             0.0f, 30.0f, 0.01f, 4.0f);
    addFloat(layout, "sustainDecayShape", "Sustain Decay Shape",
             0.05f, 2.0f, 0.01f, 1.0f);
    addFloat(layout, "release", "Release", 0.001f, 3.0f, 0.001f, 0.35f);

    addFloat(layout, "bodyLevel", "Body Level", 0.0f, 100.0f, 0.1f, 80.0f);
    addFloat(layout, "bodyRatioStart", "Body Mod Ratio Start",
             0.1f, 4.0f, 0.01f, 1.0f);
    addFloat(layout, "bodyRatioEnd", "Body Mod Ratio End",
             0.1f, 4.0f, 0.01f, 1.0f);
    addFloat(layout, "bodyRatioTime", "Body Mod Ratio Time",
             0.01f, 3.0f, 0.01f, 0.5f);
    addFloat(layout, "bodyIndexStart", "Body Mod Index Start",
             0.0f, 20.0f, 0.01f, 2.0f);
    addFloat(layout, "bodyIndexEnd", "Body Mod Index End",
             0.0f, 20.0f, 0.01f, 0.5f);
    addFloat(layout, "bodyIndexTime", "Body Mod Index Time",
             0.01f, 3.0f, 0.01f, 0.5f);
    addFloat(layout, "bodyFeedbackAmount", "Body Modulator Feedback Amount",
             0.0f, 20.0f, 0.01f, 0.0f);
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "bodyFeedbackLowpass", "Body Modulator Feedback Lowpass",
        juce::NormalisableRange<float>(20.0f, 20000.0f, 1.0f, 0.25f),
        20000.0f));
    addFloat(layout, "bodyCarrierDistortion", "Body Carrier Sine Distortion",
             0.0f, 100.0f, 0.1f, 0.0f);
    addFloat(layout, "bodyModulatorDistortion", "Body Modulator Sine Distortion",
             0.0f, 100.0f, 0.1f, 0.0f);

    addFloat(layout, "tineLevel", "Tine Level", 0.0f, 100.0f, 0.1f, 35.0f);
    addFloat(layout, "tineRatio", "Tine Mod Ratio",
             1.0f, 20.0f, 0.01f, 7.0f);
    addFloat(layout, "tineIndexStart", "Tine Mod Index Start",
             0.0f, 20.0f, 0.01f, 5.0f);
    addFloat(layout, "tineIndexEnd", "Tine Mod Index End",
             0.0f, 20.0f, 0.01f, 0.0f);
    addFloat(layout, "tineIndexTime", "Tine Mod Index Time",
             0.01f, 3.0f, 0.01f, 0.3f);
    addFloat(layout, "tineFeedbackAmount", "Tine Feedback Amount",
             0.0f, 20.0f, 0.01f, 0.0f);
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "tineFeedbackLowpass", "Tine Feedback Lowpass",
        juce::NormalisableRange<float>(20.0f, 20000.0f, 1.0f, 0.25f),
        20000.0f));
    addFloat(layout, "tineCarrierDistortion", "Tine Carrier Sine Distortion",
             0.0f, 100.0f, 0.1f, 0.0f);
    addFloat(layout, "tineModulatorDistortion", "Tine Modulator Sine Distortion",
             0.0f, 100.0f, 0.1f, 0.0f);

    addFloat(layout, "fineTune", "Fine Tune", -100.0f, 100.0f, 0.1f, 0.0f);
    addFloat(layout, "pitchRandomization", "Pitch Randomization",
             0.0f, 100.0f, 0.1f, 0.0f);
    addFloat(layout, "glideTime", "PolyGlide", 0.0f, 2000.0f, 1.0f, 0.0f);
    addFloat(layout, "bendDepth", "Bend Depth", 1.0f, 12.0f, 0.1f, 2.0f);
    addFloat(layout, "modDepth", "Mod Depth", 0.0f, 2.0f, 0.01f, 0.5f);

    addFloat(layout, "bitcrushDepth", "Bitcrush Bit Depth",
             1.0f, 16.0f, 1.0f, 16.0f);
    layout.add(std::make_unique<juce::AudioParameterInt>(
        "bitcrushRate", "Bitcrush Rate", 1, 64, 1));
    addFloat(layout, "bitcrushMix", "Bitcrush Mix", 0.0f, 100.0f, 0.1f, 0.0f);
    addFloat(layout, "fuzzDrive", "Fuzz Drive", 0.0f, 36.0f, 0.1f, 0.0f);
    addFloat(layout, "fuzzBias", "Fuzz Bias", -100.0f, 100.0f, 0.1f, 0.0f);
    addFloat(layout, "fuzzMix", "Fuzz Mix", 0.0f, 100.0f, 0.1f, 0.0f);
    addFloat(layout, "chorusRate", "Chorus Rate", 0.1f, 5.0f, 0.01f, 0.8f);
    addFloat(layout, "chorusDepth", "Chorus Depth", 0.0f, 10.0f, 0.1f, 5.0f);
    addFloat(layout, "chorusDetune", "Chorus Detune", -50.0f, 50.0f, 0.1f, 0.0f);
    addFloat(layout, "chorusMix", "Chorus Mix", 0.0f, 100.0f, 0.1f, 0.0f);
    layout.add(std::make_unique<juce::AudioParameterBool>(
        "chorusBeforeEffects", "Chorus Before Effects", false));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        "processSustain", "Process Sustain", false));
    addFloat(layout, "outputLowpass", "Output Lowpass Offset",
             -48.0f, 48.0f, 0.1f, 48.0f);
    addFloat(layout, "outputHighpass", "Output Highpass Offset",
             -48.0f, 48.0f, 0.1f, -48.0f);
    return layout;
}

int ClucKeyAudioProcessor::secondsToSamples(float seconds, double sampleRate) noexcept
{
    return seconds <= 0.0f ? 0
                           : juce::jmax(1, juce::roundToInt(seconds * sampleRate));
}

float ClucKeyAudioProcessor::trajectory(float start, float end, float timeSeconds,
                                        int ageSamples, double sampleRate) noexcept
{
    if (timeSeconds <= 0.0f)
        return end;
    const auto proportion = juce::jlimit(
        0.0f, 1.0f, static_cast<float>(ageSamples / (timeSeconds * sampleRate)));
    return start + (end - start) * proportion;
}

ClucKeyAudioProcessor::BiquadCoefficients
ClucKeyAudioProcessor::makeBiquadCoefficients(
    double cutoff, double sampleRate, bool lowpass) noexcept
{
    const auto safeSampleRate = juce::jmax(1.0, sampleRate);
    const auto maximumFrequency = juce::jmin(20000.0, safeSampleRate * 0.49);
    const auto minimumFrequency = juce::jmin(20.0, maximumFrequency);
    const auto frequency = juce::jlimit(
        minimumFrequency, maximumFrequency, cutoff);
    const auto omega = twoPi * frequency / safeSampleRate;
    const auto cosine = std::cos(omega);
    const auto alpha = std::sin(omega) / (2.0 * 0.7071067811865476);
    const auto a0 = 1.0 + alpha;
    const auto b0 = lowpass ? (1.0 - cosine) * 0.5
                            : (1.0 + cosine) * 0.5;
    const auto b1 = lowpass ? 1.0 - cosine : -(1.0 + cosine);
    const auto b2 = b0;
    return { b0 / a0, b1 / a0, b2 / a0,
             (-2.0 * cosine) / a0, (1.0 - alpha) / a0 };
}

double ClucKeyAudioProcessor::processBiquad(
    double input, BiquadState& state,
    const BiquadCoefficients& coefficients) noexcept
{
    const auto output = coefficients.b0 * input
        + coefficients.b1 * state.input1 + coefficients.b2 * state.input2
        - coefficients.a1 * state.output1 - coefficients.a2 * state.output2;
    state.input2 = state.input1;
    state.input1 = input;
    state.output2 = state.output1;
    state.output1 = output;
    return output;
}

void ClucKeyAudioProcessor::beginSegment(Voice& voice, EnvelopeStage stage,
                                         float target, int length, float curve) noexcept
{
    voice.stage = stage;
    voice.segmentStartLevel = voice.envelopeLevel;
    voice.segmentTargetLevel = target;
    voice.segmentLengthSamples = juce::jmax(0, length);
    voice.segmentPositionSamples = 0;
    voice.segmentCurve = curve;
    if (voice.segmentLengthSamples == 0)
    {
        voice.envelopeLevel = target;
        advanceEnvelopeStage(voice);
    }
}

void ClucKeyAudioProcessor::advanceEnvelopeStage(Voice& voice) noexcept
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

float ClucKeyAudioProcessor::getNextEnvelopeSample(Voice& voice) noexcept
{
    if (voice.stage == EnvelopeStage::idle)
        return 0.0f;
    ++voice.segmentPositionSamples;
    const auto proportion = juce::jlimit(
        0.0f, 1.0f, static_cast<float>(voice.segmentPositionSamples)
            / static_cast<float>(juce::jmax(1, voice.segmentLengthSamples)));
    const auto shaped = std::pow(proportion, voice.segmentCurve);
    voice.envelopeLevel = voice.segmentStartLevel
        + (voice.segmentTargetLevel - voice.segmentStartLevel) * shaped;
    if (voice.segmentPositionSamples >= voice.segmentLengthSamples)
        advanceEnvelopeStage(voice);
    return voice.envelopeLevel;
}

void ClucKeyAudioProcessor::startRelease(Voice& voice) noexcept
{
    voice.sustainHeld = false;
    if (voice.stage != EnvelopeStage::idle)
        beginSegment(voice, EnvelopeStage::release, 0.0f, voice.releaseSamples);
}

void ClucKeyAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    const auto outputChannels = getTotalNumOutputChannels();
    bitcrushing.prepare(sampleRate, samplesPerBlock, outputChannels);
    fuzz.prepare(sampleRate, samplesPerBlock, outputChannels);
    chorus.prepare(sampleRate, samplesPerBlock, outputChannels);
    for (auto& voice : voices)
        voice = Voice {};
    pitchBendValues.fill(0.0f);
    modWheelValues.fill(0.0f);
    sustainPedalDown.fill(false);
    sustainProcessingWasEnabled = false;
    for (auto& channel : midiNoteCounts)
        for (auto& note : channel)
            note.store(0, std::memory_order_relaxed);
    midiActivityRequested.store(false, std::memory_order_relaxed);
    keyboardMidiCollector.reset(sampleRate);
    keyboardMidiCollector.ensureStorageAllocated(1024);
}

void ClucKeyAudioProcessor::releaseResources() {}

#ifndef JucePlugin_PreferredChannelConfigurations
bool ClucKeyAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono()
        || output == juce::AudioChannelSet::stereo();
}
#endif

void ClucKeyAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                         juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumSamples() > 0)
        keyboardMidiCollector.removeNextBlockOfMessages(midiMessages,
                                                         buffer.getNumSamples());

    if (stopAllNotesRequested.exchange(false, std::memory_order_acq_rel))
    {
        for (auto& voice : voices)
            voice = Voice {};
        for (auto& channel : midiNoteCounts)
            for (auto& note : channel)
                note.store(0, std::memory_order_relaxed);
    }

    const auto processSustain =
        parameters.getRawParameterValue("processSustain")->load() >= 0.5f;
    if (sustainProcessingWasEnabled && !processSustain)
        for (auto& voice : voices)
            if (voice.sustainHeld)
                startRelease(voice);
    sustainProcessingWasEnabled = processSustain;

    const auto attackSamples = secondsToSamples(
        parameters.getRawParameterValue("attack")->load(), currentSampleRate);
    const auto decaySamples = secondsToSamples(
        parameters.getRawParameterValue("decay")->load(), currentSampleRate);
    const auto sustainDecaySamples = secondsToSamples(
        parameters.getRawParameterValue("sustainDecayTime")->load(), currentSampleRate);
    const auto releaseSamples = secondsToSamples(
        parameters.getRawParameterValue("release")->load(), currentSampleRate);
    const auto sustain = parameters.getRawParameterValue("sustain")->load();
    const auto sustainShape =
        parameters.getRawParameterValue("sustainDecayShape")->load();
    const auto fineTune = parameters.getRawParameterValue("fineTune")->load();
    const auto pitchRandomization =
        parameters.getRawParameterValue("pitchRandomization")->load();
    const auto glideTimeSamples = secondsToSamples(
        parameters.getRawParameterValue("glideTime")->load() * 0.001f,
        currentSampleRate);

    for (const auto metadata : midiMessages)
    {
        const auto& message = metadata.getMessage();
        const auto channelIndex = juce::jlimit(0, 15, message.getChannel() - 1);
        auto* target = static_cast<Voice*>(nullptr);
        if (message.isNoteOn() && message.getFloatVelocity() > 0.0f)
        {
            midiActivityRequested.store(true, std::memory_order_release);
            for (auto& voice : voices)
                if (voice.held && voice.stage != EnvelopeStage::idle
                    && voice.note == message.getNoteNumber()
                    && voice.channel == message.getChannel()
                    && (target == nullptr || voice.age > target->age))
                {
                    target = &voice;
                }
            const auto isRetriggeringActiveNote = target != nullptr;
            if (target == nullptr)
                for (auto& voice : voices)
                    if (voice.stage == EnvelopeStage::idle)
                    {
                        target = &voice;
                        break;
                    }
            if (target == nullptr)
                target = &*std::min_element(
                    voices.begin(), voices.end(),
                    [](const Voice& left, const Voice& right)
                    {
                        return left.age < right.age;
                    });

            const auto targetWasActive = target->stage != EnvelopeStage::idle;
            const auto retainedBodyCarrierPhase = target->bodyCarrierPhase;
            const auto retainedBodyModulatorPhase = target->bodyModulatorPhase;
            const auto retainedTineCarrierPhase = target->tineCarrierPhase;
            const auto retainedTineModulatorPhase = target->tineModulatorPhase;
            const Voice* mostRecentHeldVoice = nullptr;
            for (const auto& voice : voices)
                if (voice.held && voice.stage != EnvelopeStage::idle
                    && voice.noteFrequency > 0.0
                    && (mostRecentHeldVoice == nullptr
                        || voice.age > mostRecentHeldVoice->age))
                    mostRecentHeldVoice = &voice;
            const auto glideStartFrequency = mostRecentHeldVoice != nullptr
                ? mostRecentHeldVoice->noteFrequency : 0.0;

            const auto randomCents =
                (static_cast<double>(random.nextFloat()) * 2.0 - 1.0)
                * static_cast<double>(pitchRandomization);
            const auto targetFrequency =
                juce::MidiMessage::getMidiNoteInHertz(message.getNoteNumber())
                * std::pow(2.0, (static_cast<double>(fineTune) + randomCents) / 1200.0);
            *target = Voice {};
            if (targetWasActive)
            {
                target->bodyCarrierPhase = retainedBodyCarrierPhase;
                target->bodyModulatorPhase = retainedBodyModulatorPhase;
                target->tineCarrierPhase = retainedTineCarrierPhase;
                target->tineModulatorPhase = retainedTineModulatorPhase;
            }
            target->targetFrequency = targetFrequency;
            if (!isRetriggeringActiveNote && glideTimeSamples > 0
                && glideStartFrequency > 0.0)
            {
                target->noteFrequency = glideStartFrequency;
                target->glideSamplesRemaining = glideTimeSamples;
                target->glideRatio = std::pow(
                    targetFrequency / glideStartFrequency,
                    1.0 / static_cast<double>(glideTimeSamples));
            }
            else
                target->noteFrequency = targetFrequency;
            target->velocity = message.getFloatVelocity();
            target->note = message.getNoteNumber();
            target->channel = message.getChannel();
            target->held = true;
            target->age = ++nextVoiceAge;
            target->sustainLevel = sustain;
            target->attackSamples = attackSamples;
            target->decaySamples = decaySamples;
            target->sustainDecaySamples = sustainDecaySamples;
            target->releaseSamples = releaseSamples;
            target->sustainDecayShape = sustainShape;
            target->ageSamples = 0;
            beginSegment(*target, EnvelopeStage::attack, 1.0f, attackSamples);
        }
        else if (message.isNoteOff()
                 || (message.isNoteOn() && message.getFloatVelocity() <= 0.0f))
        {
            for (auto& voice : voices)
                if (voice.held && voice.note == message.getNoteNumber()
                    && voice.channel == message.getChannel())
                {
                    voice.held = false;
                    if (processSustain
                        && sustainPedalDown[static_cast<size_t>(channelIndex)])
                        voice.sustainHeld = true;
                    else
                        startRelease(voice);
                    break;
                }
        }
        else if (message.isAllNotesOff() || message.isAllSoundOff())
        {
            for (auto& voice : voices)
            {
                voice.held = false;
                voice.sustainHeld = false;
                if (message.isAllSoundOff())
                    voice = Voice {};
                else
                    startRelease(voice);
            }
        }
        else if (message.isController()
                 && message.getControllerNumber() == 64)
        {
            const auto pedalIsDown = message.getControllerValue() >= 64;
            auto& channelPedalDown =
                sustainPedalDown[static_cast<size_t>(channelIndex)];
            if (channelPedalDown && !pedalIsDown && processSustain)
                for (auto& voice : voices)
                    if (voice.channel == message.getChannel()
                        && voice.sustainHeld)
                        startRelease(voice);
            channelPedalDown = pedalIsDown;
        }
        else if (message.isPitchWheel())
        {
            const auto wheel = message.getPitchWheelValue();
            pitchBendValues[static_cast<size_t>(channelIndex)] =
                wheel < 8192 ? (wheel - 8192) / 8192.0f
                             : (wheel - 8192) / 8191.0f;
        }
        else if (message.isController() && message.getControllerNumber() == 1)
            modWheelValues[static_cast<size_t>(channelIndex)] =
                message.getControllerValue() / 127.0f;

        if (channelIndex >= 0 && channelIndex < 16)
        {
            if (message.isNoteOn() && message.getFloatVelocity() > 0.0f)
                midiNoteCounts[static_cast<size_t>(channelIndex)]
                             [static_cast<size_t>(message.getNoteNumber())]
                    .fetch_add(1, std::memory_order_relaxed);
            else if (message.isNoteOff()
                     || (message.isNoteOn() && message.getFloatVelocity() <= 0.0f))
            {
                auto& count = midiNoteCounts[static_cast<size_t>(channelIndex)]
                                          [static_cast<size_t>(message.getNoteNumber())];
                count.store(juce::jmax(0, count.load(std::memory_order_relaxed) - 1),
                           std::memory_order_relaxed);
            }
            else if (message.isAllNotesOff() || message.isAllSoundOff())
                for (auto& note : midiNoteCounts[static_cast<size_t>(channelIndex)])
                    note.store(0, std::memory_order_relaxed);
        }
    }

    buffer.clear();
    const auto masterLevel =
        parameters.getRawParameterValue("masterLevel")->load() * 0.01f;
    const auto bodyLevel =
        parameters.getRawParameterValue("bodyLevel")->load() * 0.01f;
    const auto tineLevel =
        parameters.getRawParameterValue("tineLevel")->load() * 0.01f;
    const auto tineModulationRatio =
        parameters.getRawParameterValue("tineRatio")->load();
    const auto bendDepth = parameters.getRawParameterValue("bendDepth")->load();
    const auto modDepth = parameters.getRawParameterValue("modDepth")->load();
    const auto bodyCarrierDistortion =
        parameters.getRawParameterValue("bodyCarrierDistortion")->load() * 0.01f;
    const auto bodyModulatorDistortion =
        parameters.getRawParameterValue("bodyModulatorDistortion")->load() * 0.01f;
    const auto tineCarrierDistortion =
        parameters.getRawParameterValue("tineCarrierDistortion")->load() * 0.01f;
    const auto tineModulatorDistortion =
        parameters.getRawParameterValue("tineModulatorDistortion")->load() * 0.01f;
    const auto tineFeedbackAmount =
        parameters.getRawParameterValue("tineFeedbackAmount")->load();
    const auto tineFeedbackLowpass =
        parameters.getRawParameterValue("tineFeedbackLowpass")->load();
    const auto bodyFeedbackAmount =
        parameters.getRawParameterValue("bodyFeedbackAmount")->load();
    const auto bodyFeedbackLowpass =
        parameters.getRawParameterValue("bodyFeedbackLowpass")->load();
    const auto outputLowpassRatio = std::pow(
        2.0, parameters.getRawParameterValue("outputLowpass")->load() / 12.0);
    const auto outputHighpassRatio = std::pow(
        2.0, parameters.getRawParameterValue("outputHighpass")->load() / 12.0);
    const auto safeFeedbackCutoff =
        juce::jmin<double>(tineFeedbackLowpass, currentSampleRate * 0.49);
    const auto feedbackFilterCoefficient =
        1.0 - std::exp(-twoPi * safeFeedbackCutoff / currentSampleRate);
    const auto safeBodyFeedbackCutoff =
        juce::jmin<double>(bodyFeedbackLowpass, currentSampleRate * 0.49);
    const auto bodyFeedbackFilterCoefficient =
        1.0 - std::exp(-twoPi * safeBodyFeedbackCutoff / currentSampleRate);
    for (auto& voice : voices)
    {
        if (voice.stage == EnvelopeStage::idle)
            continue;

        auto outputLowpass = BiquadCoefficients {};
        auto outputHighpass = BiquadCoefficients {};
        for (int sample = 0; sample < buffer.getNumSamples(); ++sample)
        {
            if (voice.glideSamplesRemaining > 0)
            {
                voice.noteFrequency *= voice.glideRatio;
                if (--voice.glideSamplesRemaining == 0)
                    voice.noteFrequency = voice.targetFrequency;
            }
            const auto midiChannelIndex = static_cast<size_t>(
                juce::jlimit(0, 15, voice.channel - 1));
            const auto modulationSemitones = std::sin(voice.vibratoPhase)
                * modDepth * modWheelValues[midiChannelIndex];
            const auto tunedFrequency = voice.noteFrequency * std::pow(
                2.0, (pitchBendValues[midiChannelIndex] * bendDepth
                      + modulationSemitones) / 12.0);
            voice.vibratoPhase = std::fmod(
                voice.vibratoPhase + twoPi * 5.0 / currentSampleRate, twoPi);

            const auto envelope = getNextEnvelopeSample(voice);
            const auto bodyRatio = trajectory(
                parameters.getRawParameterValue("bodyRatioStart")->load(),
                parameters.getRawParameterValue("bodyRatioEnd")->load(),
                parameters.getRawParameterValue("bodyRatioTime")->load(),
                voice.ageSamples, currentSampleRate);
            const auto bodyIndex = trajectory(
                parameters.getRawParameterValue("bodyIndexStart")->load(),
                parameters.getRawParameterValue("bodyIndexEnd")->load(),
                parameters.getRawParameterValue("bodyIndexTime")->load(),
                voice.ageSamples, currentSampleRate);
            const auto tineIndex = trajectory(
                parameters.getRawParameterValue("tineIndexStart")->load(),
                parameters.getRawParameterValue("tineIndexEnd")->load(),
                parameters.getRawParameterValue("tineIndexTime")->load(),
                voice.ageSamples, currentSampleRate);
            const auto tineFrequency = tunedFrequency;
            const auto bodyModFrequency = tunedFrequency * bodyRatio;
            const auto tineModFrequency = tineFrequency * tineModulationRatio;
            const auto bodyModulator = phaseDistortedSine(
                voice.bodyModulatorPhase
                    + voice.bodyFeedbackFilterState * bodyFeedbackAmount,
                bodyModulatorDistortion);
            const auto tineModulator = phaseDistortedSine(
                voice.tineModulatorPhase, tineModulatorDistortion);
            voice.bodyFeedbackFilterState += bodyFeedbackFilterCoefficient
                * (static_cast<double>(bodyModulator)
                   - voice.bodyFeedbackFilterState);
            const auto body = phaseDistortedSine(
                voice.bodyCarrierPhase + bodyModulator * bodyIndex,
                bodyCarrierDistortion);
            const auto tine = phaseDistortedSine(
                voice.tineCarrierPhase + tineModulator * tineIndex
                    + voice.tineFeedbackFilterState * tineFeedbackAmount,
                tineCarrierDistortion);
            voice.tineFeedbackFilterState += feedbackFilterCoefficient
                * (static_cast<double>(tine) - voice.tineFeedbackFilterState);
            const auto output = (body * bodyLevel + tine * tineLevel)
                * envelope * voice.velocity * masterLevel * 0.5f;

            if (sample % 16 == 0)
            {
                outputLowpass = makeBiquadCoefficients(
                    tunedFrequency * outputLowpassRatio, currentSampleRate, true);
                outputHighpass = makeBiquadCoefficients(
                    tunedFrequency * outputHighpassRatio, currentSampleRate, false);
            }

            for (int channel = 0;
                 channel < juce::jmin(
                     buffer.getNumChannels(),
                     static_cast<int>(voice.lowpassFilterStates.size()));
                 ++channel)
            {
                const auto channelIndex = static_cast<size_t>(channel);
                const auto highpassed = processBiquad(
                    output, voice.highpassFilterStates[channelIndex], outputHighpass);
                const auto filtered = processBiquad(
                    highpassed, voice.lowpassFilterStates[channelIndex], outputLowpass);
                buffer.addSample(channel, sample, static_cast<float>(filtered));
            }

            voice.bodyCarrierPhase = std::fmod(
                voice.bodyCarrierPhase + twoPi * tunedFrequency / currentSampleRate,
                twoPi);
            voice.bodyModulatorPhase = std::fmod(
                voice.bodyModulatorPhase + twoPi * bodyModFrequency / currentSampleRate,
                twoPi);
            voice.tineCarrierPhase = std::fmod(
                voice.tineCarrierPhase + twoPi * tineFrequency / currentSampleRate, twoPi);
            voice.tineModulatorPhase = std::fmod(
                voice.tineModulatorPhase + twoPi * tineModFrequency / currentSampleRate,
                twoPi);
            ++voice.ageSamples;
        }

        if (voice.stage == EnvelopeStage::idle)
            voice = Voice {};
    }

    chorus.setParameters(
        parameters.getRawParameterValue("chorusRate")->load(),
        parameters.getRawParameterValue("chorusDepth")->load(),
        parameters.getRawParameterValue("chorusDetune")->load(),
        parameters.getRawParameterValue("chorusMix")->load() * 0.01f);
    bitcrushing.setParameters(
        parameters.getRawParameterValue("bitcrushDepth")->load(),
        static_cast<int>(parameters.getRawParameterValue("bitcrushRate")->load()),
        parameters.getRawParameterValue("bitcrushMix")->load() * 0.01f);
    fuzz.setParameters(
        parameters.getRawParameterValue("fuzzDrive")->load(),
        parameters.getRawParameterValue("fuzzBias")->load() * 0.01f,
        parameters.getRawParameterValue("fuzzMix")->load() * 0.01f);
    const auto chorusBeforeEffects =
        parameters.getRawParameterValue("chorusBeforeEffects")->load() > 0.5f;
    if (chorusBeforeEffects)
        chorus.process(buffer);
    bitcrushing.process(buffer);
    fuzz.process(buffer);
    if (!chorusBeforeEffects)
        chorus.process(buffer);

    juce::ignoreUnused(decaySamples, sustainDecaySamples, releaseSamples, sustainShape);
    midiMessages.clear();
}

juce::AudioProcessorEditor* ClucKeyAudioProcessor::createEditor()
{
    return new ClucKeyAudioProcessorEditor(*this);
}

bool ClucKeyAudioProcessor::hasEditor() const { return true; }
const juce::String ClucKeyAudioProcessor::getName() const { return JucePlugin_Name; }
bool ClucKeyAudioProcessor::acceptsMidi() const { return true; }
bool ClucKeyAudioProcessor::producesMidi() const { return false; }
bool ClucKeyAudioProcessor::isMidiEffect() const { return false; }
double ClucKeyAudioProcessor::getTailLengthSeconds() const
{
    return parameters.getRawParameterValue("release")->load();
}
int ClucKeyAudioProcessor::getNumPrograms() { return 1; }
int ClucKeyAudioProcessor::getCurrentProgram() { return 0; }
void ClucKeyAudioProcessor::setCurrentProgram(int index) { juce::ignoreUnused(index); }
const juce::String ClucKeyAudioProcessor::getProgramName(int index)
{
    juce::ignoreUnused(index);
    return {};
}
void ClucKeyAudioProcessor::changeProgramName(int index, const juce::String& name)
{
    juce::ignoreUnused(index, name);
}
void ClucKeyAudioProcessor::getStateInformation(juce::MemoryBlock& destination)
{
    if (const auto state = parameters.copyState().createXml())
        copyXmlToBinary(*state, destination);
}
void ClucKeyAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (const auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(parameters.state.getType()))
            parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

bool ClucKeyAudioProcessor::savePreset(
    const juce::File& file, juce::String& errorMessage)
{
    const auto xml = parameters.copyState().createXml();
    if (xml == nullptr)
    {
        errorMessage = "Could not create preset data.";
        return false;
    }

    if (!file.replaceWithText(xml->toString()))
    {
        errorMessage = "Could not write the preset file.";
        return false;
    }

    errorMessage.clear();
    return true;
}

bool ClucKeyAudioProcessor::loadPreset(
    const juce::File& file, juce::String& errorMessage)
{
    const auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr)
    {
        errorMessage = "The selected file is not valid preset XML.";
        return false;
    }

    if (!xml->hasTagName(parameters.state.getType()))
    {
        errorMessage = "The selected file is not a ClucKey preset.";
        return false;
    }

    auto newState = juce::ValueTree::fromXml(*xml);
    if (!newState.isValid())
    {
        errorMessage = "The preset data could not be loaded.";
        return false;
    }

    parameters.replaceState(newState);
    errorMessage.clear();
    return true;
}

void ClucKeyAudioProcessor::enqueueKeyboardMidiMessage(const juce::MidiMessage& message)
{
    auto timedMessage = message;
    timedMessage.setTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001);
    keyboardMidiCollector.addMessageToQueue(timedMessage);
}
std::array<bool, 128> ClucKeyAudioProcessor::getActiveMidiNotes() const noexcept
{
    std::array<bool, 128> active {};
    for (size_t note = 0; note < active.size(); ++note)
        for (const auto& channel : midiNoteCounts)
            if (channel[note].load(std::memory_order_relaxed) > 0)
            {
                active[note] = true;
                break;
            }
    return active;
}
void ClucKeyAudioProcessor::stopAllNotes() noexcept
{
    stopAllNotesRequested.store(true, std::memory_order_release);
}

bool ClucKeyAudioProcessor::consumeMidiActivity() noexcept
{
    return midiActivityRequested.exchange(false, std::memory_order_acq_rel);
}

void ClucKeyAudioProcessor::randomizeParameters()
{
    juce::Random randomizer;
    for (auto* parameter : getParameters())
        if (auto* rangedParameter = dynamic_cast<juce::RangedAudioParameter*>(parameter))
            rangedParameter->setValueNotifyingHost(randomizer.nextFloat());
}

void ClucKeyAudioProcessor::randomizeOscillatorsAndFm()
{
    randomizeParameterGroup(parameters, {
        "bodyLevel", "bodyRatioStart", "bodyRatioEnd", "bodyRatioTime",
        "bodyIndexStart", "bodyIndexEnd", "bodyIndexTime",
        "bodyFeedbackAmount", "bodyFeedbackLowpass",
        "bodyCarrierDistortion", "bodyModulatorDistortion",
        "tineLevel", "tineRatio",
        "tineIndexStart", "tineIndexEnd", "tineIndexTime",
        "tineFeedbackAmount", "tineFeedbackLowpass",
        "tineCarrierDistortion", "tineModulatorDistortion"
    });
}

void ClucKeyAudioProcessor::randomizeAdsr()
{
    randomizeParameterGroup(parameters, {
        "attack", "decay", "sustain", "sustainDecayTime",
        "sustainDecayShape", "release"
    });
}

void ClucKeyAudioProcessor::randomizeEffects()
{
    randomizeParameterGroup(parameters, {
        "bitcrushDepth", "bitcrushRate", "bitcrushMix",
        "fuzzDrive", "fuzzBias", "fuzzMix",
        "chorusRate", "chorusDepth", "chorusDetune", "chorusMix",
        "chorusBeforeEffects", "outputLowpass", "outputHighpass"
    });
}

void ClucKeyAudioProcessor::resetParameters()
{
    for (auto* parameter : getParameters())
        if (auto* rangedParameter = dynamic_cast<juce::RangedAudioParameter*>(parameter))
            parameter->setValueNotifyingHost(rangedParameter->getDefaultValue());
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ClucKeyAudioProcessor();
}
