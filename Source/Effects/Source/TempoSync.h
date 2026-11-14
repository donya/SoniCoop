#pragma once

#include <JuceHeader.h>

#include <array>
#include <cmath>

namespace JuceTest1::TempoSync
{
    inline constexpr double minimumBpm = 20.0;
    inline constexpr double maximumBpm = 300.0;
    inline constexpr int numberOfBaseDivisions = 7;
    inline constexpr int variationsPerDivision = 3;

    struct TempoInfo
    {
        double bpm = 120.0;
        bool suppliedByHost = false;
    };

    inline juce::StringArray getDivisionNames()
    {
        juce::StringArray divisions;
        for (int denominator = 1; denominator <= 64; denominator *= 2)
        {
            const auto base = "1/" + juce::String(denominator);
            divisions.add(base);
            divisions.add(base + " dotted");
            divisions.add(base + " triplet");
        }
        return divisions;
    }

    inline double getDivisionLengthInQuarterNotes(int divisionIndex)
    {
        static constexpr std::array<double, numberOfBaseDivisions> quarterNoteLengths {
            4.0, 2.0, 1.0, 0.5, 0.25, 0.125, 0.0625
        };
        static constexpr std::array<double, variationsPerDivision> variationMultipliers {
            1.0, 1.5, 2.0 / 3.0
        };

        const auto safeIndex = juce::jlimit(
            0, numberOfBaseDivisions * variationsPerDivision - 1, divisionIndex);
        return quarterNoteLengths[static_cast<size_t>(safeIndex / variationsPerDivision)]
            * variationMultipliers[static_cast<size_t>(safeIndex % variationsPerDivision)];
    }

    inline TempoInfo getTempoForCurrentBlock(const juce::AudioProcessor& processor,
                                             double manualBpm)
    {
        const auto safeManualBpm = juce::jlimit(minimumBpm, maximumBpm, manualBpm);
        // The playhead is only valid while processing the current audio block.
        if (auto* playHead = processor.getPlayHead())
            if (const auto position = playHead->getPosition())
                if (const auto bpm = position->getBpm())
                    if (std::isfinite(*bpm) && *bpm > 0.0)
                        return { juce::jlimit(minimumBpm, maximumBpm, *bpm), true };

        return { safeManualBpm, false };
    }

    inline double getDelayMilliseconds(double bpm, int divisionIndex)
    {
        const auto safeBpm = juce::jlimit(minimumBpm, maximumBpm, bpm);
        return 60000.0 / safeBpm * getDivisionLengthInQuarterNotes(divisionIndex);
    }
}
