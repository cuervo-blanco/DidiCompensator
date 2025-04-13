#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

class Interpolation {
public:
    //==============================================================================
    Interpolation();
    ~Interpolation();

    //==============================================================================
    void Interpolate(int FR, float y1, float y2, float y3, float y4, int pasos);

    void initialise(int numCh);

    float getNextValue(int FR, int idx);

    bool isInterpolating(int FR);

    int getDifferenceVectors(float y1, float y2, float y3, float y4);

private:
    //==============================================================================
    // Your private member variables go here...

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Interpolation)

    juce::Array<float> BDDInterpolation;

    //using Interpolador = juce::dsp::DelayLineInterpolationTypes::Lagrange3rd;
    //juce::dsp::DelayLine<float, Interpolador>* pDelay;
};

enum {
    kRMJuceBufferError_OK = 0,
    kRMJuceBufferError_TooMuch =
        3, // fetch start time is earlier than buffer start time and fetch end time is later than buffer end time
    kRMJuceBufferError_CPUOverload =
        4 // the reader is unable to get enough CPU cycles to capture a consistent snapshot of the time bounds
};

typedef int32_t RMJuceBufferError;
const uint32_t kGeneralRingTimeBoundsQueueSize = 32;
const uint32_t kGeneralRingTimeBoundsQueueMask = kGeneralRingTimeBoundsQueueSize - 1;

class RingBuffer : public juce::Component {
public:
    typedef int64_t SampleTime;
    RingBuffer();
    ~RingBuffer() override;
    void Allocate(int nChannels, uint32_t capacityFrames); // capacityFrames will be rounded up to a power of 2
    void Deallocate();

    RMJuceBufferError Store(const juce::AudioBuffer<float>* abl, uint32_t nFrames, int writeOffset);
    // Copy nFrames of data into the ring buffer at the specified sample time.
    // The sample time should normally increase sequentially, though gaps
    // are filled with zeroes. A sufficiently large gap effectively empties
    // the buffer before storing the new data.

    // If frameNumber is less than the previous frame number, the behavior is undefined.

    // Return false for failure (buffer not large enough).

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
    uint32_t mNumSamples; // per channel, must be a power of 2
    //uint32_t                    mCapacityFramesMask;
    juce::AudioBuffer<float> JuceBuffer;
    int StartWriteFrame;

    // range of valid sample time in the buffer
    typedef struct {
        volatile SampleTime mStartTime;
        volatile SampleTime mEndTime;
        volatile uint32_t mUpdateCounter;
    } TimeBounds;

    RingBuffer::TimeBounds mTimeBoundsQueue[kGeneralRingTimeBoundsQueueSize];
    uint32_t mTimeBoundsQueuePtr;
    // these should only be called from Store.
    SampleTime StartTime() const {
        return mTimeBoundsQueue[mTimeBoundsQueuePtr & kGeneralRingTimeBoundsQueueMask].mStartTime;
    }
    SampleTime EndTime() const {
        return mTimeBoundsQueue[mTimeBoundsQueuePtr & kGeneralRingTimeBoundsQueueMask].mEndTime;
    }
    void SetTimeBounds(SampleTime startTime, SampleTime endTime);

    // == CA Atomic

    inline bool CAAtomicCompareAndSwap32Barrier(int32_t oldValue, int32_t newValue, volatile int32_t* theValue);

    // === CA Bit Operations
    inline uint32_t NextPowerOfTwo(uint32_t x);
    inline uint32_t Log2Ceil(uint32_t x);
    inline uint32_t CountLeadingZeroes(uint32_t arg);
    Interpolation mInterpolation;
};
