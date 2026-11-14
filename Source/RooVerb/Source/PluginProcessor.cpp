#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr size_t fdnLineCount = 8;
    constexpr size_t diffuserCount = 4;
    constexpr double maximumFdnDelaySeconds = 0.13;
    constexpr double maximumPreDelaySeconds = 0.5;
    constexpr double midCrossoverFrequencyHz = 500.0;
    constexpr double highCrossoverFrequencyHz = 2000.0;
    constexpr std::array<double, fdnLineCount> baseDelaySeconds {
        0.0297, 0.0371, 0.0411, 0.0437, 0.0531, 0.0593, 0.0671, 0.0797
    };
    constexpr std::array<double, diffuserCount> diffuserDelaySeconds {
        0.0053, 0.0071, 0.0113, 0.0137
    };
    constexpr double feedbackDecayAmplitude = 0.001;
    constexpr double dampingMinimumHz = 300.0;
    constexpr double dampingMaximumHz = 16000.0;
    constexpr float tailSilenceThreshold = 0.0000316228f;
    constexpr double tailSilenceHoldSeconds =
        maximumPreDelaySeconds + maximumFdnDelaySeconds + 0.05;
}

void RooVerbAudioProcessor::Diffuser::prepare(int delaySamples)
{
    buffer.assign(static_cast<size_t>(juce::jmax(1, delaySamples)), 0.0f);
    writePosition = 0;
}

void RooVerbAudioProcessor::Diffuser::reset()
{
    std::fill(buffer.begin(), buffer.end(), 0.0f);
    writePosition = 0;
}

float RooVerbAudioProcessor::Diffuser::process(
    float input, float coefficient) noexcept
{
    if (buffer.empty())
        return input;

    const auto delayed = buffer[static_cast<size_t>(writePosition)];
    float output = input;
    if (coefficient > 0.0001f)
    {
        output = delayed - coefficient * input;
        buffer[static_cast<size_t>(writePosition)] = input + coefficient * output;
    }
    else
    {
        buffer[static_cast<size_t>(writePosition)] = input;
    }

    if (++writePosition >= static_cast<int>(buffer.size()))
        writePosition = 0;
    return output;
}

RooVerbAudioProcessor::RooVerbAudioProcessor()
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
RooVerbAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "decayTime", "Master Decay",
        juce::NormalisableRange<float>(0.2f, 20.0f, 0.01f, 0.4f), 3.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "roomSize", "Room Size",
        juce::NormalisableRange<float>(50.0f, 150.0f, 0.1f), 100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "preDelay", "Pre-Delay",
        juce::NormalisableRange<float>(0.0f, 500.0f, 0.1f), 20.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "damping", "Damping",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 45.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "inputHighPass", "Input Low Cut",
        juce::NormalisableRange<float>(0.0f, 1000.0f, 1.0f, 0.4f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "feedbackHighPass", "Feedback Low Cut",
        juce::NormalisableRange<float>(0.0f, 1000.0f, 1.0f, 0.4f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "midDecay", "Mid Decay",
        juce::NormalisableRange<float>(25.0f, 200.0f, 0.1f), 100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "highDecay", "High Decay",
        juce::NormalisableRange<float>(25.0f, 200.0f, 0.1f), 100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "diffusion", "Diffusion",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 70.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "stereoWidth", "Stereo Width",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Dry Wet Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 35.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "masterVolume", "Master Volume",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 100.0f));
    return layout;
}

void RooVerbAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused(samplesPerBlock);
    currentSampleRate = sampleRate;
    const auto fdnBufferLength = juce::jmax(
        4, juce::roundToInt(static_cast<float>(
            sampleRate * maximumFdnDelaySeconds)) + 4);
    const auto preDelayBufferLength = juce::jmax(
        4, juce::roundToInt(static_cast<float>(
            sampleRate * maximumPreDelaySeconds)) + 4);
    fdnBuffer.setSize(static_cast<int>(fdnLineCount), fdnBufferLength);
    fdnBuffer.clear();
    preDelayBuffer.setSize(2, preDelayBufferLength);
    preDelayBuffer.clear();
    fdnWritePosition = 0;
    preDelayWritePosition = 0;
    inputHighPassPreviousInput.fill(0.0f);
    inputHighPassPreviousOutput.fill(0.0f);
    feedbackHighPassPreviousInput.fill(0.0f);
    feedbackHighPassPreviousOutput.fill(0.0f);
    dampingState.fill(0.0f);
    midCrossoverState.fill(0.0f);
    highCrossoverState.fill(0.0f);
    midCrossoverCoefficient = static_cast<float>(
        1.0 - std::exp(-2.0 * juce::MathConstants<double>::pi
                       * midCrossoverFrequencyHz / sampleRate));
    highCrossoverCoefficient = static_cast<float>(
        1.0 - std::exp(-2.0 * juce::MathConstants<double>::pi
                       * highCrossoverFrequencyHz / sampleRate));
    quietSamples = 0;
    tailStateCleared = false;

    for (size_t channel = 0; channel < diffusers.size(); ++channel)
        for (size_t stage = 0; stage < diffuserCount; ++stage)
            diffusers[channel][stage].prepare(juce::jmax(1, juce::roundToInt(
                static_cast<float>(sampleRate * diffuserDelaySeconds[stage]))));

    const auto roomScale =
        parameters.getRawParameterValue("roomSize")->load() * 0.01f;
    const auto decay = parameters.getRawParameterValue("decayTime")->load();
    const auto midDecay = decay
        * parameters.getRawParameterValue("midDecay")->load() * 0.01f;
    const auto highDecay = decay
        * parameters.getRawParameterValue("highDecay")->load() * 0.01f;
    for (size_t line = 0; line < fdnLineCount; ++line)
    {
        const auto delayTime = baseDelaySeconds[line] * roomScale;
        lineDelaySamples[line].reset(sampleRate, 0.04);
        lineDelaySamples[line].setCurrentAndTargetValue(
            static_cast<float>(delayTime * sampleRate));
        feedbackGains[line].reset(sampleRate, 0.04);
        feedbackGains[line].setCurrentAndTargetValue(static_cast<float>(
            std::pow(10.0, -3.0 * delayTime / decay)));
        midFeedbackGains[line].reset(sampleRate, 0.04);
        midFeedbackGains[line].setCurrentAndTargetValue(static_cast<float>(
            std::pow(10.0, -3.0 * delayTime / midDecay)));
        highFeedbackGains[line].reset(sampleRate, 0.04);
        highFeedbackGains[line].setCurrentAndTargetValue(static_cast<float>(
            std::pow(10.0, -3.0 * delayTime / highDecay)));
    }

    preDelaySamples.reset(sampleRate, 0.03);
    preDelaySamples.setCurrentAndTargetValue(
        parameters.getRawParameterValue("preDelay")->load()
            * static_cast<float>(sampleRate * 0.001));
    inputHighPassCutoff.reset(sampleRate, 0.03);
    inputHighPassCutoff.setCurrentAndTargetValue(
        parameters.getRawParameterValue("inputHighPass")->load());
    feedbackHighPassCutoff.reset(sampleRate, 0.03);
    feedbackHighPassCutoff.setCurrentAndTargetValue(
        parameters.getRawParameterValue("feedbackHighPass")->load());
    dampingCoefficient.reset(sampleRate, 0.03);
    const auto damping = parameters.getRawParameterValue("damping")->load() * 0.01f;
    const auto cutoff = dampingMaximumHz
        * std::pow(dampingMinimumHz / dampingMaximumHz, damping);
    dampingCoefficient.setCurrentAndTargetValue(static_cast<float>(
        1.0 - std::exp(-2.0 * juce::MathConstants<double>::pi
                       * cutoff / sampleRate)));
    diffusion.reset(sampleRate, 0.03);
    diffusion.setCurrentAndTargetValue(
        parameters.getRawParameterValue("diffusion")->load() * 0.01f * 0.85f);
    stereoWidth.reset(sampleRate, 0.03);
    stereoWidth.setCurrentAndTargetValue(
        parameters.getRawParameterValue("stereoWidth")->load() * 0.01f);
    mix.reset(sampleRate, 0.02);
    mix.setCurrentAndTargetValue(parameters.getRawParameterValue("mix")->load() * 0.01f);
    masterGain.reset(sampleRate, 0.02);
    masterGain.setCurrentAndTargetValue(
        parameters.getRawParameterValue("masterVolume")->load() * 0.01f);
}

void RooVerbAudioProcessor::releaseResources()
{
    fdnBuffer.setSize(0, 0);
    preDelayBuffer.setSize(0, 0);
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool RooVerbAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    return input == output
        && (input == juce::AudioChannelSet::mono()
            || input == juce::AudioChannelSet::stereo());
}
#endif

void RooVerbAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                           juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused(midiMessages);

    const auto inputChannels = getTotalNumInputChannels();
    const auto outputChannels = getTotalNumOutputChannels();
    const auto numSamples = buffer.getNumSamples();
    for (int channel = inputChannels; channel < outputChannels; ++channel)
        buffer.clear(channel, 0, numSamples);

    if (fdnBuffer.getNumSamples() <= 2 || inputChannels == 0)
        return;

    const auto roomScale = parameters.getRawParameterValue("roomSize")->load() * 0.01f;
    const auto decay = parameters.getRawParameterValue("decayTime")->load();
    const auto midDecay = decay
        * parameters.getRawParameterValue("midDecay")->load() * 0.01f;
    const auto highDecay = decay
        * parameters.getRawParameterValue("highDecay")->load() * 0.01f;
    const auto maximumDelaySamples = static_cast<float>(fdnBuffer.getNumSamples() - 2);
    for (size_t line = 0; line < fdnLineCount; ++line)
    {
        const auto delayTime = baseDelaySeconds[line] * roomScale;
        lineDelaySamples[line].setTargetValue(juce::jlimit(
            1.0f, maximumDelaySamples,
            static_cast<float>(delayTime * currentSampleRate)));
        feedbackGains[line].setTargetValue(static_cast<float>(
            std::pow(10.0, -3.0 * delayTime / decay)));
        midFeedbackGains[line].setTargetValue(static_cast<float>(
            std::pow(10.0, -3.0 * delayTime / midDecay)));
        highFeedbackGains[line].setTargetValue(static_cast<float>(
            std::pow(10.0, -3.0 * delayTime / highDecay)));
    }

    const auto preDelayMilliseconds =
        parameters.getRawParameterValue("preDelay")->load();
    preDelaySamples.setTargetValue(juce::jlimit(
        0.0f, static_cast<float>(preDelayBuffer.getNumSamples() - 2),
        preDelayMilliseconds * static_cast<float>(currentSampleRate * 0.001)));
    inputHighPassCutoff.setTargetValue(
        parameters.getRawParameterValue("inputHighPass")->load());
    feedbackHighPassCutoff.setTargetValue(
        parameters.getRawParameterValue("feedbackHighPass")->load());
    const auto damping = parameters.getRawParameterValue("damping")->load() * 0.01f;
    const auto cutoff = dampingMaximumHz
        * std::pow(dampingMinimumHz / dampingMaximumHz, damping);
    dampingCoefficient.setTargetValue(static_cast<float>(
        1.0 - std::exp(-2.0 * juce::MathConstants<double>::pi
                       * cutoff / currentSampleRate)));
    diffusion.setTargetValue(
        parameters.getRawParameterValue("diffusion")->load() * 0.01f * 0.85f);
    stereoWidth.setTargetValue(
        parameters.getRawParameterValue("stereoWidth")->load() * 0.01f);
    mix.setTargetValue(parameters.getRawParameterValue("mix")->load() * 0.01f);
    masterGain.setTargetValue(
        parameters.getRawParameterValue("masterVolume")->load() * 0.01f);

    constexpr float inverseSqrtEight = 0.3535533905932738f;
    const auto quietSamplesBeforeClear = juce::roundToInt(
        currentSampleRate * tailSilenceHoldSeconds);
    for (int sample = 0; sample < numSamples; ++sample)
    {
        std::array<float, 2> dry {};
        std::array<float, 2> diffusedInput {};
        const auto inputCutoff = inputHighPassCutoff.getNextValue();
        const auto inputHighPassCoefficient = inputCutoff > 0.0f
            ? std::exp(-2.0f * juce::MathConstants<float>::pi * inputCutoff
                       / static_cast<float>(currentSampleRate))
            : 0.0f;
        const auto preDelay = juce::jlimit(
            0.0f, static_cast<float>(preDelayBuffer.getNumSamples() - 2),
            preDelaySamples.getNextValue());
        const auto diffusionAmount = diffusion.getNextValue();
        for (int channel = 0; channel < inputChannels; ++channel)
        {
            const auto channelIndex = static_cast<size_t>(channel);
            dry[channelIndex] = buffer.getSample(channel, sample);
            auto reverbInput = dry[channelIndex];
            if (inputCutoff > 0.0f)
            {
                reverbInput = inputHighPassCoefficient
                    * (inputHighPassPreviousOutput[channelIndex] + reverbInput
                       - inputHighPassPreviousInput[channelIndex]);
                inputHighPassPreviousInput[channelIndex] = dry[channelIndex];
                inputHighPassPreviousOutput[channelIndex] = reverbInput;
            }
            else
            {
                inputHighPassPreviousInput[channelIndex] = 0.0f;
                inputHighPassPreviousOutput[channelIndex] = 0.0f;
            }
            if (preDelay < 1.0f)
            {
                auto previousIndex = preDelayWritePosition - 1;
                if (previousIndex < 0)
                    previousIndex += preDelayBuffer.getNumSamples();
                const auto previous = preDelayBuffer.getSample(channel, previousIndex);
                diffusedInput[static_cast<size_t>(channel)] =
                    reverbInput * (1.0f - preDelay)
                    + previous * preDelay;
            }
            else
            {
                auto readPosition = static_cast<double>(preDelayWritePosition) - preDelay;
                if (readPosition < 0.0)
                    readPosition += preDelayBuffer.getNumSamples();
                const auto firstIndex = static_cast<int>(std::floor(readPosition));
                const auto secondIndex = (firstIndex + 1) % preDelayBuffer.getNumSamples();
                const auto fraction = static_cast<float>(readPosition - firstIndex);
                const auto first = preDelayBuffer.getSample(channel, firstIndex);
                const auto second = preDelayBuffer.getSample(channel, secondIndex);
                diffusedInput[static_cast<size_t>(channel)] =
                    first + fraction * (second - first);
            }
            preDelayBuffer.setSample(channel, preDelayWritePosition, reverbInput);

            auto& channelDiffusers = diffusers[static_cast<size_t>(channel)];
            auto value = diffusedInput[static_cast<size_t>(channel)];
            for (auto& diffuser : channelDiffusers)
                value = diffuser.process(value, diffusionAmount);
            diffusedInput[static_cast<size_t>(channel)] = value;
        }

        std::array<float, fdnLineCount> lineOutput {};
        std::array<float, fdnLineCount> mixedLines {};
        const auto feedbackCutoff = feedbackHighPassCutoff.getNextValue();
        const auto feedbackHighPassCoefficient = feedbackCutoff > 0.0f
            ? std::exp(-2.0f * juce::MathConstants<float>::pi * feedbackCutoff
                       / static_cast<float>(currentSampleRate))
            : 0.0f;
        const auto dampingAmount = dampingCoefficient.getNextValue();
        for (size_t line = 0; line < fdnLineCount; ++line)
        {
            const auto delay = juce::jlimit(
                1.0f, maximumDelaySamples, lineDelaySamples[line].getNextValue());
            auto readPosition = static_cast<double>(fdnWritePosition) - delay;
            if (readPosition < 0.0)
                readPosition += fdnBuffer.getNumSamples();
            const auto firstIndex = static_cast<int>(std::floor(readPosition));
            const auto secondIndex = (firstIndex + 1) % fdnBuffer.getNumSamples();
            const auto fraction = static_cast<float>(readPosition - firstIndex);
            const auto first = fdnBuffer.getSample(static_cast<int>(line), firstIndex);
            const auto second = fdnBuffer.getSample(static_cast<int>(line), secondIndex);
            const auto delayedInput = first + fraction * (second - first);
            auto delayed = delayedInput;
            if (feedbackCutoff > 0.0f)
            {
                delayed = feedbackHighPassCoefficient
                    * (feedbackHighPassPreviousOutput[line] + delayed
                       - feedbackHighPassPreviousInput[line]);
                feedbackHighPassPreviousInput[line] = delayedInput;
                feedbackHighPassPreviousOutput[line] = delayed;
            }
            else
            {
                feedbackHighPassPreviousInput[line] = 0.0f;
                feedbackHighPassPreviousOutput[line] = 0.0f;
            }
            auto& state = dampingState[line];
            state += dampingAmount * (delayed - state);
            lineOutput[line] = state;
        }

        for (size_t row = 0; row < fdnLineCount; ++row)
        {
            float sum = 0.0f;
            for (size_t column = 0; column < fdnLineCount; ++column)
            {
                unsigned int parity = 0;
                for (unsigned int bit = 0; bit < 3; ++bit)
                    parity ^= static_cast<unsigned int>(
                        ((row >> bit) & 1U) & ((column >> bit) & 1U));
                sum += (parity == 0 ? 1.0f : -1.0f) * lineOutput[column];
            }
            mixedLines[row] = sum * inverseSqrtEight;
        }

        for (size_t line = 0; line < fdnLineCount; ++line)
        {
            const auto channel = (line % 2 == 0) ? 0U : 1U;
            const auto input = channel < static_cast<size_t>(inputChannels)
                ? diffusedInput[channel] * 0.5f : 0.0f;
            const auto signal = mixedLines[line];
            midCrossoverState[line] += midCrossoverCoefficient
                * (signal - midCrossoverState[line]);
            highCrossoverState[line] += highCrossoverCoefficient
                * (signal - highCrossoverState[line]);
            const auto lowBand = midCrossoverState[line];
            const auto midBand = highCrossoverState[line] - lowBand;
            const auto highBand = signal - highCrossoverState[line];
            const auto feedback = lowBand * feedbackGains[line].getNextValue()
                + midBand * midFeedbackGains[line].getNextValue()
                + highBand * highFeedbackGains[line].getNextValue();
            fdnBuffer.setSample(static_cast<int>(line), fdnWritePosition,
                                input + feedback);
        }

        float wetLeft = 0.0f;
        float wetRight = 0.0f;
        for (size_t line = 0; line < fdnLineCount; ++line)
            if (line % 2 == 0)
                wetLeft += lineOutput[line] * 0.5f;
            else
                wetRight += lineOutput[line] * 0.5f;

        const auto width = stereoWidth.getNextValue();
        const auto mid = 0.5f * (wetLeft + wetRight);
        const auto side = 0.5f * (wetLeft - wetRight) * width;
        wetLeft = mid + side;
        wetRight = mid - side;
        const auto wetMix = mix.getNextValue();
        const auto outputGain = masterGain.getNextValue();
        if (inputChannels == 1)
        {
            const auto monoWet = 0.5f * (wetLeft + wetRight);
            buffer.setSample(0, sample,
                (dry[0] * (1.0f - wetMix) + monoWet * wetMix) * outputGain);
        }
        else
        {
            buffer.setSample(0, sample,
                (dry[0] * (1.0f - wetMix) + wetLeft * wetMix) * outputGain);
            buffer.setSample(1, sample,
                (dry[1] * (1.0f - wetMix) + wetRight * wetMix) * outputGain);
        }

        const auto inputPeak = juce::jmax(std::abs(dry[0]), std::abs(dry[1]));
        const auto wetPeak = juce::jmax(std::abs(wetLeft), std::abs(wetRight));
        if (inputPeak < tailSilenceThreshold && wetPeak < tailSilenceThreshold)
        {
            quietSamples = juce::jmin(quietSamples + 1, quietSamplesBeforeClear);
            if (! tailStateCleared && quietSamples >= quietSamplesBeforeClear)
            {
                fdnBuffer.clear();
                preDelayBuffer.clear();
                for (auto& channelDiffusers : diffusers)
                    for (auto& diffuser : channelDiffusers)
                        diffuser.reset();
                dampingState.fill(0.0f);
                midCrossoverState.fill(0.0f);
                highCrossoverState.fill(0.0f);
                inputHighPassPreviousInput.fill(0.0f);
                inputHighPassPreviousOutput.fill(0.0f);
                feedbackHighPassPreviousInput.fill(0.0f);
                feedbackHighPassPreviousOutput.fill(0.0f);
                fdnWritePosition = 0;
                preDelayWritePosition = 0;
                tailStateCleared = true;
            }
        }
        else
        {
            quietSamples = 0;
            tailStateCleared = false;
        }

        if (++fdnWritePosition == fdnBuffer.getNumSamples())
            fdnWritePosition = 0;
        if (++preDelayWritePosition == preDelayBuffer.getNumSamples())
            preDelayWritePosition = 0;
    }
}

juce::AudioProcessorEditor* RooVerbAudioProcessor::createEditor()
{
    return new RooVerbAudioProcessorEditor(*this);
}

bool RooVerbAudioProcessor::hasEditor() const { return true; }
const juce::String RooVerbAudioProcessor::getName() const { return JucePlugin_Name; }
bool RooVerbAudioProcessor::acceptsMidi() const { return false; }
bool RooVerbAudioProcessor::producesMidi() const { return false; }
bool RooVerbAudioProcessor::isMidiEffect() const { return false; }

double RooVerbAudioProcessor::getTailLengthSeconds() const
{
    const auto decay = parameters.getRawParameterValue("decayTime")->load();
    const auto midDecay = parameters.getRawParameterValue("midDecay")->load() * 0.01f;
    const auto highDecay = parameters.getRawParameterValue("highDecay")->load() * 0.01f;
    return decay * juce::jmax(1.0f, juce::jmax(midDecay, highDecay))
        + parameters.getRawParameterValue("preDelay")->load() * 0.001;
}

int RooVerbAudioProcessor::getNumPrograms() { return 1; }
int RooVerbAudioProcessor::getCurrentProgram() { return 0; }
void RooVerbAudioProcessor::setCurrentProgram(int index) { juce::ignoreUnused(index); }
const juce::String RooVerbAudioProcessor::getProgramName(int index)
{
    juce::ignoreUnused(index);
    return {};
}
void RooVerbAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void RooVerbAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    if (const auto xml = parameters.copyState().createXml())
        copyXmlToBinary(*xml, destData);
}

void RooVerbAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (const auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(parameters.state.getType()))
            parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

bool RooVerbAudioProcessor::savePreset(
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

bool RooVerbAudioProcessor::loadPreset(
    const juce::File& file, juce::String& errorMessage)
{
    const auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr)
    {
        errorMessage = "The selected file is not valid preset XML.";
        return false;
    }

    if (! xml->hasTagName(parameters.state.getType()))
    {
        errorMessage = "The selected file is not a RooVerb preset.";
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

void RooVerbAudioProcessor::randomizeParameters()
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
    return new RooVerbAudioProcessor();
}
