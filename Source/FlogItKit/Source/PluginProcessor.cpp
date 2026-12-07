#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>

FlogItKitAudioProcessor::FlogItKitAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor(BusesProperties()
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
#else
    :
#endif
      parameters(*this, nullptr, "Parameters", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout
FlogItKitAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    const auto addFloat = [&layout](const juce::String& id, const juce::String& name,
                                    juce::NormalisableRange<float> range, float value)
    {
        layout.add(std::make_unique<juce::AudioParameterFloat>(
            id, name, range, value));
    };
    const auto addInt = [&layout](const juce::String& id, const juce::String& name,
                                  int minimum, int maximum, int value)
    {
        layout.add(std::make_unique<juce::AudioParameterInt>(
            id, name, minimum, maximum, value));
    };
    const auto addBool = [&layout](const juce::String& id, const juce::String& name,
                                   bool value)
    {
        layout.add(std::make_unique<juce::AudioParameterBool>(id, name, value));
    };

    addFloat("kickPitchStart", "Kick Pitch Start",
        juce::NormalisableRange<float>(40.0f, 300.0f, 0.1f, 0.5f), 160.0f);
    addFloat("kickBodyPitch", "Kick Body Pitch",
        juce::NormalisableRange<float>(25.0f, 100.0f, 0.1f, 0.5f), 50.0f);
    addFloat("kickSweepTime", "Kick Sweep Time",
        juce::NormalisableRange<float>(1.0f, 200.0f, 0.1f, 0.5f), 45.0f);
    addFloat("kickSweepCurve", "Kick Sweep Curve",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 35.0f);
    addFloat("kickDecay", "Kick Decay",
        juce::NormalisableRange<float>(0.05f, 3.5f, 0.01f, 0.5f), 0.6f);
    addFloat("kickClickAmount", "Kick Click Amount",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 16.5f);
    addFloat("kickClickTone", "Kick Click Tone",
        juce::NormalisableRange<float>(500.0f, 12000.0f, 1.0f, 0.35f), 6000.0f);
    addFloat("kickClickDecay", "Kick Click Decay",
        juce::NormalisableRange<float>(1.0f, 100.0f, 0.1f, 0.5f), 8.0f);
    addFloat("kickDrive", "Kick Drive",
        juce::NormalisableRange<float>(0.0f, 24.0f, 0.1f), 6.0f);
    addFloat("kickOutput", "Kick Output",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 80.0f);
    addInt("kickTriggerPitch", "Kick MIDI Trigger Pitch", 0, 127, 36);
    addBool("kickRespondToAllPitches", "Kick Respond to All Pitches", false);
    addInt("kickHomePitch", "Kick Home Pitch", 0, 127, 36);

    addFloat("snareBodyLevel", "Snare Body Level",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 32.0f);
    addFloat("snareBodyPitch", "Snare Body Pitch",
        juce::NormalisableRange<float>(40.0f, 400.0f, 0.1f, 0.5f), 72.8f);
    addFloat("snarePitchDrop", "Snare Pitch Drop",
        juce::NormalisableRange<float>(0.0f, 48.0f, 0.1f), 36.1f);
    addFloat("snarePitchDropTime", "Snare Pitch Drop Time",
        juce::NormalisableRange<float>(1.0f, 100.0f, 0.1f, 0.5f), 8.3f);
    addFloat("snareBodyAttack", "Snare Body Attack",
        juce::NormalisableRange<float>(0.02f, 10.0f, 0.01f, 0.5f), 0.06f);
    addFloat("snareBodyDecay", "Snare Body Decay",
        juce::NormalisableRange<float>(20.0f, 500.0f, 0.1f, 0.5f), 20.6f);
    addFloat("snareUpperModeLevel", "Snare Upper Mode Level",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 35.0f);
    addFloat("snareNoiseLevel", "Snare Noise Level",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 10.0f);
    addFloat("snareNoiseAttack", "Snare Noise Attack",
        juce::NormalisableRange<float>(0.02f, 30.0f, 0.01f, 0.5f), 0.15f);
    addFloat("snareNoiseDecay", "Snare Noise Decay",
        juce::NormalisableRange<float>(5.0f, 500.0f, 0.1f, 0.5f), 65.0f);
    addFloat("snareNoiseSustain", "Snare Noise Sustain",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.5f);
    addFloat("snareNoiseSustainTime", "Snare Noise Sustain Time",
        juce::NormalisableRange<float>(0.0f, 50.0f, 0.1f), 3.7f);
    addFloat("snareNoiseRelease", "Snare Noise Release",
        juce::NormalisableRange<float>(2.0f, 500.0f, 0.1f, 0.5f), 9.8f);
    addFloat("snareFilterOneFrequency", "Snare Filter 1 Frequency",
        juce::NormalisableRange<float>(500.0f, 12000.0f, 1.0f, 0.35f), 1131.0f);
    addFloat("snareFilterOneQ", "Snare Filter 1 Resonance",
        juce::NormalisableRange<float>(0.5f, 20.0f, 0.01f, 0.5f), 6.53f);
    addFloat("snareFilterTwoFrequency", "Snare Filter 2 Frequency",
        juce::NormalisableRange<float>(1000.0f, 16000.0f, 1.0f, 0.35f), 1501.0f);
    addFloat("snareFilterTwoQ", "Snare Filter 2 Resonance",
        juce::NormalisableRange<float>(0.5f, 20.0f, 0.01f, 0.5f), 2.93f);
    addFloat("snareNoiseLowPass", "Snare Noise Low-Pass",
        juce::NormalisableRange<float>(1000.0f, 18000.0f, 1.0f, 0.35f), 1685.0f);
    addFloat("snareImpactSensitivity", "Snare Impact Sensitivity",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f);
    addFloat("snareDrive", "Snare Drive",
        juce::NormalisableRange<float>(0.0f, 36.0f, 0.1f), 18.3f);
    addFloat("snareOutput", "Snare Output",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 80.0f);
    addFloat("snareMasterPitch", "Snare Master Pitch",
        juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f), 5.1f);
    addInt("snareTriggerPitch", "Snare MIDI Trigger Pitch", 0, 127, 38);
    addBool("snareRespondToAllPitches", "Snare Respond to All Pitches", false);
    addInt("snareHomePitch", "Snare Home Pitch", 0, 127, 38);

    addFloat("hatNoiseLevel", "Hat Noise Level",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 55.0f);
    addFloat("hatNoiseTone", "Hat Noise Tone",
        juce::NormalisableRange<float>(1500.0f, 16000.0f, 1.0f, 0.5f), 8500.0f);
    addFloat("hatClosedDecay", "Closed Hat Decay",
        juce::NormalisableRange<float>(30.0f, 700.0f, 0.1f, 0.5f), 150.0f);
    addFloat("hatOpenDecay", "Open Hat Decay",
        juce::NormalisableRange<float>(100.0f, 3000.0f, 1.0f, 0.5f), 1100.0f);
    addFloat("hatDrive", "Hat Drive",
        juce::NormalisableRange<float>(0.0f, 24.0f, 0.1f), 4.0f);
    addFloat("hatOutput", "Hat Output",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 80.0f);
    addInt("hatClosedTriggerPitch", "Closed Hat MIDI Pitch", 0, 127, 42);
    addInt("hatOpenTriggerPitch", "Open Hat MIDI Pitch", 0, 127, 46);
    addBool("hatRespondToAllPitches", "Hat Respond to All Pitches", false);
    addInt("hatHomePitch", "Hat Home Pitch", 0, 127, 42);

    addInt("cymbalResonatorCount", "Cymbal Resonator Count", 8, 64, 40);
    addFloat("cymbalFrequencyLow", "Cymbal Resonator Low",
        juce::NormalisableRange<float>(100.0f, 6000.0f, 1.0f, 0.4f), 1575.0f);
    addFloat("cymbalFrequencyHigh", "Cymbal Resonator High",
        juce::NormalisableRange<float>(2000.0f, 20000.0f, 1.0f, 0.4f), 3666.0f);
    addFloat("cymbalResonatorDecay", "Cymbal Resonator Decay",
        juce::NormalisableRange<float>(0.2f, 12.0f, 0.01f, 0.5f), 0.25f);
    addFloat("cymbalResonatorDecayMultiplier",
        "Cymbal Resonator Decay Multiplier",
        juce::NormalisableRange<float>(0.1f, 4.0f, 0.01f, 0.5f), 0.28f);
    addFloat("cymbalResonatorLevel", "Cymbal Resonator Level",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 6.0f);
    addFloat("cymbalBuildTime", "Cymbal Brightness Build",
        juce::NormalisableRange<float>(0.0f, 1000.0f, 0.1f, 0.5f), 120.0f);
    addFloat("cymbalNoiseDecay", "Cymbal Noise Decay",
        juce::NormalisableRange<float>(0.2f, 12.0f, 0.01f, 0.5f), 3.2f);
    addFloat("cymbalOverallDecay", "Cymbal Overall Decay",
        juce::NormalisableRange<float>(0.1f, 20.0f, 0.01f, 0.5f), 3.51f);
    addFloat("cymbalDecayShape", "Cymbal Decay Shape",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 33.8f);
    addFloat("cymbalLowPassStart", "Cymbal LP Start",
        juce::NormalisableRange<float>(500.0f, 10000.0f, 1.0f, 0.4f), 2000.0f);
    addFloat("cymbalLowPassPeak", "Cymbal LP Peak",
        juce::NormalisableRange<float>(2000.0f, 20000.0f, 1.0f, 0.4f), 16000.0f);
    addFloat("cymbalLowPassEnd", "Cymbal LP End",
        juce::NormalisableRange<float>(500.0f, 18000.0f, 1.0f, 0.4f), 3500.0f);
    addFloat("cymbalShimmer", "Cymbal Shimmer",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f);
    addFloat("cymbalImpact", "Cymbal Stick Impact",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 42.0f);
    addFloat("cymbalVelocitySensitivity", "Cymbal Velocity Response",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f);
    addFloat("cymbalRandomness", "Cymbal Randomness",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f);
    addInt("cymbalNoiseSeed", "Cymbal Noise Seed", 0, 65535, 47851);
    addFloat("cymbalDrive", "Cymbal Drive",
        juce::NormalisableRange<float>(0.0f, 18.0f, 0.1f), 4.6f);
    addFloat("cymbalOutput", "Cymbal Output",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 98.0f);
    addInt("cymbalTriggerPitch", "Cymbal MIDI Trigger Pitch", 0, 127, 49);
    addBool("cymbalRespondToAllPitches", "Cymbal Respond to All Pitches", false);
    addInt("cymbalHomePitch", "Cymbal Home Pitch", 0, 127, 49);

    return layout;
}

void FlogItKitAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    const auto preparedSamples = juce::jmax(1, samplesPerBlock);
    instrumentBuffer.setSize(2, preparedSamples, false, false, true);
    for (auto& midi : instrumentMidi)
        midi.clear();
    keyboardMidiCollector.reset(sampleRate);
    keyboardMidiCollector.ensureStorageAllocated(1024);
    for (auto& channel : midiNoteCounts)
        for (auto& noteCount : channel)
            noteCount.store(0, std::memory_order_relaxed);
    kickDsp.prepare(sampleRate, parameters.getRawParameterValue("kickOutput")->load());
    snareDsp.prepare(sampleRate, parameters.getRawParameterValue("snareOutput")->load());
    hatDsp.prepare(sampleRate, parameters.getRawParameterValue("hatOutput")->load());
    cymbalDsp.prepare(sampleRate, parameters.getRawParameterValue("cymbalOutput")->load());
}

void FlogItKitAudioProcessor::releaseResources()
{
    kickDsp.reset();
    snareDsp.reset();
    hatDsp.reset();
    cymbalDsp.reset();
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool FlogItKitAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto output = layouts.getMainOutputChannelSet();
    return output == juce::AudioChannelSet::mono()
        || output == juce::AudioChannelSet::stereo();
}
#endif

void FlogItKitAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    const auto numSamples = buffer.getNumSamples();
    if (numSamples > 0)
        keyboardMidiCollector.removeNextBlockOfMessages(midiMessages, numSamples);
    if (instrumentBuffer.getNumChannels() != buffer.getNumChannels()
        || instrumentBuffer.getNumSamples() != numSamples)
        instrumentBuffer.setSize(buffer.getNumChannels(), numSamples, false, false, true);
    buffer.clear();

    for (auto& midi : instrumentMidi)
    {
        midi.clear();
        midi.addEvents(midiMessages, 0, numSamples, 0);
    }

    for (const auto metadata : midiMessages)
    {
        const auto& message = metadata.getMessage();
        if (message.isNoteOn() && message.getFloatVelocity() > 0.0f)
            midiActivityRequested.store(true, std::memory_order_release);

        const auto channelIndex = message.getChannel() - 1;
        if (channelIndex < 0 || channelIndex >= static_cast<int>(midiNoteCounts.size()))
            continue;

        auto& channelNotes = midiNoteCounts[static_cast<size_t>(channelIndex)];
        if (message.isNoteOn() && message.getFloatVelocity() > 0.0f)
        {
            auto& count = channelNotes[static_cast<size_t>(message.getNoteNumber())];
            count.store(count.load(std::memory_order_relaxed) + 1,
                       std::memory_order_relaxed);
        }
        else if (message.isNoteOff()
                 || (message.isNoteOn() && message.getFloatVelocity() <= 0.0f))
        {
            auto& count = channelNotes[static_cast<size_t>(message.getNoteNumber())];
            count.store(juce::jmax(0, count.load(std::memory_order_relaxed) - 1),
                       std::memory_order_relaxed);
        }
        else if (message.isAllNotesOff() || message.isAllSoundOff())
        {
            for (auto& count : channelNotes)
                count.store(0, std::memory_order_relaxed);
        }
    }

    auto allPitchesInstrument = -1;
    const std::array<const char*, 4> respondToAllPitchesIds {
        "kickRespondToAllPitches", "snareRespondToAllPitches",
        "hatRespondToAllPitches", "cymbalRespondToAllPitches"
    };
    for (size_t index = 0; index < respondToAllPitchesIds.size(); ++index)
    {
        if (parameters.getRawParameterValue(respondToAllPitchesIds[index])->load() > 0.5f)
        {
            allPitchesInstrument = static_cast<int>(index);
            break;
        }
    }

    const auto mixInstrument = [this, &buffer, numSamples]()
    {
        for (int channel = 0; channel < buffer.getNumChannels(); ++channel)
            buffer.addFrom(channel, 0, instrumentBuffer, channel, 0, numSamples);
    };

    drumdsp::FlogItDSP::Parameters kick;
    kick.pitchStart = parameters.getRawParameterValue("kickPitchStart")->load();
    kick.bodyPitch = parameters.getRawParameterValue("kickBodyPitch")->load();
    kick.sweepTimeMs = parameters.getRawParameterValue("kickSweepTime")->load();
    kick.sweepCurvePercent = parameters.getRawParameterValue("kickSweepCurve")->load();
    kick.decaySeconds = parameters.getRawParameterValue("kickDecay")->load();
    kick.clickAmountPercent = parameters.getRawParameterValue("kickClickAmount")->load();
    kick.clickToneHz = parameters.getRawParameterValue("kickClickTone")->load();
    kick.clickDecayMs = parameters.getRawParameterValue("kickClickDecay")->load();
    kick.driveDb = parameters.getRawParameterValue("kickDrive")->load();
    kick.outputPercent = parameters.getRawParameterValue("kickOutput")->load();
    kick.triggerPitch = static_cast<int>(
        parameters.getRawParameterValue("kickTriggerPitch")->load());
    kick.homePitch = static_cast<int>(
        parameters.getRawParameterValue("kickHomePitch")->load());
    kick.respondToAllPitches =
        parameters.getRawParameterValue("kickRespondToAllPitches")->load() > 0.5f;
    if (allPitchesInstrument < 0 || allPitchesInstrument == 0)
    {
        kickDsp.process(instrumentBuffer, instrumentMidi[0], kick,
                        stopKickRequested.exchange(false, std::memory_order_acq_rel));
        mixInstrument();
    }
    else
    {
        stopKickRequested.store(false, std::memory_order_release);
        kickDsp.reset();
    }

    drumdsp::PeckItDSP::Parameters snare;
    snare.bodyLevelPercent = parameters.getRawParameterValue("snareBodyLevel")->load();
    snare.bodyPitchHz = parameters.getRawParameterValue("snareBodyPitch")->load();
    snare.pitchDropSemitones = parameters.getRawParameterValue("snarePitchDrop")->load();
    snare.pitchDropTimeMs =
        parameters.getRawParameterValue("snarePitchDropTime")->load();
    snare.bodyAttackMs = parameters.getRawParameterValue("snareBodyAttack")->load();
    snare.bodyDecayMs = parameters.getRawParameterValue("snareBodyDecay")->load();
    snare.upperModeLevelPercent =
        parameters.getRawParameterValue("snareUpperModeLevel")->load();
    snare.noiseLevelPercent = parameters.getRawParameterValue("snareNoiseLevel")->load();
    snare.noiseAttackMs = parameters.getRawParameterValue("snareNoiseAttack")->load();
    snare.noiseDecayMs = parameters.getRawParameterValue("snareNoiseDecay")->load();
    snare.noiseSustainPercent =
        parameters.getRawParameterValue("snareNoiseSustain")->load();
    snare.noiseSustainTimeMs =
        parameters.getRawParameterValue("snareNoiseSustainTime")->load();
    snare.noiseReleaseMs = parameters.getRawParameterValue("snareNoiseRelease")->load();
    snare.filterOneFrequencyHz =
        parameters.getRawParameterValue("snareFilterOneFrequency")->load();
    snare.filterOneQ = parameters.getRawParameterValue("snareFilterOneQ")->load();
    snare.filterTwoFrequencyHz =
        parameters.getRawParameterValue("snareFilterTwoFrequency")->load();
    snare.filterTwoQ = parameters.getRawParameterValue("snareFilterTwoQ")->load();
    snare.noiseLowPassHz =
        parameters.getRawParameterValue("snareNoiseLowPass")->load();
    snare.impactSensitivityPercent =
        parameters.getRawParameterValue("snareImpactSensitivity")->load();
    snare.driveDb = parameters.getRawParameterValue("snareDrive")->load();
    snare.outputPercent = parameters.getRawParameterValue("snareOutput")->load();
    snare.masterPitchSemitones =
        parameters.getRawParameterValue("snareMasterPitch")->load();
    snare.triggerPitch = static_cast<int>(
        parameters.getRawParameterValue("snareTriggerPitch")->load());
    snare.homePitch = static_cast<int>(
        parameters.getRawParameterValue("snareHomePitch")->load());
    snare.respondToAllPitches =
        parameters.getRawParameterValue("snareRespondToAllPitches")->load() > 0.5f;
    if (allPitchesInstrument < 0 || allPitchesInstrument == 1)
    {
        if (stopSnareRequested.exchange(false, std::memory_order_acq_rel))
            snareDsp.reset();
        snareDsp.process(instrumentBuffer, instrumentMidi[1], snare);
        mixInstrument();
    }
    else
    {
        stopSnareRequested.store(false, std::memory_order_release);
        snareDsp.reset();
    }

    drumdsp::FlapItDSP::Parameters hats;
    hats.noiseLevelPercent = parameters.getRawParameterValue("hatNoiseLevel")->load();
    hats.noiseToneHz = parameters.getRawParameterValue("hatNoiseTone")->load();
    hats.closedDecayMs = parameters.getRawParameterValue("hatClosedDecay")->load();
    hats.openDecayMs = parameters.getRawParameterValue("hatOpenDecay")->load();
    hats.driveDb = parameters.getRawParameterValue("hatDrive")->load();
    hats.outputPercent = parameters.getRawParameterValue("hatOutput")->load();
    hats.closedTriggerPitch = static_cast<int>(
        parameters.getRawParameterValue("hatClosedTriggerPitch")->load());
    hats.openTriggerPitch = static_cast<int>(
        parameters.getRawParameterValue("hatOpenTriggerPitch")->load());
    hats.homePitch = static_cast<int>(
        parameters.getRawParameterValue("hatHomePitch")->load());
    hats.respondToAllPitches =
        parameters.getRawParameterValue("hatRespondToAllPitches")->load() > 0.5f;
    if (allPitchesInstrument < 0 || allPitchesInstrument == 2)
    {
        hatDsp.process(instrumentBuffer, instrumentMidi[2], hats,
                       stopHatsRequested.exchange(false, std::memory_order_acq_rel));
        mixInstrument();
    }
    else
    {
        stopHatsRequested.store(false, std::memory_order_release);
        hatDsp.reset();
    }

    drumdsp::SmashItDSP::Parameters cymbal;
    cymbal.resonatorCount = static_cast<int>(
        parameters.getRawParameterValue("cymbalResonatorCount")->load());
    cymbal.frequencyLowHz =
        parameters.getRawParameterValue("cymbalFrequencyLow")->load();
    cymbal.frequencyHighHz =
        parameters.getRawParameterValue("cymbalFrequencyHigh")->load();
    cymbal.resonatorDecaySeconds =
        parameters.getRawParameterValue("cymbalResonatorDecay")->load();
    cymbal.resonatorDecayMultiplier =
        parameters.getRawParameterValue("cymbalResonatorDecayMultiplier")->load();
    cymbal.resonatorLevelPercent =
        parameters.getRawParameterValue("cymbalResonatorLevel")->load();
    cymbal.buildTimeMs = parameters.getRawParameterValue("cymbalBuildTime")->load();
    cymbal.noiseDecaySeconds =
        parameters.getRawParameterValue("cymbalNoiseDecay")->load();
    cymbal.overallDecaySeconds =
        parameters.getRawParameterValue("cymbalOverallDecay")->load();
    cymbal.decayShapePercent =
        parameters.getRawParameterValue("cymbalDecayShape")->load();
    cymbal.lowPassStartHz =
        parameters.getRawParameterValue("cymbalLowPassStart")->load();
    cymbal.lowPassPeakHz =
        parameters.getRawParameterValue("cymbalLowPassPeak")->load();
    cymbal.lowPassEndHz =
        parameters.getRawParameterValue("cymbalLowPassEnd")->load();
    cymbal.shimmerPercent = parameters.getRawParameterValue("cymbalShimmer")->load();
    cymbal.impactPercent = parameters.getRawParameterValue("cymbalImpact")->load();
    cymbal.velocitySensitivityPercent =
        parameters.getRawParameterValue("cymbalVelocitySensitivity")->load();
    cymbal.randomnessPercent =
        parameters.getRawParameterValue("cymbalRandomness")->load();
    cymbal.noiseSeed = static_cast<int>(
        parameters.getRawParameterValue("cymbalNoiseSeed")->load());
    cymbal.driveDb = parameters.getRawParameterValue("cymbalDrive")->load();
    cymbal.outputPercent = parameters.getRawParameterValue("cymbalOutput")->load();
    cymbal.triggerPitch = static_cast<int>(
        parameters.getRawParameterValue("cymbalTriggerPitch")->load());
    cymbal.homePitch = static_cast<int>(
        parameters.getRawParameterValue("cymbalHomePitch")->load());
    cymbal.respondToAllPitches =
        parameters.getRawParameterValue("cymbalRespondToAllPitches")->load() > 0.5f;
    if (allPitchesInstrument < 0 || allPitchesInstrument == 3)
    {
        cymbalDsp.process(instrumentBuffer, instrumentMidi[3], cymbal,
                          stopCymbalRequested.exchange(false, std::memory_order_acq_rel));
        mixInstrument();
    }
    else
    {
        stopCymbalRequested.store(false, std::memory_order_release);
        cymbalDsp.reset();
    }

    midiMessages.clear();
}

juce::AudioProcessorEditor* FlogItKitAudioProcessor::createEditor()
{
    return new FlogItKitAudioProcessorEditor(*this);
}

bool FlogItKitAudioProcessor::hasEditor() const { return true; }
const juce::String FlogItKitAudioProcessor::getName() const { return JucePlugin_Name; }
bool FlogItKitAudioProcessor::acceptsMidi() const
{
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}
bool FlogItKitAudioProcessor::producesMidi() const { return false; }
bool FlogItKitAudioProcessor::isMidiEffect() const { return false; }

double FlogItKitAudioProcessor::getTailLengthSeconds() const
{
    const auto snareBody =
        parameters.getRawParameterValue("snareBodyDecay")->load() * 0.001;
    const auto snareNoise =
        (parameters.getRawParameterValue("snareNoiseAttack")->load()
         + parameters.getRawParameterValue("snareNoiseDecay")->load()
         + parameters.getRawParameterValue("snareNoiseSustainTime")->load()
         + parameters.getRawParameterValue("snareNoiseRelease")->load()) * 0.001;
    return std::max({
        static_cast<double>(parameters.getRawParameterValue("kickDecay")->load()),
        snareBody,
        snareNoise,
        parameters.getRawParameterValue("hatOpenDecay")->load() * 0.001,
        static_cast<double>(
            parameters.getRawParameterValue("cymbalOverallDecay")->load()) });
}

int FlogItKitAudioProcessor::getNumPrograms() { return 1; }
int FlogItKitAudioProcessor::getCurrentProgram() { return 0; }
void FlogItKitAudioProcessor::setCurrentProgram(int index) { juce::ignoreUnused(index); }
const juce::String FlogItKitAudioProcessor::getProgramName(int index)
{
    juce::ignoreUnused(index);
    return {};
}
void FlogItKitAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void FlogItKitAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (const auto xml = parameters.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void FlogItKitAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (const auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(parameters.state.getType()))
            parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

void FlogItKitAudioProcessor::stopAllNotes() noexcept
{
    stopKickRequested.store(true, std::memory_order_release);
    stopSnareRequested.store(true, std::memory_order_release);
    stopHatsRequested.store(true, std::memory_order_release);
    stopCymbalRequested.store(true, std::memory_order_release);
}

bool FlogItKitAudioProcessor::consumeMidiActivity() noexcept
{
    return midiActivityRequested.exchange(false, std::memory_order_acq_rel);
}

void FlogItKitAudioProcessor::enqueueKeyboardMidiMessage(
    const juce::MidiMessage& message)
{
    auto timedMessage = message;
    timedMessage.setTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001);
    keyboardMidiCollector.addMessageToQueue(timedMessage);
}

std::array<bool, 128> FlogItKitAudioProcessor::getActiveMidiNotes() const noexcept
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

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new FlogItKitAudioProcessor();
}
