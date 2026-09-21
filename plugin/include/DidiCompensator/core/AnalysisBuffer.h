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

    void initialize(int numChannels, int bufferSize, int numBlocks);
    void clear();
    void pushBuffer(juce::AudioBuffer<float>* source);

    [[nodiscard]] auto copyLinearBuffer(int sourceChannel) const -> juce::AudioBuffer<float>;
    [[nodiscard]] auto getNumSamples() const noexcept -> int
    {
        return dataBuffer.getNumSamples();
    }
    [[nodiscard]] auto isPrimed() const noexcept -> bool
    {
        return blocksWritten >= numBlocks;
    }

#ifdef UNIT_TESTING
public:
#else
private:
#endif
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AnalysisBuffer)
    juce::AudioBuffer<float> dataBuffer;
    int writeIdx {0};
    int bufferSize {0};
    int numBlocks {0};
    int blocksWritten {0};
};
} // namespace didi_compensator::core
