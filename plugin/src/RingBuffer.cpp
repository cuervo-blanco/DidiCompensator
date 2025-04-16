#include "DidiCompensate/RingBuffer.h"
#include "DidiCompensate/Interpolation.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <juce_core/juce_core.h>

RingBuffer::RingBuffer() {
    numChannels = 0;
    ringCapacity = 0;
}

RingBuffer::~RingBuffer() {
    deallocate();
}

void RingBuffer::allocate(int nChannels, uint32_t capacityFrames) {
    deallocate();

    capacityFrames = NextPowerOfTwo(capacityFrames);

    internalBuffer.setSize(nChannels, capacityFrames);
    internalBuffer.clear();
    numChannels = nChannels;
    ringCapacity = capacityFrames;
    interpolator.initialise(nChannels);

    for(uint32_t i = 0; i < generalRingTimeBoundsQueueSize; ++i) {
        timeBoundsQueue[i].startTime = 0;
        timeBoundsQueue[i].endTime = 0;
        timeBoundsQueue[i].updateCounter = 0;
    }
    timeBoundsQueuePtr = 0;
}

void RingBuffer::deallocate() {
    numChannels = 0;
    ringCapacity = 0;
}

inline void copyFromBuffer(int destStartSample,
                           const juce::AudioBuffer<float>* source,
                           int sourceStartSample,
                           int numSamples,
                           juce::AudioBuffer<float>* destination) {
    int numChannels = std::min(source->getNumChannels(), destination->getNumChannels());
    while(--numChannels >= 0) {
        if(sourceStartSample > source->getNumSamples()) {
            continue;
        }
        auto destChannel = numChannels;
        auto sourceChannel = numChannels;
        auto totalSamples = std::min(numSamples, source->getNumSamples() - sourceStartSample);

        destination->copyFrom(destChannel, destStartSample, *source, sourceChannel, sourceStartSample, totalSamples);
    }
}

RMJuceBufferError RingBuffer::write(const juce::AudioBuffer<float>* buffer, uint32_t framesToWrite, int writeOffset) {
    if(framesToWrite == 0) {
        return kRMJuceBufferError_OK;
    }

    if(framesToWrite > ringCapacity) {
        return kRMJuceBufferError_TooMuch;
    }

    auto writeStart = (timeBoundsQueuePtr * framesToWrite) + static_cast<uint32_t>(writeOffset);
    SampleTime writeEnd = writeStart + framesToWrite;

    if(writeStart < endTime()) {
        updateTimeBounds(writeStart, writeStart);
    } else if(writeEnd - startTime() <= ringCapacity) {
        // the buffer has not yet wrapped and will not need to
    } else {
        writeStart = writeStart % ringCapacity;
        writeEnd = writeStart + framesToWrite;
    }

    int32_t destStartSample = (ringCapacity - writeStart) % ringCapacity;

    if((writeStart + framesToWrite) <= ringCapacity) {
        copyFromBuffer(writeStart, buffer, 0, framesToWrite, &internalBuffer);
        writeHead = writeStart;
    } else {
        copyFromBuffer(ringCapacity - destStartSample, buffer, 0, destStartSample, &internalBuffer);
        copyFromBuffer(0, buffer, destStartSample, framesToWrite - destStartSample, &internalBuffer);
        writeHead = ringCapacity - destStartSample;
    }

    updateTimeBounds(startTime(), writeEnd);

    return kRMJuceBufferError_OK; // success
}

inline void FetchABL(juce::AudioBuffer<float>* abl,
                     int destOffset,
                     int srcOffset,
                     int nbytes,
                     juce::AudioBuffer<float>* JBuffer) {
    int nchannels = std::min(abl->getNumChannels(), JBuffer->getNumChannels());

    while(--nchannels >= 0) {
        if(destOffset > JBuffer->getNumSamples())
            continue;
        abl->copyFrom(nchannels, destOffset, *JBuffer, nchannels, srcOffset, std::min(nbytes, abl->getNumSamples()));
    }
}

inline void FetchABLAdd(juce::AudioBuffer<float>* abl,
                        int destOffset,
                        int srcOffset,
                        int nbytes,
                        juce::AudioBuffer<float>* JBuffer) {
    int nchannels = std::min(abl->getNumChannels(), JBuffer->getNumChannels());

    while(--nchannels >= 0) {
        if(destOffset > JBuffer->getNumSamples())
            continue;
        abl->addFrom(nchannels, destOffset, *JBuffer, nchannels, srcOffset, std::min(nbytes, abl->getNumSamples()));
    }
}

inline void FetchABL(juce::AudioBuffer<float>* abl,
                     int destOffset,
                     int srcOffset,
                     int nbytes,
                     juce::AudioBuffer<float>* JBuffer,
                     int ChSource,
                     int ChDest) {
    if(destOffset < JBuffer->getNumSamples()) {
        abl->copyFrom(ChDest, destOffset, *JBuffer, ChSource, srcOffset, std::min(nbytes, abl->getNumSamples()));
    }
}

inline void FetchABLAdd(juce::AudioBuffer<float>* abl,
                        int destOffset,
                        int srcOffset,
                        int nbytes,
                        juce::AudioBuffer<float>* JBuffer,
                        int ChSource,
                        int ChDest) {
    if(destOffset < JBuffer->getNumSamples()) {
        abl->addFrom(ChDest, destOffset, *JBuffer, ChSource, srcOffset, std::min(nbytes, abl->getNumSamples()));
    }
}

inline void sumarBuffer(juce::AudioBuffer<float>* dest,
                        int destChannel,
                        int destStartSample,
                        const juce::AudioBuffer<float>* source,
                        int sourceChannel,
                        int sourceStartSample,
                        int numSamples,
                        float Level) {
    jassert(juce::isPositiveAndBelow(destChannel, dest->getNumChannels()));
    jassert(destStartSample >= 0 && numSamples >= 0 && destStartSample + numSamples <= dest->getNumSamples());
    jassert(juce::isPositiveAndBelow(sourceChannel, source->getNumChannels()));
    jassert(sourceStartSample >= 0 && sourceStartSample + numSamples <= source->getNumSamples());

    if(Level != 0.0f && numSamples > 0) {
        auto* d = dest->getWritePointer(destChannel, destStartSample);
        //auto* d = dest[destChannel] + destStartSample;
        auto* s = source->getReadPointer(sourceChannel, sourceStartSample);
        // auto* s = source.channels[sourceChannel] + sourceStartSample;
        if(Level != 1.0f)
            juce::FloatVectorOperations::addWithMultiply(d, s, Level, numSamples);
        else
            juce::FloatVectorOperations::add(d, s, numSamples);
    }
}

inline void FetchABL(juce::AudioBuffer<float>* abl,
                     int destOffset,
                     int srcOffset,
                     int nbytes,
                     juce::AudioBuffer<float>* JBuffer,
                     int ChSource,
                     int ChDest,
                     float Level) {
    if(destOffset < JBuffer->getNumSamples()) {
        sumarBuffer(
            abl, ChDest, destOffset, JBuffer, ChSource, srcOffset, std::min(nbytes, abl->getNumSamples()), Level);
    }
}

RMJuceBufferError RingBuffer::readTo(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples) {
    int startRead = (((timeBoundsQueuePtr - 1) * nFrames) - delayInSamples) % ringCapacity;

    if(nFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset = (ringCapacity + startRead) % ringCapacity;

    if((sourceOffset + nFrames) <= ringCapacity) {
        FetchABL(abl, 0, sourceOffset, nFrames, &internalBuffer);
    } else {
        FetchABL(abl, 0, sourceOffset, ringCapacity - sourceOffset, &internalBuffer);
        FetchABL(abl, ringCapacity - sourceOffset, 0, nFrames - (ringCapacity - sourceOffset), &internalBuffer);
    }

    return kRMJuceBufferError_OK;
}

RMJuceBufferError
    RingBuffer::readTo(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples, int ChSource, int ChDest) {
    int startRead = (((timeBoundsQueuePtr - 1) * nFrames) - delayInSamples) % ringCapacity;

    if(nFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset = (ringCapacity + startRead) % ringCapacity;

    if((sourceOffset + nFrames) <= ringCapacity) {
        FetchABL(abl, 0, sourceOffset, nFrames, &internalBuffer, ChSource, ChDest);
    } else {
        FetchABL(abl, 0, sourceOffset, ringCapacity - sourceOffset, &internalBuffer, ChSource, ChDest);
        FetchABL(abl,
                 ringCapacity - sourceOffset,
                 0,
                 nFrames - (ringCapacity - sourceOffset),
                 &internalBuffer,
                 ChSource,
                 ChDest);
    }

    return kRMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::readTo(juce::AudioBuffer<float>* abl,
                                     uint32_t nFrames,
                                     int delayInSamples,
                                     int ChSource,
                                     int ChDest,
                                     float Level) {
    int startRead = (((timeBoundsQueuePtr - 1) * nFrames) - delayInSamples) % ringCapacity;

    if(nFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset = (ringCapacity + startRead) % ringCapacity;

    if((sourceOffset + nFrames) <= ringCapacity) {
        FetchABL(abl, 0, sourceOffset, nFrames, &internalBuffer, ChSource, ChDest, Level);
    } else {
        FetchABL(abl, 0, sourceOffset, ringCapacity - sourceOffset, &internalBuffer, ChSource, ChDest, Level);
        FetchABL(abl,
                 ringCapacity - sourceOffset,
                 0,
                 nFrames - (ringCapacity - sourceOffset),
                 &internalBuffer,
                 ChSource,
                 ChDest,
                 Level);
    }

    return kRMJuceBufferError_OK;
}

int32_t RingBuffer::getOffset(int dlyInSamples, int nFrames) {
    int startRead = (((timeBoundsQueuePtr - 1) * nFrames) - dlyInSamples) % ringCapacity;
    int32_t offset = (ringCapacity + startRead) % ringCapacity;

    return offset;
}

RMJuceBufferError RingBuffer::FetchMov(juce::AudioBuffer<float>* abl,
                                       uint32_t nFrames,
                                       int delayInSamples1,
                                       int delayInSamples2,
                                       int ChSource,
                                       int ChDest,
                                       int numSplsInterp) {
    if(nFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset1 = getOffset(delayInSamples1, nFrames);
    int32_t sourceOffset2 = getOffset(delayInSamples2 - numSplsInterp, nFrames);

    float fact = 1.0f / float(numSplsInterp);

    for(int i = 0; i < numSplsInterp; i++) {
        float sample1 = internalBuffer.getSample(ChSource, sourceOffset1 + i);
        int off = sourceOffset2 - (numSplsInterp - i);
        if(off < 0) {
            off = ringCapacity + off;
        }
        float sample2 = internalBuffer.getSample(ChSource, off);
        float sample = (sample1 * (1 - (fact * i))) + (sample2 * (fact * i));
        abl->setSample(ChDest, i, sample);
    }
    if((sourceOffset2 + (nFrames - numSplsInterp)) <= ringCapacity) {
        FetchABL(abl, numSplsInterp, sourceOffset2, nFrames - numSplsInterp, &internalBuffer, ChSource, ChDest);

    } else {
        FetchABL(abl, numSplsInterp, sourceOffset2, ringCapacity - sourceOffset2, &internalBuffer, ChSource, ChDest);
        FetchABL(abl,
                 ringCapacity - sourceOffset2 + numSplsInterp,
                 0,
                 (nFrames - (ringCapacity - sourceOffset2)) - numSplsInterp,
                 &internalBuffer,
                 ChSource,
                 ChDest);
    }

    return kRMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::FetchAdd(juce::AudioBuffer<float>* abl, uint32_t nFrames, int delayInSamples) {
    int startRead = (((timeBoundsQueuePtr - 1) * nFrames) - delayInSamples) % ringCapacity;

    if(nFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset = (ringCapacity + startRead) % ringCapacity;

    if((sourceOffset + nFrames) <= ringCapacity) {
        FetchABLAdd(abl, 0, sourceOffset, nFrames, &internalBuffer);

    } else {
        FetchABLAdd(abl, 0, sourceOffset, ringCapacity - sourceOffset, &internalBuffer);
        FetchABLAdd(abl, ringCapacity - sourceOffset, 0, nFrames - (ringCapacity - sourceOffset), &internalBuffer);
    }

    return kRMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::FetchAdd(juce::AudioBuffer<float>* abl,
                                       uint32_t nFrames,
                                       int delayInSamples,
                                       int ChSource,
                                       int ChDest) {
    int startRead = (((timeBoundsQueuePtr - 1) * nFrames) - delayInSamples) % ringCapacity;

    if(nFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset = (ringCapacity + startRead) % ringCapacity;

    if((sourceOffset + nFrames) <= ringCapacity) {
        FetchABLAdd(abl, 0, sourceOffset, nFrames, &internalBuffer, ChSource, ChDest);
    } else {
        FetchABLAdd(abl, 0, sourceOffset, ringCapacity - sourceOffset, &internalBuffer, ChSource, ChDest);
        FetchABLAdd(abl,
                    ringCapacity - sourceOffset,
                    0,
                    nFrames - (ringCapacity - sourceOffset),
                    &internalBuffer,
                    ChSource,
                    ChDest);
    }

    return kRMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::FetchAdd(juce::AudioBuffer<float>* abl,
                                       uint32_t nFrames,
                                       int delayInSamples,
                                       int ChSource,
                                       int ChDest,
                                       float Level) {
    int startRead = (((timeBoundsQueuePtr - 1) * nFrames) - delayInSamples) % ringCapacity;

    if(nFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset = (ringCapacity + startRead) % ringCapacity;

    if((sourceOffset + nFrames) <= ringCapacity) {
        FetchABL(abl, 0, sourceOffset, nFrames, &internalBuffer, ChSource, ChDest, Level);
    } else {
        FetchABL(abl, 0, sourceOffset, ringCapacity - sourceOffset, &internalBuffer, ChSource, ChDest, Level);
        FetchABL(abl,
                 ringCapacity - sourceOffset,
                 0,
                 nFrames - (ringCapacity - sourceOffset),
                 &internalBuffer,
                 ChSource,
                 ChDest,
                 Level);
    }

    return kRMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::FetchMovAdd(juce::AudioBuffer<float>* abl,
                                          uint32_t nFrames,
                                          int delayInSamples1,
                                          int delayInSamples2,
                                          int ChSource,
                                          int ChDest,
                                          int numSplsInterp) {
    if(nFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset1 = getOffset(delayInSamples1, nFrames);
    int32_t sourceOffset2 = getOffset(delayInSamples2 - numSplsInterp, nFrames);
    if(sourceOffset2 == 65044) {
    }
    auto y1 = internalBuffer.getSample(ChSource, sourceOffset1);
    auto y2 = internalBuffer.getSample(ChSource, sourceOffset1 + 1);
    auto y3 = internalBuffer.getSample(ChSource, sourceOffset2); //
    auto y4 = internalBuffer.getSample(ChSource, sourceOffset2 + 1); //
    interpolator.interpolate(ChSource, y1, y2, y3, y4, numSplsInterp - 2);

    abl->setSample(ChSource, 0, y1);
    abl->setSample(ChSource, 1, y2);

    for(int i = 0; i < numSplsInterp - 2; i++) {
        auto yi = interpolator.getNextValue(ChSource, i);
        abl->setSample(ChSource, i + 2, yi);
    }
    if((sourceOffset2 + (nFrames - numSplsInterp)) <= ringCapacity) {
        FetchABLAdd(abl, numSplsInterp, sourceOffset2, nFrames - numSplsInterp, &internalBuffer, ChSource, ChDest);

    } else {
        FetchABLAdd(abl, numSplsInterp, sourceOffset2, ringCapacity - sourceOffset2, &internalBuffer, ChSource, ChDest);
        FetchABLAdd(abl,
                    ringCapacity - sourceOffset2 + numSplsInterp,
                    0,
                    (nFrames - (ringCapacity - sourceOffset2)) - numSplsInterp,
                    &internalBuffer,
                    ChSource,
                    ChDest);
    }

    return kRMJuceBufferError_OK;
}

void RingBuffer::updateTimeBounds(SampleTime newStartTime, SampleTime newEndTime) {
    uint32_t nextPtr = timeBoundsQueuePtr + 1;
    uint32_t index = nextPtr & generalRingTimeBoundsQueueMask;

    timeBoundsQueue[index].startTime = newStartTime;
    timeBoundsQueue[index].endTime = newEndTime;
    timeBoundsQueue[index].updateCounter = nextPtr;
    CAAtomicCompareAndSwap32Barrier(timeBoundsQueuePtr, timeBoundsQueuePtr + 1, (int32_t*) &timeBoundsQueuePtr);
}

inline bool
    RingBuffer::CAAtomicCompareAndSwap32Barrier(int32_t oldValue, int32_t newValue, volatile int32_t* theValue) {
#if TARGET_OS_WIN32
    long lRetVal = InterlockedCompareExchange((volatile long*) theValue, newValue, oldValue);
    return (oldValue == lRetVal);
#else
    return OSAtomicCompareAndSwap32Barrier(oldValue, newValue, (volatile int32_t*) theValue);
#endif
}

// next power of two greater or equal to x
inline uint32_t RingBuffer::NextPowerOfTwo(uint32_t x) {
    return 1 << Log2Ceil(x);
}

// base 2 log of next power of two greater or equal to x
inline uint32_t RingBuffer::Log2Ceil(uint32_t x) {
    return 32 - CountLeadingZeroes(x - 1);
}

inline uint32_t RingBuffer::CountLeadingZeroes(uint32_t arg) {
    // GNUC / LLVM have a builtin
#if defined(__GNUC__) || defined(__llvm___)
    #if(TARGET_CPU_X86 || TARGET_CPU_X86_64)
    if(arg == 0)
        return 32;
    #endif // TARGET_CPU_X86 || TARGET_CPU_X86_64
    return __builtin_clz(arg);
#elif TARGET_OS_WIN32
    uint32_t tmp;
    __asm {
        bsr eax, arg
        mov ecx, 63
        cmovz eax, ecx
        xor eax, 31
        mov tmp, eax // this moves the result in tmp to return.
    }
    return tmp;
#else
    #error "Unsupported architecture"
#endif // defined(__GNUC__)
}
