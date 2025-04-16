#pragma once

#include "Interpolation.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

enum { kRMJuceBufferError_OK = 0, kRMJuceBufferError_TooMuch = 3, kRMJuceBufferError_CPUOverload = 4 };

typedef int32_t RMJuceBufferError;
const uint32_t generalRingTimeBoundsQueueSize = 32;
const uint32_t generalRingTimeBoundsQueueMask = generalRingTimeBoundsQueueSize - 1;

class RingBuffer : public juce::Component {
public:
    typedef int64_t SampleTime;
    RingBuffer();
    ~RingBuffer() override;

    void allocate(int nChannels, uint32_t capacityFrames);
    void deallocate();

    RMJuceBufferError store(const juce::AudioBuffer<float>* sourceBuffer, uint32_t numFrames, int writeOffset);

    RMJuceBufferError fetch(juce::AudioBuffer<float>* destinationBuffer, uint32_t numFrames, int delaySamples);
    RMJuceBufferError fetch(juce::AudioBuffer<float>* destinationBuffer,
                            uint32_t numFrames,
                            int delaySamples,
                            int sourceChannel,
                            int destinationChannel);
    RMJuceBufferError fetch(juce::AudioBuffer<float>* destinationBuffer,
                            uint32_t numFrames,
                            int delaySamples,
                            int sourceChannel,
                            int destinationChannel,
                            float gain);

    RMJuceBufferError fetchAdd(juce::AudioBuffer<float>* destinationBuffer, uint32_t numFrames, int delaySamples);
    RMJuceBufferError fetchAdd(juce::AudioBuffer<float>* destinationBuffer,
                               uint32_t numFrames,
                               int delaySamples,
                               int sourceChannel,
                               int destinationChannel);
    RMJuceBufferError fetchAdd(juce::AudioBuffer<float>* destinationBuffer,
                               uint32_t numFrames,
                               int delaySamples,
                               int sourceChannel,
                               int destinationChannel,
                               float gain);

    RMJuceBufferError fetchInterpolated(juce::AudioBuffer<float>* destinationBuffer,
                                        uint32_t numFrames,
                                        int delaySamples1,
                                        int delaySamples2,
                                        int sourceChannel,
                                        int destinationChannel,
                                        int numSamplesToInterp);
    RMJuceBufferError fetchInterpolatedAdd(juce::AudioBuffer<float>* destinationBuffer,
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
    int numChannels;
    uint32_t ringCapacity;
    juce::AudioBuffer<float> internalBuffer;

    typedef struct {
        volatile SampleTime startTime;
        volatile SampleTime endTime;
        volatile uint32_t updateCounter;
    } TimeBounds;

    RingBuffer::TimeBounds timeBoundsQueue[generalRingTimeBoundsQueueSize];
    uint32_t timeBoundsQueuePtr;
    SampleTime startTime() const {
        return timeBoundsQueue[timeBoundsQueuePtr & generalRingTimeBoundsQueueMask].startTime;
    }
    SampleTime endTime() const {
        return timeBoundsQueue[timeBoundsQueuePtr & generalRingTimeBoundsQueueMask].endTime;
    }
    void updateTimeBounds(SampleTime newStartTime, SampleTime newEndTime);

    inline bool atomicCompareAndSwap(int32_t oldValue, int32_t newValue, volatile int32_t* theValue);

    inline uint32_t nextPowerOfTwo(uint32_t x);
    inline uint32_t log2Ceil(uint32_t x);
    inline uint32_t countLeadingZeroes(uint32_t arg);
    Interpolation interpolator;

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
