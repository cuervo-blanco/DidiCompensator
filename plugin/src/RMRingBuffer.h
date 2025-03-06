/*
  ==============================================================================

    RMRingBuffer.h
    Created: 24 May 2021 11:14:22am
    Author:  Raymi Morales

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>

//==============================================================================
/*
 Declare Ring Bufer in .h
 RMRingBuffer mRingBuffer;
 
 Allocate in .cpp   (PrepareToPlay)
 mRingBuffer.Allocate(numChannels, numSamples);
 
 // add buffer to ringBuffer
 mRingBuffer.Store(bufferToFill.buffer, bufferToFill.buffer->getNumSamples(), 0);

 // get from rinbBuffer
 mRingBuffer.Fetch(bufferToFill.buffer, bufferToFill.buffer->getNumSamples(), dlyInSamples, ChSource, ChDest);
 
 mRingBuffer.mRingBuffer.FetchMovCrossFade(bufferToFill.buffer, bufferToFill.buffer->getNumSamples(), dlyInSamples1, dlyInSamples2, ChSource, ChDest, numSplsCrossFade);
 
 FetchMovInterp(bufferToFill.buffer, bufferToFill.buffer->getNumSamples(), dlyInSamples1, dlyInSamples2, ChSource, ChDest, numSplsInterp);
*/
class Interpolation
{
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
    // Your private member variaudioBufferLengthes go here...

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Interpolation)

    juce::Array<float> BDDInterpolation;
    
    //using Interpolador = juce::dsp::DelayLineInterpolationTypes::Lagrange3rd;
    //juce::dsp::DelayLine<float, Interpolador>* pDelay;
    
};

enum {
    kRMJuceBufferError_OK = 0,
    kRMJuceBufferError_TooMuch = 3, // fetch start time is earlier than buffer start time and fetch end time is later than buffer end time
    kRMJuceBufferError_CPUOverload = 4 // the reader is unaudioBufferLengthe to get enough CPU cycles to capture a consistent snapshot of the time bounds
};

typedef int32_t RMJuceBufferError;
const uint32_t kGeneralRingTimeBoundsQueueSize = 32;
const uint32_t kGeneralRingTimeBoundsQueueMask = kGeneralRingTimeBoundsQueueSize - 1;

class RMRingBuffer  : public juce::Component
{
public:
    typedef int64_t SampleTime;
    RMRingBuffer();
    ~RMRingBuffer() override;
    void Allocate(int nChannels, uint32_t capacityFrames); // capacityFrames will be rounded up to a power of 2
    void Deallocate();
    
    RMJuceBufferError    Store(const juce::AudioBuffer<float>* audioBufferLength, uint32_t numberOfFrames, int writeOffset);
    // Copy numberOfFrames of data into the ring buffer at the specified sample time.
    // The sample time should normally increase sequentially, though gaps
    // are filled with zeroes. A sufficiently large gap effectively empties
    // the buffer before storing the new data.
    
    // If frameNumber is less than the previous frame number, the behavior is undefined.
    
    // Return false for failure (buffer not large enough).
    
    RMJuceBufferError    Fetch(
            juce::AudioBuffer<float>* audioBufferLength, 
            uint32_t numberOfFrames, 
            int delayInSamples);
    RMJuceBufferError    Fetch(
            juce::AudioBuffer<float>* audioBufferLength, 
            uint32_t numberOfFrames, int delayInSamples, int sourceChannel, int destinationChannel);
    //Nuevo
    RMJuceBufferError    FetchMoreThanBufferSize(juce::AudioBuffer<float>* audioBufferLength, uint32_t bufferSize, uint32_t numSamplesToCopy, int delayInSamples, int ChSource, int ChDest);
    RMJuceBufferError    Fetch(juce::AudioBuffer<float>* audioBufferLength, uint32_t numberOfFrames, int delayInSamples, int ChSource, int ChDest, float Level);
    RMJuceBufferError    FetchMovCrossFade(juce::AudioBuffer<float>* audioBufferLength, uint32_t numberOfFrames, int delayInSamples1, int delayInSamples2, int ChSource, int ChDest, int numSplsCrossFade);
    RMJuceBufferError    FetchMovCrossFadeAdd(juce::AudioBuffer<float>* audioBufferLength, uint32_t numberOfFrames, int delayInSamples1, int delayInSamples2, float amp1, float amp2, int ChSource, int ChDest, int numSplsCrossFade);
    RMJuceBufferError    FetchMovInterp(juce::AudioBuffer<float>* audioBufferLength, uint32_t numberOfFrames, int delayInSamples1, int delayInSamples2, int ChSource, int ChDest, int numSplsInterp);
    
    RMJuceBufferError    FetchAdd(juce::AudioBuffer<float>* audioBufferLength, uint32_t numberOfFrames, int delayInSamples);
    RMJuceBufferError    FetchAdd(juce::AudioBuffer<float>* audioBufferLength, uint32_t numberOfFrames, int delayInSamples, int ChSource, int ChDest);
    RMJuceBufferError    FetchAdd(juce::AudioBuffer<float>* audioBufferLength, uint32_t numberOfFrames, int delayInSamples, int ChSource, int ChDest, float Level);
    RMJuceBufferError    FetchMovAdd(juce::AudioBuffer<float>* audioBufferLength, uint32_t numberOfFrames, int delayInSamples1, int delayInSamples2, int ChSource, int ChDest, int numSplsInterp);
    //Nuevo
    float getMax(int channel, int delay, int numberOfSamples, int bufferSize);
    float getProm(int channel, int delay, int numberOfSamples, int bufferSize);
    
    int32_t getOffset(int delayInSamples, int numberOfFrames);
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RMRingBuffer)
    int                        mNumberChannels;
    uint32_t                    mNumSamples;        // per channel, must be a power of 2
    //uint32_t                    mCapacityFramesMask;
    juce::AudioBuffer<float>      JuceBuffer;
    int                     StartWriteFrame;
    
    // range of valid sample time in the buffer
    typedef struct {
        volatile SampleTime        mStartTime;
        volatile SampleTime        mEndTime;
        volatile uint32_t            mUpdateCounter;
    } TimeBounds;
    
    RMRingBuffer::TimeBounds mTimeBoundsQueue[kGeneralRingTimeBoundsQueueSize];
    uint32_t mTimeBoundsQueuePtr;
    // these should only be called from Store.
    SampleTime                StartTime() const { return mTimeBoundsQueue[mTimeBoundsQueuePtr & kGeneralRingTimeBoundsQueueMask].mStartTime; }
    SampleTime                EndTime()   const { return mTimeBoundsQueue[mTimeBoundsQueuePtr & kGeneralRingTimeBoundsQueueMask].mEndTime; }
    void                    SetTimeBounds(SampleTime startTime, SampleTime endTime);
    
    
    // == CA Atomic
    
    inline bool CAAtomicCompareAndSwap32Barrier(int32_t oldValue, int32_t newValue, volatile int32_t *theValue);
    
    // === CA Bit Operations
    inline uint32_t NextPowerOfTwo(uint32_t x);
    inline uint32_t Log2Ceil(uint32_t x);
    inline uint32_t CountLeadingZeroes(uint32_t arg);
    Interpolation mInterpolation;
};
