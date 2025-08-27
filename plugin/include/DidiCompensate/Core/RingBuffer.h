#pragma once

#include "Interpolation.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace audio_plugin::core {
enum class RingBufferStatus : int8_t { ok = 0, bufferUnderrun = 1, invalidArguments = 2, overrun = 3, cpuOverload = 4 };

constexpr uint32_t GENERAL_RING_TIMEBOUNDS_QUEUE_SIZE = 32;
constexpr uint32_t GENERAL_RING_TIMEBOUNDS_QUEUE_MASK = GENERAL_RING_TIMEBOUNDS_QUEUE_SIZE - 1;

class RingBuffer
{
public:
    RingBuffer() = default;
    ~RingBuffer();

    void allocate(int channels, uint32_t bufferSize);
    void deallocate();

    RingBufferStatus store(const juce::AudioBuffer<float>* sourceBuffer, int writeOffset);

    RingBufferStatus fetch(int numSamples, juce::AudioBuffer<float>* destinationBuffer, int delaySamples = 0);

    RingBufferStatus fetch(juce::AudioBuffer<float>* destinationBuffer,
                           uint32_t numFrames,
                           int delaySamples,
                           int sourceChannel,
                           int destinationChannel);

    RingBufferStatus fetch(juce::AudioBuffer<float>* destinationBuffer,
                           uint32_t numFrames,
                           int delaySamples,
                           int sourceChannel,
                           int destinationChannel,
                           float gain);

    RingBufferStatus fetchAdd(juce::AudioBuffer<float>* destinationBuffer, uint32_t numFrames, int delaySamples);

    RingBufferStatus fetchAdd(juce::AudioBuffer<float>* destinationBuffer,
                              uint32_t numFrames,
                              int delaySamples,
                              int sourceChannel,
                              int destinationChannel);

    RingBufferStatus fetchAdd(juce::AudioBuffer<float>* destinationBuffer,
                              uint32_t numFrames,
                              int delaySamples,
                              int sourceChannel,
                              int destinationChannel,
                              float gain);

    RingBufferStatus fetchInterpolated(juce::AudioBuffer<float>* destinationBuffer,
                                       uint32_t numFrames,
                                       int delaySamples1,
                                       int delaySamples2,
                                       int sourceChannel,
                                       int destinationChannel,
                                       int numSamplesToInterp);

    RingBufferStatus fetchInterpolatedAdd(juce::AudioBuffer<float>* destinationBuffer,
                                          uint32_t numFrames,
                                          int delaySamples1,
                                          int delaySamples2,
                                          int sourceChannel,
                                          int destinationChannel,
                                          int numSamplesToInterp);

    int32_t getOffset(int delaySamples, int numFrames);

#ifdef UNIT_TESTING
public:
#else
private:
#endif
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RingBuffer)
    int writeHead;
    uint32_t boundsHead;

    Interpolation interpolator;
    int numChannels {0};
    uint32_t size {0};
    juce::AudioBuffer<float> internalBuffer;

    struct Bounds {
        volatile int64_t start;
        volatile int64_t end;
        volatile uint32_t sequenceNumber;
    };

    std::array<RingBuffer::Bounds, GENERAL_RING_TIMEBOUNDS_QUEUE_SIZE> boundsRing;

    [[nodiscard]] int64_t start() const
    {
        return boundsRing[boundsHead & GENERAL_RING_TIMEBOUNDS_QUEUE_MASK].start;
    }
    [[nodiscard]] int64_t end() const
    {
        return boundsRing[boundsHead & GENERAL_RING_TIMEBOUNDS_QUEUE_MASK].end;
    }
    void updateBounds(int64_t newStart, int64_t newEnd);

    void copyFromBuffer(int destStartSample,
                        const juce::AudioBuffer<float>* sourceBuffer,
                        int sourceStartSample,
                        int numSamples,
                        juce::AudioBuffer<float>* destinationBuffer);

    static void copyFromBufferRegion(int destStartSample,
                                     juce::AudioBuffer<float>* destinationBuffer,
                                     int sourceStartSample,
                                     juce::AudioBuffer<float>* sourceBuffer,
                                     int numSamples);

    void copyFromBufferRegion(int destStartSample,
                              juce::AudioBuffer<float>* destinationBuffer,
                              int sourceStartSample,
                              int numSamples,
                              juce::AudioBuffer<float>* sourceBuffer,
                              int sourceChannel,
                              int destinationChannel);

    void copyFromBufferRegion(int destStartSample,
                              juce::AudioBuffer<float>* destinationBuffer,
                              int sourceStartSample,
                              int numSamples,
                              juce::AudioBuffer<float>* sourceBuffer,
                              int sourceChannel,
                              int destinationChannel,
                              float gain);

    void copyFromBufferRegionAdd(int destStartSample,
                                 juce::AudioBuffer<float>* destinationBuffer,
                                 int sourceStartSample,
                                 int numSamples,
                                 juce::AudioBuffer<float>* sourceBuffer);
    void copyFromBufferRegionAdd(int destStartSample,
                                 juce::AudioBuffer<float>* destinationBuffer,
                                 int sourceStartSample,
                                 int numSamples,
                                 juce::AudioBuffer<float>* sourceBuffer,
                                 int sourceChannel,
                                 int destinationChannel);

    void addBuffer(int destChannel,
                   juce::AudioBuffer<float>* dest,
                   int destStartSample,
                   const juce::AudioBuffer<float>* source,
                   int sourceChannel,
                   int sourceStartSample,
                   int numSamples,
                   float gain);
};
} // namespace audio_plugin::core
