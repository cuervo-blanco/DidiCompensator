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

    capacityFrames = nextPowerOfTwo(capacityFrames);

    internalBuffer.setSize(nChannels, static_cast<int>(capacityFrames));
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

RMJuceBufferError RingBuffer::store(const juce::AudioBuffer<float>* sourceBuffer, uint32_t numFrames, int writeOffset) {
    if(numFrames == 0) {
        return kRMJuceBufferError_OK;
    }

    if(numFrames > ringCapacity) {
        return kRMJuceBufferError_TooMuch;
    }

    auto writeStart = (timeBoundsQueuePtr * numFrames) + static_cast<uint32_t>(writeOffset);
    SampleTime writeEnd = writeStart + numFrames;

    if(writeStart < endTime()) {
        updateTimeBounds(writeStart, writeStart);
    } else if(writeEnd - startTime() <= ringCapacity) {
        // the buffer has not yet wrapped and will not need to
    } else {
        writeStart = writeStart % ringCapacity;
        writeEnd = writeStart + numFrames;
    }

    int32_t destStartSample = (ringCapacity - writeStart) % ringCapacity;

    if((writeStart + numFrames) <= ringCapacity) {
        copyFromBuffer(writeStart, sourceBuffer, 0, numFrames, &internalBuffer);
        writeHead = writeStart;
    } else {
        copyFromBuffer(ringCapacity - destStartSample, sourceBuffer, 0, destStartSample, &internalBuffer);
        copyFromBuffer(0, sourceBuffer, destStartSample, numFrames - destStartSample, &internalBuffer);
        writeHead = ringCapacity - destStartSample;
    }

    updateTimeBounds(startTime(), writeEnd);

    return kRMJuceBufferError_OK; // success
}

RMJuceBufferError RingBuffer::fetch(juce::AudioBuffer<float>* destinationBuffer, uint32_t numFrames, int delaySamples) {
    int startRead = (((timeBoundsQueuePtr - 1) * numFrames) - delaySamples) % ringCapacity;

    if(numFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset = (ringCapacity + startRead) % ringCapacity;

    if((sourceOffset + numFrames) <= ringCapacity) {
        copyFromBufferRegion(destinationBuffer, 0, sourceOffset, numFrames, &internalBuffer);
    } else {
        copyFromBufferRegion(destinationBuffer, 0, sourceOffset, ringCapacity - sourceOffset, &internalBuffer);
        copyFromBufferRegion(destinationBuffer,
                             ringCapacity - sourceOffset,
                             0,
                             numFrames - (ringCapacity - sourceOffset),
                             &internalBuffer);
    }

    return kRMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::fetch(juce::AudioBuffer<float>* destinationBuffer,
                                    uint32_t numFrames,
                                    int delaySamples,
                                    int sourceChannel,
                                    int destinationChannel) {
    int startRead = (((timeBoundsQueuePtr - 1) * numFrames) - delaySamples) % ringCapacity;

    if(numFrames == 0) {
        return kRMJuceBufferError_OK;
    }

    int32_t sourceOffset = (ringCapacity + startRead) % ringCapacity;

    if((sourceOffset + numFrames) <= ringCapacity) {
        copyFromBufferRegion(
            destinationBuffer, 0, sourceOffset, numFrames, &internalBuffer, sourceChannel, destinationChannel);
    } else {
        copyFromBufferRegion(destinationBuffer,
                             0,
                             sourceOffset,
                             ringCapacity - sourceOffset,
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel);
        copyFromBufferRegion(destinationBuffer,
                             ringCapacity - sourceOffset,
                             0,
                             numFrames - (ringCapacity - sourceOffset),
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel);
    }

    return kRMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::fetch(juce::AudioBuffer<float>* destinationBuffer,
                                    uint32_t numFrames,
                                    int delaySamples,
                                    int sourceChannel,
                                    int destinationChannel,
                                    float gain) {
    int startRead = (((timeBoundsQueuePtr - 1) * numFrames) - delaySamples) % ringCapacity;

    if(numFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset = (ringCapacity + startRead) % ringCapacity;

    if((sourceOffset + numFrames) <= ringCapacity) {
        copyFromBufferRegion(
            destinationBuffer, 0, sourceOffset, numFrames, &internalBuffer, sourceChannel, destinationChannel, gain);
    } else {
        copyFromBufferRegion(destinationBuffer,
                             0,
                             sourceOffset,
                             ringCapacity - sourceOffset,
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel,
                             gain);
        copyFromBufferRegion(destinationBuffer,
                             ringCapacity - sourceOffset,
                             0,
                             numFrames - (ringCapacity - sourceOffset),
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel,
                             gain);
    }

    return kRMJuceBufferError_OK;
}

int32_t RingBuffer::getOffset(int dlyInSamples, int numFrames) {
    int startRead = (((timeBoundsQueuePtr - 1) * numFrames) - dlyInSamples) % ringCapacity;
    int32_t offset = (ringCapacity + startRead) % ringCapacity;

    return offset;
}

RMJuceBufferError RingBuffer::fetchInterpolated(juce::AudioBuffer<float>* destinationBuffer,
                                                uint32_t numFrames,
                                                int delaySamples1,
                                                int delaySamples2,
                                                int sourceChannel,
                                                int destinationChannel,
                                                int numSamplesToInterp) {
    if(numFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset1 = getOffset(delaySamples1, numFrames);
    int32_t sourceOffset2 = getOffset(delaySamples2 - numSamplesToInterp, numFrames);

    float fact = 1.0f / float(numSamplesToInterp);

    for(int i = 0; i < numSamplesToInterp; i++) {
        float sample1 = internalBuffer.getSample(sourceChannel, sourceOffset1 + i);
        int off = sourceOffset2 - (numSamplesToInterp - i);
        if(off < 0) {
            off = ringCapacity + off;
        }
        float sample2 = internalBuffer.getSample(sourceChannel, off);
        float sample = (sample1 * (1 - (fact * i))) + (sample2 * (fact * i));
        destinationBuffer->setSample(destinationChannel, i, sample);
    }
    if((sourceOffset2 + (numFrames - numSamplesToInterp)) <= ringCapacity) {
        copyFromBufferRegion(destinationBuffer,
                             numSamplesToInterp,
                             sourceOffset2,
                             numFrames - numSamplesToInterp,
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel);

    } else {
        copyFromBufferRegion(destinationBuffer,
                             numSamplesToInterp,
                             sourceOffset2,
                             ringCapacity - sourceOffset2,
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel);
        copyFromBufferRegion(destinationBuffer,
                             ringCapacity - sourceOffset2 + numSamplesToInterp,
                             0,
                             (numFrames - (ringCapacity - sourceOffset2)) - numSamplesToInterp,
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel);
    }

    return kRMJuceBufferError_OK;
}

RMJuceBufferError
    RingBuffer::fetchAdd(juce::AudioBuffer<float>* destinationBuffer, uint32_t numFrames, int delaySamples) {
    int startRead = (((timeBoundsQueuePtr - 1) * numFrames) - delaySamples) % ringCapacity;

    if(numFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset = (ringCapacity + startRead) % ringCapacity;

    if((sourceOffset + numFrames) <= ringCapacity) {
        copyFromBufferRegionAdd(destinationBuffer, 0, sourceOffset, numFrames, &internalBuffer);

    } else {
        copyFromBufferRegionAdd(destinationBuffer, 0, sourceOffset, ringCapacity - sourceOffset, &internalBuffer);
        copyFromBufferRegionAdd(destinationBuffer,
                                ringCapacity - sourceOffset,
                                0,
                                numFrames - (ringCapacity - sourceOffset),
                                &internalBuffer);
    }

    return kRMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::fetchAdd(juce::AudioBuffer<float>* destinationBuffer,
                                       uint32_t numFrames,
                                       int delaySamples,
                                       int sourceChannel,
                                       int destinationChannel) {
    int startRead = (((timeBoundsQueuePtr - 1) * numFrames) - delaySamples) % ringCapacity;

    if(numFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset = (ringCapacity + startRead) % ringCapacity;

    if((sourceOffset + numFrames) <= ringCapacity) {
        copyFromBufferRegionAdd(
            destinationBuffer, 0, sourceOffset, numFrames, &internalBuffer, sourceChannel, destinationChannel);
    } else {
        copyFromBufferRegionAdd(destinationBuffer,
                                0,
                                sourceOffset,
                                ringCapacity - sourceOffset,
                                &internalBuffer,
                                sourceChannel,
                                destinationChannel);
        copyFromBufferRegionAdd(destinationBuffer,
                                ringCapacity - sourceOffset,
                                0,
                                numFrames - (ringCapacity - sourceOffset),
                                &internalBuffer,
                                sourceChannel,
                                destinationChannel);
    }

    return kRMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::fetchAdd(juce::AudioBuffer<float>* destinationBuffer,
                                       uint32_t numFrames,
                                       int delaySamples,
                                       int sourceChannel,
                                       int destinationChannel,
                                       float gain) {
    int startRead = (((timeBoundsQueuePtr - 1) * numFrames) - delaySamples) % ringCapacity;

    if(numFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset = (ringCapacity + startRead) % ringCapacity;

    if((sourceOffset + numFrames) <= ringCapacity) {
        copyFromBufferRegion(
            destinationBuffer, 0, sourceOffset, numFrames, &internalBuffer, sourceChannel, destinationChannel, gain);
    } else {
        copyFromBufferRegion(destinationBuffer,
                             0,
                             sourceOffset,
                             ringCapacity - sourceOffset,
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel,
                             gain);
        copyFromBufferRegion(destinationBuffer,
                             ringCapacity - sourceOffset,
                             0,
                             numFrames - (ringCapacity - sourceOffset),
                             &internalBuffer,
                             sourceChannel,
                             destinationChannel,
                             gain);
    }

    return kRMJuceBufferError_OK;
}

RMJuceBufferError RingBuffer::fetchInterpolatedAdd(juce::AudioBuffer<float>* destinationBuffer,
                                                   uint32_t numFrames,
                                                   int delaySamples1,
                                                   int delaySamples2,
                                                   int sourceChannel,
                                                   int destinationChannel,
                                                   int numSamplesToInterp) {
    if(numFrames == 0)
        return kRMJuceBufferError_OK;

    int32_t sourceOffset1 = getOffset(delaySamples1, numFrames);
    int32_t sourceOffset2 = getOffset(delaySamples2 - numSamplesToInterp, numFrames);
    if(sourceOffset2 == 65044) {
    }
    auto y1 = internalBuffer.getSample(sourceChannel, sourceOffset1);
    auto y2 = internalBuffer.getSample(sourceChannel, sourceOffset1 + 1);
    auto y3 = internalBuffer.getSample(sourceChannel, sourceOffset2); //
    auto y4 = internalBuffer.getSample(sourceChannel, sourceOffset2 + 1); //
    interpolator.interpolate(sourceChannel, y1, y2, y3, y4, numSamplesToInterp - 2);

    destinationBuffer->setSample(sourceChannel, 0, y1);
    destinationBuffer->setSample(sourceChannel, 1, y2);

    for(int i = 0; i < numSamplesToInterp - 2; i++) {
        auto yi = interpolator.getNextValue(sourceChannel, i);
        destinationBuffer->setSample(sourceChannel, i + 2, yi);
    }
    if((sourceOffset2 + (numFrames - numSamplesToInterp)) <= ringCapacity) {
        copyFromBufferRegionAdd(destinationBuffer,
                                numSamplesToInterp,
                                sourceOffset2,
                                numFrames - numSamplesToInterp,
                                &internalBuffer,
                                sourceChannel,
                                destinationChannel);

    } else {
        copyFromBufferRegionAdd(destinationBuffer,
                                numSamplesToInterp,
                                sourceOffset2,
                                ringCapacity - sourceOffset2,
                                &internalBuffer,
                                sourceChannel,
                                destinationChannel);
        copyFromBufferRegionAdd(destinationBuffer,
                                ringCapacity - sourceOffset2 + numSamplesToInterp,
                                0,
                                (numFrames - (ringCapacity - sourceOffset2)) - numSamplesToInterp,
                                &internalBuffer,
                                sourceChannel,
                                destinationChannel);
    }

    return kRMJuceBufferError_OK;
}
inline void RingBuffer::copyFromBuffer(int destStartSample,
                                       const juce::AudioBuffer<float>* sourceBuffer,
                                       int sourceStartSample,
                                       int numSamples,
                                       juce::AudioBuffer<float>* destinationBuffer) {
    int numChannels = std::min(sourceBuffer->getNumChannels(), destinationBuffer->getNumChannels());
    while(--numChannels >= 0) {
        if(sourceStartSample > sourceBuffer->getNumSamples()) {
            continue;
        }
        auto destChannel = numChannels;
        auto sourceChannel = numChannels;
        auto totalSamples = std::min(numSamples, sourceBuffer->getNumSamples() - sourceStartSample);

        destinationBuffer->copyFrom(
            destChannel, destStartSample, *sourceBuffer, sourceChannel, sourceStartSample, totalSamples);
    }
}

inline void RingBuffer::copyFromBufferRegion(juce::AudioBuffer<float>* destinationBuffer,
                                             int destStartSample,
                                             int sourceStartSample,
                                             int numSamples,
                                             juce::AudioBuffer<float>* sourceBuffer) {
    int numChannels = std::min(destinationBuffer->getNumChannels(), sourceBuffer->getNumChannels());
    while(--numChannels >= 0) {
        if(destStartSample > sourceBuffer->getNumSamples()) { // potential bug
            continue;
        }
        auto destChannel = numChannels;
        auto sourceChannel = numChannels;
        auto totalSamples = std::min(numSamples, destinationBuffer->getNumSamples()); // potential bug
        destinationBuffer->copyFrom(
            destChannel, destStartSample, *sourceBuffer, sourceChannel, sourceStartSample, totalSamples);
    }
}

inline void RingBuffer::copyFromBufferRegion(juce::AudioBuffer<float>* destinationBuffer,
                                             int destStartSample,
                                             int sourceStartSample,
                                             int numSamples,
                                             juce::AudioBuffer<float>* sourceBuffer,
                                             int sourceChannel,
                                             int destinationChannel) {
    if(destStartSample < sourceBuffer->getNumSamples()) {
        auto totalSamples = std::min(numSamples, destinationBuffer->getNumSamples());
        destinationBuffer->copyFrom(
            destinationChannel, destStartSample, *sourceBuffer, sourceChannel, sourceStartSample, totalSamples);
    }
}

inline void RingBuffer::copyFromBufferRegion(juce::AudioBuffer<float>* destinationBuffer,
                                             int destStartSample,
                                             int sourceStartSample,
                                             int numSamples,
                                             juce::AudioBuffer<float>* sourceBuffer,
                                             int sourceChannel,
                                             int destinationChannel,
                                             float gain) {
    if(destStartSample < sourceBuffer->getNumSamples()) {
        auto totalSamples = std::min(numSamples, destinationBuffer->getNumSamples());
        addBuffer(destinationBuffer,
                  destinationChannel,
                  destStartSample,
                  sourceBuffer,
                  sourceChannel,
                  sourceStartSample,
                  totalSamples,
                  gain);
    }
}

inline void RingBuffer::copyFromBufferRegionAdd(juce::AudioBuffer<float>* destinationBuffer,
                                                int destStartSample,
                                                int sourceStartSample,
                                                int numSamples,
                                                juce::AudioBuffer<float>* sourceBuffer) {
    int numChannels = std::min(destinationBuffer->getNumChannels(), sourceBuffer->getNumChannels());

    while(--numChannels >= 0) {
        if(destStartSample > sourceBuffer->getNumSamples()) {
            continue;
        }
        auto destChannel = numChannels;
        auto sourceChannel = numChannels;
        auto totalSamples = std::min(numSamples, destinationBuffer->getNumSamples());
        destinationBuffer->addFrom(
            destChannel, destStartSample, *sourceBuffer, sourceChannel, sourceStartSample, totalSamples);
    }
}

inline void RingBuffer::copyFromBufferRegionAdd(juce::AudioBuffer<float>* destinationBuffer,
                                                int destStartSample,
                                                int sourceStartSample,
                                                int numSamples,
                                                juce::AudioBuffer<float>* sourceBuffer,
                                                int sourceChannel,
                                                int destinationChannel) {
    if(destStartSample < sourceBuffer->getNumSamples()) {
        auto totalSamples = std::min(numSamples, destinationBuffer->getNumSamples());
        destinationBuffer->addFrom(
            destinationChannel, destStartSample, *sourceBuffer, sourceChannel, sourceStartSample, totalSamples);
    }
}

inline void RingBuffer::addBuffer(juce::AudioBuffer<float>* dest,
                                  int destChannel,
                                  int destStartSample,
                                  const juce::AudioBuffer<float>* source,
                                  int sourceChannel,
                                  int sourceStartSample,
                                  int numSamples,
                                  float gain) {
    jassert(juce::isPositiveAndBelow(destChannel, dest->getNumChannels()));
    jassert(destStartSample >= 0 && numSamples >= 0 && destStartSample + numSamples <= dest->getNumSamples());
    jassert(juce::isPositiveAndBelow(sourceChannel, source->getNumChannels()));
    jassert(sourceStartSample >= 0 && sourceStartSample + numSamples <= source->getNumSamples());

    if(gain != 0.0f && numSamples > 0) {
        auto* d = dest->getWritePointer(destChannel, destStartSample);
        auto* s = source->getReadPointer(sourceChannel, sourceStartSample);
        if(gain != 1.0f)
            juce::FloatVectorOperations::addWithMultiply(d, s, gain, numSamples);
        else
            juce::FloatVectorOperations::add(d, s, numSamples);
    }
}

void RingBuffer::updateTimeBounds(SampleTime newStartTime, SampleTime newEndTime) {
    uint32_t nextPtr = timeBoundsQueuePtr + 1;
    uint32_t index = nextPtr & generalRingTimeBoundsQueueMask;

    timeBoundsQueue[index].startTime = newStartTime;
    timeBoundsQueue[index].endTime = newEndTime;
    timeBoundsQueue[index].updateCounter = nextPtr;
    atomicCompareAndSwap(timeBoundsQueuePtr, timeBoundsQueuePtr + 1, (int32_t*) &timeBoundsQueuePtr);
}

inline bool RingBuffer::atomicCompareAndSwap(int32_t oldValue, int32_t newValue, volatile int32_t* theValue) {
#if TARGET_OS_WIN32
    long lRetVal = InterlockedCompareExchange((volatile long*) theValue, newValue, oldValue);
    return (oldValue == lRetVal);
#else
    return OSAtomicCompareAndSwap32Barrier(oldValue, newValue, (volatile int32_t*) theValue);
#endif
}

// next power of two greater or equal to x
inline uint32_t RingBuffer::nextPowerOfTwo(uint32_t x) {
    return 1 << log2Ceil(x);
}

// base 2 log of next power of two greater or equal to x
inline uint32_t RingBuffer::log2Ceil(uint32_t x) {
    return 32 - countLeadingZeroes(x - 1);
}

inline uint32_t RingBuffer::countLeadingZeroes(uint32_t arg) {
    // GNUC / LLVM have a builtin
#if defined(__GNUC__) || defined(__llvm___)
    #if(TARGET_CPU_X86 || TARGET_CPU_X86_64)
    if(arg == 0)
        return 32;
    #endif // TARGET_CPU_X86 || TARGET_CPU_X86_64
    return static_cast<uint32_t>(__builtin_clz(arg));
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
