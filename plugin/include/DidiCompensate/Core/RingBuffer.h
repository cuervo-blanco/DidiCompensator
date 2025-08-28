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

    RingBufferStatus fetch(int numSamples, juce::AudioBuffer<float>* destination, int delaySamples = 0);

    RingBufferStatus fetch(juce::AudioBuffer<float>* destination,
                           int destChannel,
                           int sourceChannel,
                           int numSamples,
                           int delaySamples);

    RingBufferStatus fetch(juce::AudioBuffer<float>* destination,
                           int destChannel,
                           int sourceChannel,
                           int numSamples,
                           int delaySamples,
                           float gain);

    RingBufferStatus fetchAdd(juce::AudioBuffer<float>* destination, int numSamples, int delaySamples);

    RingBufferStatus fetchAdd(juce::AudioBuffer<float>* destination,
                              int destChannel,
                              int sourceChannel,
                              int numSamples,
                              int delaySamples);

    RingBufferStatus fetchAdd(juce::AudioBuffer<float>* destination,
                              int destChannel,
                              int sourceChannel,
                              int numSamples,
                              int delaySamples,
                              float gain);

    RingBufferStatus fetchInterpolated(juce::AudioBuffer<float>* destination,
                                       int destChannel,
                                       int sourceChannel,
                                       int numSamples,
                                       int delaySamples1,
                                       int delaySamples2,
                                       int numSamplesToInterp);

    RingBufferStatus fetchInterpolatedAdd(juce::AudioBuffer<float>* destination,
                                          int destChannel,
                                          int sourceChannel,
                                          int numSamples,
                                          int delaySamples1,
                                          int delaySamples2,
                                          int numSamplesToInterp);

    int32_t getOffset(int numSamples, int delaySamples);

#ifdef UNIT_TESTING
public:
#else
private:
#endif
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RingBuffer)
    int writeHead;
    uint32_t boundsLogHead;

    Interpolation interpolator;
    int numChannels {0};
    uint32_t size {0};
    juce::AudioBuffer<float> internalBuffer;

    struct Bounds {
        volatile int64_t start;
        volatile int64_t end;
        volatile uint32_t sequenceNumber;
    };

    std::array<RingBuffer::Bounds, GENERAL_RING_TIMEBOUNDS_QUEUE_SIZE> boundsLog;

    [[nodiscard]] int64_t start() const
    {
        return boundsLog[boundsLogHead & GENERAL_RING_TIMEBOUNDS_QUEUE_MASK].start;
    }
    [[nodiscard]] int64_t end() const
    {
        return boundsLog[boundsLogHead & GENERAL_RING_TIMEBOUNDS_QUEUE_MASK].end;
    }
    void updateBounds(int64_t newStart, int64_t newEnd);

    void copyFromBuffer(juce::AudioBuffer<float>* destination,
                        int destStartSample,
                        const juce::AudioBuffer<float>* sourceBuffer,
                        int sourceStartSample,
                        int numSamples);

    static void copyFromBufferRegion(juce::AudioBuffer<float>* destination,
                                     int destStartSample,
                                     juce::AudioBuffer<float>* sourceBuffer,
                                     int sourceStartSample,
                                     int numSamples);

    void copyFromBufferRegion(juce::AudioBuffer<float>* destination,
                              int destChannel,
                              int destStartSample,
                              juce::AudioBuffer<float>* sourceBuffer,
                              int sourceChannel,
                              int sourceStartSample,
                              int numSamples);

    void copyFromBufferRegion(juce::AudioBuffer<float>* destination,
                              int destChannel,
                              int destStartSample,
                              juce::AudioBuffer<float>* sourceBuffer,
                              int sourceChannel,
                              int sourceStartSample,
                              int numSamples,
                              float gain);

    void copyFromBufferRegionAdd(juce::AudioBuffer<float>* destination,
                                 int destStartSample,
                                 juce::AudioBuffer<float>* sourceBuffer,
                                 int sourceStartSample,
                                 int numSamples);
    void copyFromBufferRegionAdd(juce::AudioBuffer<float>* destination,
                                 int destChannel,
                                 int destStartSample,
                                 juce::AudioBuffer<float>* sourceBuffer,
                                 int sourceChannel,
                                 int sourceStartSample,
                                 int numSamples);

    void addBuffer(juce::AudioBuffer<float>* destination,
                   int destChannel,
                   int destStartSample,
                   const juce::AudioBuffer<float>* source,
                   int sourceChannel,
                   int sourceStartSample,
                   int numSamples,
                   float gain);
};
} // namespace audio_plugin::core
