#pragma once

// Internal to CrossCorrelator (dsp/CrossCorrelator.h); not part of the dsp API.

#include "DidiCompensator/core/AnalysisBuffer.h"

#include <juce_audio_basics/juce_audio_basics.h>

namespace didi_compensator::dsp::correlator {

/**
 * The correlator's audio history: the rolling analysis window of every
 * prepared channel, its linear (oldest-first) copies, and window levels.
 *
 * Owns no timing: CrossCorrelator counts elapsed samples and schedules pairs.
 * Allocates only in prepare().
 */
class AnalysisHistory
{
public:
    void prepare(int channelCount, int maximumWindowSize);
    // Resizes the window within the prepared maximum and empties the history.
    void setWindowSize(int windowSize) noexcept;
    void clear();
    void push(juce::AudioBuffer<float>* buffer);
    [[nodiscard]] auto isPrimed() const noexcept -> bool
    {
        return window.isPrimed();
    }

    // Copies one channel's window, oldest sample first, into that channel's
    // linear row and returns it. The row stays valid until the next copy of
    // the same channel; other channels' rows are untouched.
    auto linearSamples(int channel) noexcept -> const float*;

    // Root mean square of numSamples samples (double accumulation); 0 when empty.
    [[nodiscard]] static auto rms(const float* samples, int numSamples) noexcept -> float;

private:
    core::AnalysisBuffer window;
    juce::AudioBuffer<float> linearRows;
};
} // namespace didi_compensator::dsp::correlator
