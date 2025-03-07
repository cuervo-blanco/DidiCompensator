#include "DidiCompensate/RMRingBuffer.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <atomic>
#include <algorithm>
#include <vector>
#include <cassert>



RMRingBuffer::RMRingBuffer()
{
    mNumberChannels = 0;
    mNumSamples = 0;
}

RMRingBuffer::~RMRingBuffer()
{
    Deallocate();
}

void RMRingBuffer::Allocate(int nChannels, uint32_t capacityFrames)
{
    Deallocate();
    capacityFrames = NextPowerOfTwo(capacityFrames);
    
    JuceBuffer.setSize(nChannels, static_cast<int>(capacityFrames));
    JuceBuffer.clear();
    mNumberChannels = nChannels;
    mNumSamples = capacityFrames;
    mInterpolation.initialise(nChannels);
    
    for (uint32_t i = 0; i<kGeneralRingTimeBoundsQueueSize; ++i)
    {
        mTimeBoundsQueue[i].mStartTime = 0;
        mTimeBoundsQueue[i].mEndTime = 0;
        mTimeBoundsQueue[i].mUpdateCounter = 0;
    }
    mTimeBoundsQueuePtr = 0;
}

void RMRingBuffer::Deallocate()
{
    mNumberChannels = 0;
    mNumSamples = 0;
    JuceBuffer.setSize(0,0);
}

inline void StoreABL(int destinationOffset, const juce::AudioBuffer<float>* abl, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer)
{
    int nchannels = std::min(abl->getNumChannels(), JBuffer->getNumChannels());
    
    while (--nchannels >= 0) {
        if (srcOffset > abl->getNumSamples()) continue;
        
        JBuffer->copyFrom(nchannels, destinationOffset, *abl, nchannels, srcOffset, std::min(nbytes, abl->getNumSamples() - srcOffset));
    }
}

RMJuceBufferError RMRingBuffer::Store(const juce::AudioBuffer<float>* abl, uint32_t framesToWrite, int writeOffset)
{
    uint32_t startWrite = (mTimeBoundsQueuePtr * framesToWrite) + static_cast<uint32_t>(writeOffset);
    
    if (framesToWrite == 0)
        return kRMJuceBufferError_OK;
    
    if (framesToWrite > mNumSamples)
        return kRMJuceBufferError_TooMuch;        // too big!
    
    SampleTime endWrite = startWrite + framesToWrite;
    
    if (startWrite < EndTime()) {
        // going backwards, throw everything out
        SetTimeBounds(startWrite, startWrite);
    } else if (endWrite - StartTime() <= mNumSamples) {
        // the buffer has not yet wrapped and will not need to
    } else {
        // advance the start time past the region we are about to overwrite
        startWrite = startWrite % mNumSamples;    // one buffer of time behind where we're writing
        endWrite = startWrite + framesToWrite;;
    }
    
    
    uint32_t destOffset = (mNumSamples - startWrite) % mNumSamples;
    
    if ((startWrite + framesToWrite) <= mNumSamples)
    {
        StoreABL(static_cast<int>(startWrite), abl, 0, static_cast<int>(framesToWrite), &JuceBuffer);
        StartWriteFrame = static_cast<int>(startWrite);
    }
    else {
        
        StoreABL((static_cast<int>(mNumSamples) - static_cast<int>(destOffset)), abl, 0, static_cast<int>(destOffset), &JuceBuffer);
        StoreABL(0, abl, static_cast<int>(destOffset), static_cast<int>(framesToWrite) - static_cast<int>(destOffset), &JuceBuffer);
        StartWriteFrame = static_cast<int>(mNumSamples) - static_cast<int>(destOffset);
    }

    SetTimeBounds(StartTime(), endWrite);
    
    return kRMJuceBufferError_OK;    // success
}

inline void FetchABL(juce::AudioBuffer<float>* abl, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer)
{
    int nchannels = std::min(abl->getNumChannels(), JBuffer->getNumChannels());
    
    while (--nchannels >= 0) {
        if (destOffset > JBuffer->getNumSamples()) continue;
        abl->copyFrom(nchannels, destOffset, *JBuffer, nchannels, srcOffset, std::min(nbytes, abl->getNumSamples()));
    }
}

inline void FetchABLAdd(juce::AudioBuffer<float>* abl, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer)
{
    int nchannels = std::min(abl->getNumChannels(), JBuffer->getNumChannels());
    
    while (--nchannels >= 0) {
        if (destOffset > JBuffer->getNumSamples()) continue;
        abl->addFrom(nchannels, destOffset, *JBuffer, nchannels, srcOffset, std::min(nbytes, abl->getNumSamples()));
    }
}

inline void FetchABL(juce::AudioBuffer<float>* abl, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer, int ChSource, int ChDest)
{
    if (destOffset < JBuffer->getNumSamples()) {
        abl->copyFrom(ChDest, destOffset, *JBuffer, ChSource, srcOffset, std::min(nbytes, abl->getNumSamples()));
    }
}

inline void FetchABLAdd(juce::AudioBuffer<float>* abl, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer, int ChSource, int ChDest)
{
    if (destOffset < JBuffer->getNumSamples()) {
        abl->addFrom(ChDest, destOffset, *JBuffer, ChSource, srcOffset, std::min(nbytes, abl->getNumSamples()));
    }
}

inline void sumarBuffer (juce::AudioBuffer<float>* dest,
            int destChannel,
            int destStartSample,
            const juce::AudioBuffer<float>* source,
            int sourceChannel,
            int sourceStartSample,
            int numSamples,
            float level)
{
    jassert (juce::isPositiveAndBelow (destChannel, dest->getNumChannels()));
    jassert (destStartSample >= 0 && numSamples >= 0 && destStartSample + numSamples <= dest->getNumSamples());
    jassert (juce::isPositiveAndBelow (sourceChannel, source->getNumChannels()));
    jassert (sourceStartSample >= 0 && sourceStartSample + numSamples <= source->getNumSamples());
    
    if (std::fabs(level - 0.0f) < EPS && numSamples > 0)
    {
        auto* d = dest->getWritePointer(destChannel, destStartSample);
        auto* s = source->getReadPointer(sourceChannel, sourceStartSample);
        if (level != 1.0f)
            juce::FloatVectorOperations::addWithMultiply (d, s, level, numSamples);
        else
            juce::FloatVectorOperations::add (d, s, numSamples);
    }
}

inline void FetchABL(juce::AudioBuffer<float>* abl, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer, int ChSource, int ChDest, float level){
    if (destOffset < JBuffer->getNumSamples()) {
        sumarBuffer(abl, ChDest, destOffset, JBuffer, ChSource, srcOffset, std::min(nbytes, abl->getNumSamples()), level);
    }
}

RMJuceBufferError RMRingBuffer::Fetch(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples) {
    int startRead = (static_cast<int>((mTimeBoundsQueuePtr - 1) * nFrames) - delayInSamples) % static_cast<int>(mNumSamples);
    
    if (nFrames == 0)
        return kRMJuceBufferError_OK;
    
    int32_t sourceOffset = (static_cast<int32_t>(mNumSamples) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(mNumSamples);
    
    
    if ((static_cast<int>(sourceOffset) + static_cast<int>(nFrames)) <= static_cast<int>(mNumSamples)) {
        FetchABL(abl, 0, static_cast<int>(sourceOffset), static_cast<int>(nFrames), &JuceBuffer);
    } else {
        FetchABL(abl, 0, static_cast<int>(sourceOffset), static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset), &JuceBuffer);
        FetchABL(abl, static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset), 0, static_cast<int>(nFrames) - (static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset)), &JuceBuffer);
    }
    
    return kRMJuceBufferError_OK;
}

RMJuceBufferError    RMRingBuffer::Fetch(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples, int ChSource, int ChDest)
{
    int startRead = (static_cast<int>(((mTimeBoundsQueuePtr - 1)) * nFrames) - delayInSamples) % static_cast<int>(mNumSamples);
    
    if (nFrames == 0)
        return kRMJuceBufferError_OK;
    
    int32_t sourceOffset = (static_cast<int32_t>(mNumSamples) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(mNumSamples);
    
    if ((sourceOffset + static_cast<int32_t>(nFrames)) <= static_cast<int32_t>(mNumSamples)) {
        FetchABL(abl, 0, static_cast<int>(sourceOffset), static_cast<int>(nFrames), &JuceBuffer, ChSource, ChDest);
    } else {
        FetchABL(abl, 0, static_cast<int>(sourceOffset), static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset), &JuceBuffer, ChSource, ChDest);
        FetchABL(abl, static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset), 0, static_cast<int>(nFrames) - (static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset)), &JuceBuffer, ChSource, ChDest);
    }
    
    return kRMJuceBufferError_OK;
}

RMJuceBufferError RMRingBuffer::FetchMoreThanBufferSize(juce::AudioBuffer<float>* abl, uint32_t bufferSize, uint32_t numSamplesToCopy, int delayInSamples, int ChSource, int ChDest) 
{
    int startRead = ((static_cast<int>(mTimeBoundsQueuePtr - 1) * static_cast<int>(bufferSize)) - delayInSamples) % static_cast<int>(mNumSamples);
    
    if (bufferSize == 0)
        return kRMJuceBufferError_OK;
    
    int32_t sourceOffset = (static_cast<int32_t>(mNumSamples) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(mNumSamples);
    
    if ((sourceOffset + static_cast<int32_t>(numSamplesToCopy)) <= static_cast<int32_t>(mNumSamples)) {
        FetchABL(abl, 0, static_cast<int>(sourceOffset), static_cast<int>(numSamplesToCopy), &JuceBuffer, ChSource, ChDest);
    } else {
        FetchABL(abl, 0, static_cast<int>(sourceOffset), static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset), &JuceBuffer, ChSource, ChDest);
        FetchABL(abl, static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset), 0, static_cast<int>(numSamplesToCopy) - (static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset)), &JuceBuffer, ChSource, ChDest);
    }
    
    return kRMJuceBufferError_OK;
}

RMJuceBufferError RMRingBuffer::Fetch(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples, int ChSource, int ChDest, float level)
{
    int startRead = ((static_cast<int>(mTimeBoundsQueuePtr - 1) * static_cast<int>(nFrames)) - delayInSamples) % static_cast<int>(mNumSamples);
    if (nFrames == 0)
        return kRMJuceBufferError_OK;
    int32_t sourceOffset = (static_cast<int32_t>(mNumSamples) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(mNumSamples);
    if ((sourceOffset + static_cast<int32_t>(nFrames)) <= static_cast<int32_t>(mNumSamples)) {
        FetchABL(abl, 0, static_cast<int>(sourceOffset), static_cast<int>(nFrames), &JuceBuffer, ChSource, ChDest, level);
    } else {
        FetchABL(abl, 0, static_cast<int>(sourceOffset), static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset), &JuceBuffer, ChSource, ChDest, level);
        FetchABL(abl, static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset), 0, static_cast<int>(nFrames) - (static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset)), &JuceBuffer, ChSource, ChDest, level);
    }
    return kRMJuceBufferError_OK;
}

int32_t RMRingBuffer::getOffset(int dlyInSamples, int nFrames) {
    int startRead = ((static_cast<int>(mTimeBoundsQueuePtr - 1) * nFrames) - dlyInSamples) % static_cast<int>(mNumSamples);
    int32_t offset = (static_cast<int32_t>(mNumSamples) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(mNumSamples);
    return offset;
}

RMJuceBufferError RMRingBuffer::FetchMovCrossFade(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples1, int delayInSamples2, int ChSource, int ChDest, int numSplsCrossFade){

    if (numSplsCrossFade > static_cast<int>(nFrames)) {
        nFrames = static_cast<uint32_t>(numSplsCrossFade);
    }

    if (nFrames == 0)
        return kRMJuceBufferError_OK;
    
    int32_t sourceOffset1 = getOffset(delayInSamples1, static_cast<int>(nFrames));
    int32_t sourceOffset2 = getOffset(delayInSamples2 - numSplsCrossFade, static_cast<int>(nFrames));
    
    float fact = 1.0f/float(numSplsCrossFade);
    
    for (int i = 0; i < numSplsCrossFade; i++) {
        int off1 = (sourceOffset1+i) % JuceBuffer.getNumSamples();
        float sample1 = JuceBuffer.getSample(ChSource, off1);
        int off = sourceOffset2 - (numSplsCrossFade-i);
        if (off < 0) {
            off = static_cast<int>(mNumSamples) + off;
        }
        float sample2 = JuceBuffer.getSample(ChSource, off);
        float sample = (sample1 * (1-(fact*i))) + (sample2 * (fact*i));
        abl->setSample(ChDest, i, sample);
    }

    if ((sourceOffset2 + (static_cast<int32_t>(nFrames)-static_cast<int32_t>(numSplsCrossFade))) <= static_cast<int32_t>(mNumSamples)) {
        FetchABL(abl, static_cast<int>(numSplsCrossFade), static_cast<int>(sourceOffset2), static_cast<int>(nFrames) - static_cast<int>(numSplsCrossFade), &JuceBuffer, ChSource, ChDest);
    } else {
        FetchABL(abl, static_cast<int>(numSplsCrossFade), static_cast<int>(sourceOffset2), static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset2), &JuceBuffer, ChSource, ChDest);
        FetchABL(abl, static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset2) + static_cast<int>(numSplsCrossFade), 0, (static_cast<int>(nFrames) - (static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset2)))-numSplsCrossFade, &JuceBuffer, ChSource, ChDest);
    }
    
    return kRMJuceBufferError_OK;
}

RMJuceBufferError RMRingBuffer::FetchMovCrossFadeAdd(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples1, int delayInSamples2, float amp1, float amp2, int ChSource, int ChDest, int numSplsCrossFade){
    if (numSplsCrossFade > static_cast<int>(nFrames)) {
        nFrames = static_cast<uint32_t>(numSplsCrossFade);
    }
    if (nFrames == 0)
        return kRMJuceBufferError_OK;
    
    int32_t sourceOffset1 = getOffset(delayInSamples1, static_cast<int>(nFrames));
    int32_t sourceOffset2 = getOffset(delayInSamples2 - numSplsCrossFade, static_cast<int>(nFrames));
    
    float fact = 1.0f/float(numSplsCrossFade);
    
    for (int i = 0; i < numSplsCrossFade; i++) {
        int off1 = (sourceOffset1+i) % JuceBuffer.getNumSamples();
        float sample1 = JuceBuffer.getSample(ChSource, off1) * amp1;
        int off = sourceOffset2 - (numSplsCrossFade-i);
        if (off < 0) {
            off = static_cast<int>(mNumSamples) + off;
        }
        float sample2 = JuceBuffer.getSample(ChSource, off) * amp2;
        float sample = (sample1 * (1-(fact*i))) + (sample2 * (fact*i));
        abl->setSample(ChDest, i, sample+abl->getSample(ChDest, i));
    }

    if ((sourceOffset2 + (static_cast<int>(nFrames)-numSplsCrossFade)) <= static_cast<int>(mNumSamples)) {
        
        FetchABL(abl, numSplsCrossFade, static_cast<int>(sourceOffset2), static_cast<int>(nFrames) - static_cast<int>(numSplsCrossFade), &JuceBuffer, ChSource, ChDest, amp2);
    } else {
        FetchABL(abl, numSplsCrossFade, static_cast<int>(sourceOffset2), static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset2), &JuceBuffer, ChSource, ChDest, amp2);
        FetchABL(abl, static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset2) + numSplsCrossFade, 0, (static_cast<int>(nFrames) - (static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset2)))-numSplsCrossFade, &JuceBuffer, ChSource, ChDest, amp2);
    }
    
    return kRMJuceBufferError_OK;
}

RMJuceBufferError    RMRingBuffer::FetchMovInterp(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples1, int delayInSamples2, int ChSource, int ChDest, int numSplsInterp){
    assert(numSplsInterp <= nFrames);

    if (nFrames == 0)
        return kRMJuceBufferError_OK;
    
    int32_t sourceOffset1 = getOffset(delayInSamples1, static_cast<int>(nFrames));
    int32_t sourceOffset11 = getOffset(delayInSamples1+1, static_cast<int>(nFrames));
    int32_t sourceOffset2 = getOffset(delayInSamples2-numSplsInterp, static_cast<int>(nFrames));
    int32_t sourceOffset21 = getOffset(delayInSamples2-numSplsInterp+1, static_cast<int>(nFrames));
    
    //Interpolation Samples
    auto y1 = JuceBuffer.getSample(ChSource, static_cast<int>(sourceOffset1));
    auto y2 = JuceBuffer.getSample(ChSource, static_cast<int>(sourceOffset11));
    auto y3 = JuceBuffer.getSample(ChSource, static_cast<int>(sourceOffset2)); //
    auto y4 = JuceBuffer.getSample(ChSource, static_cast<int>(sourceOffset21)); //
    mInterpolation.Interpolate(ChSource, y1, y2, y3, y4, numSplsInterp-2);
    
    abl->setSample(ChDest, 0, y1);
    abl->setSample(ChDest, 1, y2);
    
    for (int i = 0; i < numSplsInterp-2; i++) {
        auto yi = mInterpolation.getNextValue(ChSource, i);
        abl->setSample(ChDest, i+2, yi);
    }
    
    
    if ((sourceOffset2 + (static_cast<int32_t>(nFrames) - static_cast<int32_t>(numSplsInterp))) <= mNumSamples) {
        FetchABL(abl, numSplsInterp, static_cast<int>(sourceOffset2), static_cast<int>(nFrames)-numSplsInterp, &JuceBuffer, ChSource, ChDest);
    } else {
        FetchABL(abl, numSplsInterp, static_cast<int>(sourceOffset2), static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset2), &JuceBuffer, ChSource, ChDest);
        FetchABL(abl, static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset2) + numSplsInterp, 0, (static_cast<int>(nFrames) - (static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset2)))-numSplsInterp, &JuceBuffer, ChSource, ChDest);
    }
    
    return kRMJuceBufferError_OK;
}



RMJuceBufferError RMRingBuffer::FetchAdd(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples)
{
    int startRead = ((static_cast<int32_t>(mTimeBoundsQueuePtr - 1) * static_cast<int32_t>(nFrames)) - delayInSamples) % static_cast<int>(mNumSamples);
    
    if (nFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset = (static_cast<int32_t>(mNumSamples) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(mNumSamples);

    if ((sourceOffset + nFrames) <= mNumSamples) {
        FetchABLAdd(abl, 0, static_cast<int>(sourceOffset), static_cast<int>(nFrames), &JuceBuffer);
    } else {
        FetchABLAdd(abl, 0, static_cast<int>(sourceOffset), static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset), &JuceBuffer);
        FetchABLAdd(abl, static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset), 0, static_cast<int>(nFrames) - (static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset)), &JuceBuffer);
    }
    
    return kRMJuceBufferError_OK;
}

RMJuceBufferError    RMRingBuffer::FetchAdd(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples, int ChSource, int ChDest)
{
    int startRead = ((static_cast<int>(mTimeBoundsQueuePtr - 1) * static_cast<int>(nFrames)) - delayInSamples) % static_cast<int>(mNumSamples);
    
    if (nFrames == 0)
        return kRMJuceBufferError_OK;
    
    int32_t sourceOffset = (static_cast<int32_t>(mNumSamples) + startRead) % static_cast<int32_t>(mNumSamples);
    
    if ((sourceOffset + static_cast<uint32_t>(nFrames)) <= mNumSamples) {
        FetchABLAdd(abl, 0, static_cast<int>(sourceOffset), static_cast<int>(nFrames), &JuceBuffer, ChSource, ChDest);
    } else {
        FetchABLAdd(abl, 0, static_cast<int>(sourceOffset), static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset), &JuceBuffer, ChSource, ChDest);
        FetchABLAdd(abl, static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset), 0, static_cast<int>(nFrames) - (static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset)), &JuceBuffer, ChSource, ChDest);
    }
    
    return kRMJuceBufferError_OK;
}

RMJuceBufferError RMRingBuffer::FetchAdd(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples, int ChSource, int ChDest, float level){
    int startRead = (((mTimeBoundsQueuePtr - 1) * static_cast<int>(nFrames)) - static_cast<int>(delayInSamples)) % static_cast<int>(mNumSamples);
    
    if (nFrames == 0)
        return kRMJuceBufferError_OK;
    
    int32_t sourceOffset = (static_cast<int32_t>(mNumSamples) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(mNumSamples);
    if ((sourceOffset + static_cast<int32_t>(nFrames)) <= mNumSamples) {
        FetchABL(abl, 0, static_cast<int>(sourceOffset), static_cast<int>(nFrames), &JuceBuffer, ChSource, ChDest, level);
    } else {
        FetchABL(abl, 0, static_cast<int>(sourceOffset), static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset), &JuceBuffer, ChSource, ChDest, level);
        FetchABL(abl, static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset), 0, static_cast<int>(nFrames) - (static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset)), &JuceBuffer, ChSource, ChDest, level);
    }
    return kRMJuceBufferError_OK;
}

RMJuceBufferError RMRingBuffer::FetchMovAdd(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples1, int delayInSamples2, int ChSource, int ChDest, int numSplsInterp){
    if (nFrames == 0)
        return kRMJuceBufferError_OK;
    
    int32_t sourceOffset1 = getOffset(delayInSamples1, nFrames);
    int32_t sourceOffset2 = getOffset(delayInSamples2-numSplsInterp, nFrames);
    //Interpolation Samples
    auto y1 = JuceBuffer.getSample(ChSource, sourceOffset1);
    auto y2 = JuceBuffer.getSample(ChSource, sourceOffset1+1);
    auto y3 = JuceBuffer.getSample(ChSource, sourceOffset2); //
    auto y4 = JuceBuffer.getSample(ChSource, sourceOffset2+1); //
    mInterpolation.Interpolate(ChSource, y1, y2, y3, y4, numSplsInterp-2);
    
    abl->setSample(ChSource, 0, y1);
    abl->setSample(ChSource, 1, y2);
    
    for (int i = 0; i < numSplsInterp-2; i++) {
        auto yi = mInterpolation.getNextValue(ChSource, i);
        abl->setSample(ChSource, i+2, yi);
    }
    if ((sourceOffset2 + (static_cast<int32_t>(nFrames) - static_cast<int32_t>(numSplsInterp))) <= static_cast<int32_t>(mNumSamples)) {
        FetchABLAdd(abl, numSplsInterp, static_cast<int>(sourceOffset2), static_cast<int>(nFrames) - static_cast<int>(numSplsInterp), &JuceBuffer, ChSource, ChDest);
    } else {
        FetchABLAdd(abl, numSplsInterp, static_cast<int>(sourceOffset2), static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset2), &JuceBuffer, ChSource, ChDest);
        FetchABLAdd(abl, static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset2) + static_cast<int>(numSplsInterp), 0, (static_cast<int>(nFrames) - (static_cast<int>(mNumSamples) - static_cast<int>(sourceOffset2)))-numSplsInterp, &JuceBuffer, ChSource, ChDest);
    }
    return kRMJuceBufferError_OK;
}

void RMRingBuffer::SetTimeBounds(SampleTime startTime, SampleTime endTime)
{
    uint32_t nextPtr = mTimeBoundsQueuePtr + 1;
    uint32_t index = nextPtr & kGeneralRingTimeBoundsQueueMask;
    
    mTimeBoundsQueue[index].mStartTime = startTime;
    mTimeBoundsQueue[index].mEndTime = endTime;
    mTimeBoundsQueue[index].mUpdateCounter = nextPtr;
    CAAtomicCompareAndSwap32Barrier(mTimeBoundsQueuePtr, mTimeBoundsQueuePtr + 1, (int32_t*)&mTimeBoundsQueuePtr);
}

inline bool RMRingBuffer::CAAtomicCompareAndSwap32Barrier(int32_t oldValue, int32_t newValue, volatile int32_t *theValue)
{
#if TARGET_OS_WIN32
    long lRetVal = InterlockedCompareExchange((volatile long*)theValue, newValue, oldValue);
    return (oldValue == lRetVal);
#else
    return OSAtomicCompareAndSwap32Barrier(oldValue, newValue, (volatile int32_t *)theValue);
#endif
}

inline uint32_t RMRingBuffer::NextPowerOfTwo(uint32_t x)
{
    return 1 << Log2Ceil(x);
}

inline uint32_t RMRingBuffer::Log2Ceil(uint32_t x)
{
    return 32 - CountLeadingZeroes(x - 1);
}

inline uint32_t RMRingBuffer::CountLeadingZeroes(uint32_t arg)
{
    // GNUC / LLVM have a builtin
#if defined(__GNUC__) || defined(__llvm___)
#if (TARGET_CPU_X86 || TARGET_CPU_X86_64)
    if (arg == 0) return 32;
#endif    // TARGET_CPU_X86 || TARGET_CPU_X86_64
    return __builtin_clz(arg);
#elif TARGET_OS_WIN32
    uint32_t tmp;
    __asm{
        bsr eax, arg
        mov ecx, 63
        cmovz eax, ecx
        xor eax, 31
        mov tmp, eax    // this moves the result in tmp to return.
    }
    return tmp;
#else
#error "Unsupported architecture"
#endif    // defined(__GNUC__)
}

float RMRingBuffer::getMax(int Ch, int Dly, int numberOfSamples, int bufferSize) {
    
    float maxSample = 0;
    int32_t sourceOffset = getOffset(Dly, bufferSize);
    
    for (int i = 0; i < numberOfSamples; i++) {
        int off = (sourceOffset+i) % JuceBuffer.getNumSamples();
        float sample = JuceBuffer.getSample(Ch, off);
        
        if (sample > maxSample) {
            maxSample = sample;
        }
    }
    
    return maxSample;
}

float RMRingBuffer::getProm(int Ch, int Dly, int numberOfSamples, int bufferSize) {
    
    float promSample = 0;
    int32_t sourceOffset = getOffset(Dly, bufferSize);
    
    for (int i = 0; i < numberOfSamples; i++) {
        int off = (sourceOffset+i) % JuceBuffer.getNumSamples();
        float sample = JuceBuffer.getSample(Ch, off);
            promSample = promSample+sample;
    }
    promSample = promSample/numberOfSamples;
    return promSample;
}

Interpolation::Interpolation()
{
    
}
Interpolation::~Interpolation()
{
    
}

void Interpolation::initialise(int numCh) {
    int cantParms = 6;
    for (int i = 0; i < numCh; i++) {
        
        BDDInterpolation.set((i *cantParms)+0, 0.0f);
        BDDInterpolation.set((i *cantParms)+1, 0.0f);
        BDDInterpolation.set((i *cantParms)+2, 0.0f);
        BDDInterpolation.set((i *cantParms)+3, 0.0f);
        BDDInterpolation.set((i *cantParms)+4, 0);
        BDDInterpolation.set((i *cantParms)+5, 0.0f);
    }
}

void Interpolation::Interpolate(int FR, float y1, float y2, float y3, float y4, int pasos)
{
    // 1D FuenteReal
    // 2D
        //y0
        //y1
        //y2
        //y3
        //pasos (T)
        //Tactual
        
    int cantParms = 6;
    BDDInterpolation.set((FR*cantParms)+0, y1);
    BDDInterpolation.set((FR*cantParms)+1, y2);
    BDDInterpolation.set((FR*cantParms)+2, y3);
    BDDInterpolation.set((FR*cantParms)+3, y4);
    BDDInterpolation.set((FR*cantParms)+4, pasos);
    BDDInterpolation.set((FR*cantParms)+5, 3.0f);
}

float Interpolation::getNextValue(int FR, int idx)
{
    int n = 4;
    int cantParms = 6;
    juce::Array<float> x;
    x.add(1,2,BDDInterpolation.getUnchecked((FR*cantParms)+4)+3,BDDInterpolation.getUnchecked((FR*cantParms)+4)+4);

    /* Implementing Lagrange Interpolation */
            
        float yp = 0;
        
        for(int i=0;i<n;i++)
        {
            float p=1;
            for(int j=0;j<n;j++)
            {
                if(i!=j) {
                    p = p* ((idx+3) - x.getUnchecked(j))/(x.getUnchecked(i) - x.getUnchecked(j));
                }
            }
            yp = yp + p * BDDInterpolation.getUnchecked((FR*cantParms)+i);
        }
    
    return yp;
    
}

bool Interpolation::isInterpolating(int FR)
{
    return false;
}

int Interpolation::getDifferenceVectors(float y1, float y2, float y3, float y4) {
    int diff = 0;
    
    
    
    return diff;
}
