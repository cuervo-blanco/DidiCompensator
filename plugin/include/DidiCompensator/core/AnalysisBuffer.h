#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace didi_compensator::core {

/**
 * Rolling multi-block buffer used by the lag estimator.
 *
 * Incoming process blocks are pushed here until enough history exists for one
 * analysis window. CrossCorrelator then reads a linearized copy per channel.
 */
class AnalysisBuffer
{
public:
    AnalysisBuffer() = default;
    ~AnalysisBuffer() = default;

    void prepare(int numChannels, int maximumWindowSamples);
    void setWindowSize(int windowSamples) noexcept;
    void clear();
    void pushBuffer(juce::AudioBuffer<float>* source);

    void copyLinearBuffer(int sourceChannel, float* destination) const noexcept;
    [[nodiscard]] auto getNumSamples() const noexcept -> int
    {
        return windowSize;
    }
    [[nodiscard]] auto isPrimed() const noexcept -> bool
    {
        return windowSize > 0 && samplesWritten >= windowSize;
    }

#ifdef UNIT_TESTING
public:
#else
private:
#endif
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AnalysisBuffer)
    juce::AudioBuffer<float> dataBuffer;
    int writeIdx {0};
    int windowSize {0};
    int samplesWritten {0};
};
} // namespace didi_compensator::core
