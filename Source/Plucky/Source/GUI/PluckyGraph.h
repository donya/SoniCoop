#pragma once

#include <JuceHeader.h>

class PluckyGraph final : public juce::Component
{
public:
    enum class Type
    {
        sine,
        sawtooth,
        square,
        mixed,
        sineVolume,
        sawVolume,
        squareVolume,
        envelope
    };

    explicit PluckyGraph(Type graphType);

    void setWaveformControls(float sinePhase, float sineStartVolume, float sawPhase,
                             float sawStartVolume, float sawShape, float squarePhase,
                             float squareStartVolume, float squarePwm,
                             float sinePhaseDistortion);
    void setVolumeCurve(float startVolume, float endVolume, float duration);
    void setEnvelope(float attack, float decay, float sustainLevel,
                     float sustainDecayTime, float sustainDecayShape);
    void paint(juce::Graphics& graphics) override;

private:
    void drawWaveform(juce::Graphics& graphics, juce::Rectangle<float> area) const;
    void drawVolumeCurve(juce::Graphics& graphics, juce::Rectangle<float> area) const;
    void drawEnvelope(juce::Graphics& graphics, juce::Rectangle<float> area) const;

    Type type;
    float sinePhase = 0.0f;
    float sinePhaseDistortion = 0.0f;
    float sineVolume = 1.0f;
    float sawPhase = 0.0f;
    float sawVolume = 1.0f;
    float sawShape = 0.5f;
    float squarePhase = 0.0f;
    float squareVolume = 1.0f;
    float squarePwm = 0.5f;
    float attackTime = 0.05f;
    float decayTime = 0.1f;
    float sustainLevel = 0.8f;
    float sustainDecayTime = 4.0f;
    float sustainDecayShape = 1.0f;
    float volumeStart = 1.0f;
    float volumeEnd = 1.0f;
    float volumeRampTime = 1.0f;
};
