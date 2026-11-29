#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>

EffectTemplateAudioProcessor::EffectTemplateAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    // An audio effect has matched input and output buses; unlike the instrument
    // template, it does not generate audio from MIDI.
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
EffectTemplateAudioProcessor::createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    // Time is expressed in seconds in both the host parameter and the UI.
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "time", "Time",
        juce::NormalisableRange<float>(0.01f, maximumDelaySeconds, 0.001f),
        0.35f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "feedback", "Feedback",
        juce::NormalisableRange<float>(0.0f, 95.0f, 0.1f), 35.0f));
    return layout;
}

void EffectTemplateAudioProcessor::prepareToPlay(double sampleRate,
                                                  int samplesPerBlock)
{
    juce::ignoreUnused(samplesPerBlock);
    currentSampleRate = sampleRate;

    // Allocate the maximum delay plus two guard samples. The extra room lets
    // the interpolating read safely access the sample after its first index.
    const auto bufferSize = juce::jmax(
        4, juce::roundToInt(maximumDelaySeconds * sampleRate) + 2);
    delayBuffer.setSize(getTotalNumOutputChannels(), bufferSize);
    delayBuffer.clear();
    writePosition = 0;

    // Smooth time and feedback changes over short intervals rather than
    // abruptly changing the loop's read position or gain.
    delaySamples.reset(sampleRate, 0.05);
    delaySamples.setCurrentAndTargetValue(
        parameters.getRawParameterValue("time")->load()
            * static_cast<float>(sampleRate));
    feedback.reset(sampleRate, 0.02);
    feedback.setCurrentAndTargetValue(
        parameters.getRawParameterValue("feedback")->load() * 0.01f);
}

void EffectTemplateAudioProcessor::releaseResources()
{
    // Release the potentially large sample-rate-dependent allocation once the
    // host stops using this instance.
    delayBuffer.setSize(0, 0);
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool EffectTemplateAudioProcessor::isBusesLayoutSupported(
    const BusesLayout& layouts) const
{
    // Only matched mono and stereo buses are supported. Each channel has an
    // independent memory line so stereo input does not cross into the other.
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    return input == output
        && (input == juce::AudioChannelSet::mono()
            || input == juce::AudioChannelSet::stereo());
}
#endif

void EffectTemplateAudioProcessor::processBlock(
    juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    juce::ignoreUnused(midiMessages);

    // Clear any output-only channels before processing. For supported layouts
    // input and output channel counts match, but keeping this guard is useful
    // when adapting the example to other bus arrangements.
    const auto inputChannels = getTotalNumInputChannels();
    const auto outputChannels = getTotalNumOutputChannels();
    const auto numSamples = buffer.getNumSamples();
    for (auto channel = inputChannels; channel < outputChannels; ++channel)
        buffer.clear(channel, 0, numSamples);

    if (delayBuffer.getNumSamples() <= 2 || inputChannels == 0)
        return;

    // Convert seconds to samples using the current host sample rate. Clamp to
    // the allocated range so a host-restored or automated value stays safe.
    const auto maximumDelaySamples =
        static_cast<float>(delayBuffer.getNumSamples() - 2);
    const auto targetDelay = juce::jlimit(
        1.0f, maximumDelaySamples,
        parameters.getRawParameterValue("time")->load()
            * static_cast<float>(currentSampleRate));
    delaySamples.setTargetValue(targetDelay);
    feedback.setTargetValue(
        parameters.getRawParameterValue("feedback")->load() * 0.01f);

    // The read point can fall between two stored samples when the requested
    // delay is fractional. Linear interpolation avoids rounding every time
    // value to an integer sample and generally sounds smoother.
    const auto readDelayedSample = [this](int channel, float delay)
    {
        auto readPosition = static_cast<double>(writePosition) - delay;
        if (readPosition < 0.0)
            readPosition += delayBuffer.getNumSamples();
        const auto firstIndex = static_cast<int>(std::floor(readPosition));
        const auto secondIndex =
            (firstIndex + 1) % delayBuffer.getNumSamples();
        const auto fraction = static_cast<float>(readPosition - firstIndex);
        const auto first = delayBuffer.getSample(channel, firstIndex);
        const auto second = delayBuffer.getSample(channel, secondIndex);
        return first + fraction * (second - first);
    };

    for (auto sample = 0; sample < numSamples; ++sample)
    {
        // Advance smoothers once per sample so both channels use the same
        // delay and feedback values at each point in time.
        const auto currentDelay = delaySamples.getNextValue();
        const auto currentFeedback = feedback.getNextValue();
        for (auto channel = 0; channel < outputChannels; ++channel)
        {
            const auto input = channel < inputChannels
                ? buffer.getSample(channel, sample) : 0.0f;
            const auto delayed = readDelayedSample(channel, currentDelay);

            // Feed a quieter copy of the delayed signal back into the ring.
            // The audible output is dry input plus the current delayed tap;
            // later taps are produced by writing this feedback signal back.
            delayBuffer.setSample(channel, writePosition,
                                  input + delayed * currentFeedback);
            buffer.setSample(channel, sample, input + delayed);
        }

        if (++writePosition >= delayBuffer.getNumSamples())
            writePosition = 0;
    }
}

juce::AudioProcessorEditor* EffectTemplateAudioProcessor::createEditor()
{
    return new EffectTemplateAudioProcessorEditor(*this);
}

bool EffectTemplateAudioProcessor::hasEditor() const
{
    return true;
}

const juce::String EffectTemplateAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool EffectTemplateAudioProcessor::acceptsMidi() const
{
    return false;
}

bool EffectTemplateAudioProcessor::producesMidi() const
{
    return false;
}

bool EffectTemplateAudioProcessor::isMidiEffect() const
{
    return false;
}

double EffectTemplateAudioProcessor::getTailLengthSeconds() const
{
    const auto delayTime = parameters.getRawParameterValue("time")->load();
    const auto feedbackAmount =
        parameters.getRawParameterValue("feedback")->load() * 0.01f;
    if (feedbackAmount <= 0.0f)
        return delayTime;

    // Estimate when the echoes reach -60 dB amplitude (0.001). Hosts use this
    // value to know how long the effect may continue after input stops.
    const auto repeats = std::ceil(
        std::log(0.001f) / std::log(juce::jmin(feedbackAmount, maximumFeedback)));
    return delayTime * repeats;
}

int EffectTemplateAudioProcessor::getNumPrograms()
{
    return 1;
}

int EffectTemplateAudioProcessor::getCurrentProgram()
{
    return 0;
}

void EffectTemplateAudioProcessor::setCurrentProgram(int index)
{
    juce::ignoreUnused(index);
}

const juce::String EffectTemplateAudioProcessor::getProgramName(int index)
{
    juce::ignoreUnused(index);
    return {};
}

void EffectTemplateAudioProcessor::changeProgramName(
    int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void EffectTemplateAudioProcessor::getStateInformation(
    juce::MemoryBlock& destination)
{
    // Serialize the APVTS tree so the host can restore time and feedback.
    if (const auto state = parameters.copyState().createXml())
        copyXmlToBinary(*state, destination);
}

void EffectTemplateAudioProcessor::setStateInformation(
    const void* data, int sizeInBytes)
{
    // Verify the tree type before applying data saved by the host.
    if (const auto xml = getXmlFromBinary(data, sizeInBytes))
        if (xml->hasTagName(parameters.state.getType()))
            parameters.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EffectTemplateAudioProcessor();
}
