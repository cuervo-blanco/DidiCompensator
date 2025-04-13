#pragma once

#include "Interpolation.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

enum { kRMJuceBufferError_OK = 0, kRMJuceBufferError_TooMuch = 3, kRMJuceBufferError_CPUOverload = 4 };

typedef int32_t RMJuceBufferError;
const uint32_t kGeneralRingTimeBoundsQueueSize = 32;
const uint32_t kGeneralRingTimeBoundsQueueMask = kGeneralRingTimeBoundsQueueSize - 1;

class RingBuffer : public juce::Component {
public:
    typedef int64_t SampleTime;
    RingBuffer();
    ~RingBuffer() override;
    void Allocate(int nChannels, uint32_t capacityFrames);
    void Deallocate();

    RMJuceBufferError Store(const juce::AudioBuffer<float>* abl, uint32_t nFrames, int writeOffset);

    RMJuceBufferError Fetch(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples);
    RMJuceBufferError
        Fetch(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples, int ChSource, int ChDest);
    RMJuceBufferError Fetch(juce::AudioBuffer<float>* abl,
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

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RingBuffer)
    int mNumberChannels;
    uint32_t mNumSamples;
    juce::AudioBuffer<float> JuceBuffer;
    int StartWriteFrame;

    typedef struct {
        volatile SampleTime mStartTime;
        volatile SampleTime mEndTime;
        volatile uint32_t mUpdateCounter;
    } TimeBounds;

    RingBuffer::TimeBounds mTimeBoundsQueue[kGeneralRingTimeBoundsQueueSize];
    uint32_t mTimeBoundsQueuePtr;
    SampleTime StartTime() const {
        return mTimeBoundsQueue[mTimeBoundsQueuePtr & kGeneralRingTimeBoundsQueueMask].mStartTime;
    }
    SampleTime EndTime() const {
        return mTimeBoundsQueue[mTimeBoundsQueuePtr & kGeneralRingTimeBoundsQueueMask].mEndTime;
    }
    void SetTimeBounds(SampleTime startTime, SampleTime endTime);

    inline bool CAAtomicCompareAndSwap32Barrier(int32_t oldValue, int32_t newValue, volatile int32_t* theValue);

    inline uint32_t NextPowerOfTwo(uint32_t x);
    inline uint32_t Log2Ceil(uint32_t x);
    inline uint32_t CountLeadingZeroes(uint32_t arg);
    Interpolation mInterpolation;
};
