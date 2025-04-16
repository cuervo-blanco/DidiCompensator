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

    RMJuceBufferError write(const juce::AudioBuffer<float>* buffer, uint32_t framesToWrite, int writeOffset);
    RMJuceBufferError readTo(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples);
    RMJuceBufferError
        readTo(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples, int ChSource, int ChDest);
    RMJuceBufferError readTo(juce::AudioBuffer<float>* abl,
                             uint32_t nFrames,
                             int delayInSamples,
                             int ChSource,
                             int ChDest,
                             float Level);
    RMJuceBufferError FetchMov(juce::AudioBuffer<float>* abl,
                               uint32_t nFrames,
                               int delayInSamples1,
                               int delayInSamples2,
                               int ChSource,
                               int ChDest,
                               int numSplsInterp);

    RMJuceBufferError FetchAdd(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples);
    RMJuceBufferError
        FetchAdd(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples, int ChSource, int ChDest);
    RMJuceBufferError FetchAdd(juce::AudioBuffer<float>* abl,
                               uint32_t nFrames,
                               int delayInSamples,
                               int ChSource,
                               int ChDest,
                               float Level);
    RMJuceBufferError FetchMovAdd(juce::AudioBuffer<float>* abl,
                                  uint32_t nFrames,
                                  int delayInSamples1,
                                  int delayInSamples2,
                                  int ChSource,
                                  int ChDest,
                                  int numSplsInterp);

    int32_t getOffset(int dlyInSamples, int nFrames);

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

    inline bool CAAtomicCompareAndSwap32Barrier(int32_t oldValue, int32_t newValue, volatile int32_t* theValue);

    inline uint32_t NextPowerOfTwo(uint32_t x);
    inline uint32_t Log2Ceil(uint32_t x);
    inline uint32_t CountLeadingZeroes(uint32_t arg);
    Interpolation interpolator;
};
