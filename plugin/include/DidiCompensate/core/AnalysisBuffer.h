#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace didi_compensate::core {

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

    [[nodiscard]] juce::AudioBuffer<float> copyLinearBuffer(int sourceChannel) const;
    [[nodiscard]] int getNumSamples() const noexcept
    {
        return dataBuffer.getNumSamples();
    }
    [[nodiscard]] bool isPrimed() const noexcept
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
} // namespace didi_compensate::core
