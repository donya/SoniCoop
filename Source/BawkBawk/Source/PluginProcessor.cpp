#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "../../Effects/Source/TempoSync.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr double maximumDelaySeconds = 18.0;
    constexpr float maximumFeedbackPercent = 95.0f;
    constexpr int quarterNoteDivisionIndex = 6;
}

BawkBawkAudioProcessor::BawkBawkAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
#else
    :
#endif
      parameters(*this, nullptr, "Parameters", createParameterLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout
BawkBawkAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterBool>(
        "useHostTempo", "Use DAW Tempo", true));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "manualTempo", "Manual Tempo",
        juce::NormalisableRange<float>(20.0f, 300.0f, 0.1f, 0.5f), 120.0f));

    const auto divisions = JuceTest1::TempoSync::getDivisionNames();
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "leftDivision", "Left Initial Delay Division", divisions,
        quarterNoteDivisionIndex));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "rightDivision", "Right Initial Delay Division", divisions,
        quarterNoteDivisionIndex));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "leftRepeatDivision", "Left Repeat Delay Division", divisions,
        quarterNoteDivisionIndex));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "rightRepeatDivision", "Right Repeat Delay Division", divisions,
        quarterNoteDivisionIndex));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        "lockStereo", "Lock Stereo", false));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "leftPan", "Left Delay Pan",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), -100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "rightPan", "Right Delay Pan",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "leftFeedback", "Left Delay Feedback",
        juce::NormalisableRange<float>(0.0f, maximumFeedbackPercent, 0.1f), 35.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "rightFeedback", "Right Delay Feedback",
        juce::NormalisableRange<float>(0.0f, maximumFeedbackPercent, 0.1f), 35.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Dry Wet Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 35.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "masterVolume", "Master Volume",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    return layout;
}

void BawkBawkAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused(samplesPerBlock);
    currentSampleRate = sampleRate;
    const auto bufferLength = juce::jmax(
        4, juce::roundToInt(static_cast<float>(sampleRate * maximumDelaySeconds)) + 4);
    delayBuffer.setSize(4, bufferLength);
    delayBuffer.clear();
    writePosition = 0;

    const auto manualBpm = parameters.getRawParameterValue("manualTempo")->load();
    const auto lockStereo = parameters.getRawParameterValue("lockStereo")->load() > 0.5f;
    for (size_t channel = 0; channel < 2; ++channel)
    {
        const auto settingsChannel = lockStereo ? size_t(0) : channel;
        const auto prefix = settingsChannel == 0 ? "left" : "right";
        const auto initialDivision = juce::roundToInt(
            parameters.getRawParameterValue((juce::String(prefix) + "Division")
                .getCharPointer())->load());
        const auto repeatDivision = juce::roundToInt(
            parameters.getRawParameterValue((juce::String(prefix) + "RepeatDivision")
                .getCharPointer())->load());
        const auto initialMilliseconds = JuceTest1::TempoSync::getDelayMilliseconds(
            manualBpm, initialDivision);
        const auto repeatMilliseconds = JuceTest1::TempoSync::getDelayMilliseconds(
            manualBpm, repeatDivision);
        initialDelaySamples[channel].reset(sampleRate, 0.03);
        initialDelaySamples[channel].setCurrentAndTargetValue(static_cast<float>(
            initialMilliseconds * sampleRate * 0.001));
        repeatDelaySamples[channel].reset(sampleRate, 0.03);
        repeatDelaySamples[channel].setCurrentAndTargetValue(static_cast<float>(
            repeatMilliseconds * sampleRate * 0.001));

        feedback[channel].reset(sampleRate, 0.02);
        feedback[channel].setCurrentAndTargetValue(
            parameters.getRawParameterValue((juce::String(prefix) + "Feedback")
                .getCharPointer())->load() * 0.01f);
        pan[channel].reset(sampleRate, 0.02);
        const auto panValue = lockStereo
            ? (channel == 0 ? -100.0f : 100.0f)
            : parameters.getRawParameterValue((juce::String(prefix) + "Pan")
                .getCharPointer())->load();
        pan[channel].setCurrentAndTargetValue(panValue);
    }

    mix.reset(sampleRate, 0.02);
    mix.setCurrentAndTargetValue(parameters.getRawParameterValue("mix")->load() * 0.01f);
    masterGain.reset(sampleRate, 0.02);
    masterGain.setCurrentAndTargetValue(
        parameters.getRawParameterValue("masterVolume")->load() * 0.01f);
    currentTempoBpm.store(manualBpm);
    hostTempoActive.store(false);
}

void BawkBawkAudioProcessor::releaseResources()
{
    delayBuffer.setSize(0, 0);
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool BawkBawkAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    return input == output
        && (input == juce::AudioChannelSet::mono()
            || input == juce::AudioChannelSet::stereo());
}
#endif

void BawkBawkAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                          juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused(midiMessages);

    const auto inputChannels = getTotalNumInputChannels();
    const auto outputChannels = getTotalNumOutputChannels();
    const auto numSamples = buffer.getNumSamples();
    for (int channel = inputChannels; channel < outputChannels; ++channel)
        buffer.clear(channel, 0, numSamples);

    if (delayBuffer.getNumSamples() <= 2 || inputChannels == 0)
        return;

    const auto manualBpm = parameters.getRawParameterValue("manualTempo")->load();
    const auto useHostTempo = parameters.getRawParameterValue("useHostTempo")->load() > 0.5f;
    const auto tempo = useHostTempo
        ? JuceTest1::TempoSync::getTempoForCurrentBlock(*this, manualBpm)
        : JuceTest1::TempoSync::TempoInfo { manualBpm, false };
    currentTempoBpm.store(static_cast<float>(tempo.bpm));
    hostTempoActive.store(tempo.suppliedByHost);

    const auto maximumDelaySamples = static_cast<float>(delayBuffer.getNumSamples() - 2);
    const auto lockStereo = parameters.getRawParameterValue("lockStereo")->load() > 0.5f;
    for (size_t channel = 0; channel < 2; ++channel)
    {
        const auto settingsChannel = lockStereo ? size_t(0) : channel;
        const auto prefix = settingsChannel == 0 ? "left" : "right";
        const auto initialDivision = juce::roundToInt(
            parameters.getRawParameterValue((juce::String(prefix) + "Division")
                .getCharPointer())->load());
        const auto repeatDivision = juce::roundToInt(
            parameters.getRawParameterValue((juce::String(prefix) + "RepeatDivision")
                .getCharPointer())->load());
        const auto initialDelayMilliseconds = JuceTest1::TempoSync::getDelayMilliseconds(
            tempo.bpm, initialDivision);
        const auto repeatDelayMilliseconds = JuceTest1::TempoSync::getDelayMilliseconds(
            tempo.bpm, repeatDivision);
        const auto initialTargetDelay = juce::jlimit(
            1.0f, maximumDelaySamples,
            static_cast<float>(initialDelayMilliseconds * currentSampleRate * 0.001));
        const auto repeatTargetDelay = juce::jlimit(
            1.0f, maximumDelaySamples,
            static_cast<float>(repeatDelayMilliseconds * currentSampleRate * 0.001));
        initialDelaySamples[channel].setTargetValue(initialTargetDelay);
        repeatDelaySamples[channel].setTargetValue(repeatTargetDelay);
        feedback[channel].setTargetValue(
            parameters.getRawParameterValue((juce::String(prefix) + "Feedback")
                .getCharPointer())->load() * 0.01f);
        const auto panValue = lockStereo
            ? (channel == 0 ? -100.0f : 100.0f)
            : parameters.getRawParameterValue((juce::String(prefix) + "Pan")
                .getCharPointer())->load();
        pan[channel].setTargetValue(panValue);
    }
    mix.setTargetValue(parameters.getRawParameterValue("mix")->load() * 0.01f);
    masterGain.setTargetValue(parameters.getRawParameterValue("masterVolume")->load() * 0.01f);

    const auto readDelay = [this](int channel, float delay)
    {
        auto readPosition = static_cast<double>(writePosition) - delay;
        if (readPosition < 0.0)
            readPosition += delayBuffer.getNumSamples();

        const auto firstIndex = static_cast<int>(std::floor(readPosition));
        const auto secondIndex = (firstIndex + 1) % delayBuffer.getNumSamples();
        const auto fraction = static_cast<float>(readPosition - firstIndex);
        const auto first = delayBuffer.getSample(channel, firstIndex);
        const auto second = delayBuffer.getSample(channel, secondIndex);
        return first + fraction * (second - first);
    };

    for (int sample = 0; sample < numSamples; ++sample)
    {
        std::array<float, 2> dry {};
        std::array<float, 2> delayed {};
        for (int channel = 0; channel < inputChannels; ++channel)
        {
            const auto index = static_cast<size_t>(channel);
            dry[index] = buffer.getSample(channel, sample);
            const auto initialDelay = juce::jlimit(
                1.0f, maximumDelaySamples, initialDelaySamples[index].getNextValue());
            const auto initialEcho = readDelay(channel, initialDelay);
            delayBuffer.setSample(channel, writePosition, dry[index]);

            const auto repeatDelay = juce::jlimit(
                1.0f, maximumDelaySamples, repeatDelaySamples[index].getNextValue());
            const auto repeatEcho = readDelay(channel + 2, repeatDelay);
            const auto echo = initialEcho + repeatEcho;
            delayBuffer.setSample(channel + 2, writePosition,
                echo * feedback[index].getNextValue());
            delayed[index] = echo;
        }

        const auto wetMix = mix.getNextValue();
        const auto outputGain = masterGain.getNextValue();
        if (inputChannels == 1)
        {
            buffer.setSample(0, sample,
                (dry[0] * (1.0f - wetMix) + delayed[0] * wetMix) * outputGain);
        }
        else
        {
            const auto leftPan = juce::jlimit(-100.0f, 100.0f, pan[0].getNextValue());
            const auto rightPan = juce::jlimit(-100.0f, 100.0f, pan[1].getNextValue());
            const auto leftAngle = (leftPan + 100.0f) * 0.005
                * juce::MathConstants<double>::halfPi;
            const auto rightAngle = (rightPan + 100.0f) * 0.005
                * juce::MathConstants<double>::halfPi;
            const auto wetLeft = delayed[0] * static_cast<float>(std::cos(leftAngle))
                + delayed[1] * static_cast<float>(std::cos(rightAngle));
            const auto wetRight = delayed[0] * static_cast<float>(std::sin(leftAngle))
                + delayed[1] * static_cast<float>(std::sin(rightAngle));

            buffer.setSample(0, sample,
                (dry[0] * (1.0f - wetMix) + wetLeft * wetMix) * outputGain);
            buffer.setSample(1, sample,
                (dry[1] * (1.0f - wetMix) + wetRight * wetMix) * outputGain);
        }

        if (++writePosition == delayBuffer.getNumSamples())
            writePosition = 0;
    }
}

juce::AudioProcessorEditor* BawkBawkAudioProcessor::createEditor()
{
    return new BawkBawkAudioProcessorEditor(*this);
}

bool BawkBawkAudioProcessor::hasEditor() const { return true; }
const juce::String BawkBawkAudioProcessor::getName() const { return JucePlugin_Name; }
bool BawkBawkAudioProcessor::acceptsMidi() const { return false; }
bool BawkBawkAudioProcessor::producesMidi() const { return false; }
bool BawkBawkAudioProcessor::isMidiEffect() const { return false; }

double BawkBawkAudioProcessor::getTailLengthSeconds() const
{
    const auto lockStereo = parameters.getRawParameterValue("lockStereo")->load() > 0.5f;
    const auto getMaximumDelayMilliseconds = [this, lockStereo](const char* suffix)
    {
        const auto left = JuceTest1::TempoSync::getDelayMilliseconds(
            JuceTest1::TempoSync::minimumBpm,
            juce::roundToInt(parameters.getRawParameterValue(
                (juce::String("left") + suffix).getCharPointer())->load()));
        if (lockStereo)
            return left;

        const auto right = JuceTest1::TempoSync::getDelayMilliseconds(
            JuceTest1::TempoSync::minimumBpm,
            juce::roundToInt(parameters.getRawParameterValue(
                (juce::String("right") + suffix).getCharPointer())->load()));
        return std::max(left, right);
    };
    const auto initialDelay = getMaximumDelayMilliseconds("Division") * 0.001;
    const auto repeatDelay = getMaximumDelayMilliseconds("RepeatDivision") * 0.001;
    const auto leftFeedback = parameters.getRawParameterValue("leftFeedback")->load();
    const auto feedbackAmount = (lockStereo ? leftFeedback
        : juce::jmax(leftFeedback,
                     parameters.getRawParameterValue("rightFeedback")->load())) * 0.01;
    if (feedbackAmount <= 0.0)
        return initialDelay;
    return initialDelay + repeatDelay
        * std::ceil(std::log(0.001) / std::log(feedbackAmount));
}

int BawkBawkAudioProcessor::getNumPrograms() { return 1; }
int BawkBawkAudioProcessor::getCurrentProgram() { return 0; }
void BawkBawkAudioProcessor::setCurrentProgram(int index) { juce::ignoreUnused(index); }
const juce::String BawkBawkAudioProcessor::getProgramName(int index)
{
    juce::ignoreUnused(index);
    return {};
}
void BawkBawkAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void BawkBawkAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (const auto xml = parameters.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void BawkBawkAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (const auto xml = getXmlFromBinary(data, sizeInBytes))
    {
        if (! xml->hasTagName(parameters.state.getType()))
            return;

        const auto restoredState = juce::ValueTree::fromXml(*xml);
        const auto hasLeftRepeatDivision =
            restoredState.getChildWithProperty("id", "leftRepeatDivision").isValid();
        const auto hasRightRepeatDivision =
            restoredState.getChildWithProperty("id", "rightRepeatDivision").isValid();
        parameters.replaceState(restoredState);

        const auto copyLegacyDivision = [this](const char* oldID, const char* newID)
        {
            const auto legacyDivision = parameters.getRawParameterValue(oldID)->load();
            if (auto* repeatParameter = parameters.getParameter(newID))
                repeatParameter->setValueNotifyingHost(
                    repeatParameter->convertTo0to1(legacyDivision));
        };
        if (! hasLeftRepeatDivision)
            copyLegacyDivision("leftDivision", "leftRepeatDivision");
        if (! hasRightRepeatDivision)
            copyLegacyDivision("rightDivision", "rightRepeatDivision");
    }
}

bool BawkBawkAudioProcessor::savePreset(
    const juce::File& file, juce::String& errorMessage)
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

bool BawkBawkAudioProcessor::loadPreset(
    const juce::File& file, juce::String& errorMessage)
{
    const auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr || ! xml->hasTagName(parameters.state.getType()))
    {
        errorMessage = "The selected file is not a valid BawkBawk preset.";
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

void BawkBawkAudioProcessor::randomizeParameters()
{
    juce::Random randomizer;
    const auto lockStereo = parameters.getRawParameterValue("lockStereo")->load() > 0.5f;
    for (auto* parameter : getParameters())
    {
        auto* rangedParameter = dynamic_cast<juce::RangedAudioParameter*>(parameter);
        if (rangedParameter == nullptr)
            continue;

        const auto& parameterID = rangedParameter->getParameterID();
        if (parameterID == "masterVolume"
            || parameterID == "useHostTempo"
            || parameterID == "lockStereo"
            || (lockStereo && (parameterID == "leftPan" || parameterID == "rightPan")))
            continue;

        rangedParameter->setValueNotifyingHost(randomizer.nextFloat());
    }
}

float BawkBawkAudioProcessor::getCurrentTempoBpm() const noexcept
{
    return currentTempoBpm.load();
}

bool BawkBawkAudioProcessor::isHostTempoActive() const noexcept
{
    return hostTempoActive.load();
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BawkBawkAudioProcessor();
}
