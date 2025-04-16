#pragma once

#include "Interpolation.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

enum class RingBufferStatus : int32_t {
    Ok = 0,
    BufferUnderrun = 1,
    InvalidArguments = 2,
    Overrun = 3,
    CpuOverload = 4
};

constexpr uint32_t GENERAL_RING_TIMEBOUNDS_QUEUE_SIZE = 32;
constexpr uint32_t GENERAL_RING_TIMEBOUNDS_QUEUE_MASK = GENERAL_RING_TIMEBOUNDS_QUEUE_SIZE - 1;

class RingBuffer {
public:
    using SampleTime = int64_t;

    RingBuffer() = default;
    ~RingBuffer();

    void allocate(int nChannels, uint32_t capacityFrames);
    void deallocate();

    RingBufferStatus store(const juce::AudioBuffer<float>* sourceBuffer, uint32_t numFrames, int writeOffset);

    RingBufferStatus fetch(juce::AudioBuffer<float>* destinationBuffer, uint32_t numFrames, int delaySamples);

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
    uint32_t timeBoundsQueuePtr;

    int numChannels {0};
    uint32_t ringCapacity {0};
    juce::AudioBuffer<float> internalBuffer;

    Interpolation interpolator;

    struct TimeBounds {
        volatile SampleTime startTime;
        volatile SampleTime endTime;
        volatile uint32_t updateCounter;
    };

    RingBuffer::TimeBounds timeBoundsQueue[GENERAL_RING_TIMEBOUNDS_QUEUE_SIZE];
    SampleTime startTime() const {
        return timeBoundsQueue[timeBoundsQueuePtr & GENERAL_RING_TIMEBOUNDS_QUEUE_MASK].startTime;
    }
    SampleTime endTime() const {
        return timeBoundsQueue[timeBoundsQueuePtr & GENERAL_RING_TIMEBOUNDS_QUEUE_MASK].endTime;
    }
    void updateTimeBounds(SampleTime newStartTime, SampleTime newEndTime);

    inline bool atomicCompareAndSwap(int32_t oldValue, int32_t newValue, volatile int32_t* theValue);

    inline uint32_t nextPowerOfTwo(uint32_t x);
    inline uint32_t log2Ceil(uint32_t x);
    inline uint32_t countLeadingZeroes(uint32_t arg);

    void copyFromBuffer(int destStartSample,
                        const juce::AudioBuffer<float>* sourceBuffer,
                        int sourceStartSample,
                        int numSamples,
                        juce::AudioBuffer<float>* destinationBuffer);

    void copyFromBufferRegion(juce::AudioBuffer<float>* destinationBuffer,
                              int destStartSample,
                              int sourceStartSample,
                              int numSamples,
                              juce::AudioBuffer<float>* sourceBuffer);

    void copyFromBufferRegion(juce::AudioBuffer<float>* destinationBuffer,
                              int destStartSample,
                              int sourceStartSample,
                              int numSamples,
                              juce::AudioBuffer<float>* sourceBuffer,
                              int sourceChannel,
                              int destinationChannel);

    void copyFromBufferRegion(juce::AudioBuffer<float>* destinationBuffer,
                              int destStartSample,
                              int sourceStartSample,
                              int numSamples,
                              juce::AudioBuffer<float>* sourceBuffer,
                              int sourceChannel,
                              int destinationChannel,
                              float gain);

    void copyFromBufferRegionAdd(juce::AudioBuffer<float>* destinationBuffer,
                                 int destStartSample,
                                 int sourceStartSample,
                                 int numSamples,
                                 juce::AudioBuffer<float>* sourceBuffer);
    void copyFromBufferRegionAdd(juce::AudioBuffer<float>* destinationBuffer,
                                 int destStartSample,
                                 int sourceStartSample,
                                 int numSamples,
                                 juce::AudioBuffer<float>* sourceBuffer,
                                 int sourceChannel,
                                 int destinationChannel);

    void addBuffer(juce::AudioBuffer<float>* dest,
                   int destChannel,
                   int destStartSample,
                   const juce::AudioBuffer<float>* source,
                   int sourceChannel,
                   int sourceStartSample,
                   int numSamples,
                   float gain);
};
