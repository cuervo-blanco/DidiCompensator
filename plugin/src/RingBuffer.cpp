#include "DidiCompensate/RingBuffer.h"
#include "DidiCompensate/Utilities/PeakFinder.h"
#include "DidiCompensate/Utilities/Interpolation.h"
#include "DidiCompensate/PluginProcessor.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#if defined(_MSC_VER) && (defined(_M_IX86) || defined(_M_X64))
    #include <intrin.h>
#elif (defined(__GNUC__) || defined(__clang__)) && (defined(__i386__) || defined(__x86_64__))
    #include <x86intrin.h>
#endif

#include <atomic>
#include <algorithm>
#include <vector>
#include <cassert>
#include <atomic>

namespace audio_plugin {
RingBuffer::RingBuffer() {
    channelCount = 0;
    ringBufferSize = 0;
}

RingBuffer::~RingBuffer() {
    deallocateBuffer();
}

void RingBuffer::allocateBuffer(int numChannels, BlockSize blockSize) {
    DBG("Allocating buffer with numChannels=" << numChannels << " and blockSize=" << juce::String(blockSize));
    deallocateBuffer();
    auto bufferSize = nextPowerOfTwo(blockSize);

    internalBuffer.setSize(numChannels, static_cast<int>(bufferSize));
    DBG("internalBuffer after setSize: channels=" << internalBuffer.getNumChannels()
                                                  << ", samples=" << internalBuffer.getNumSamples());

    if(internalBuffer.getNumSamples() == 0) {
        DBG("Error: internalBuffer allocation failed!");
    }

    internalBuffer.clear();
    channelCount = numChannels;
    ringBufferSize = static_cast<SampleTime>(bufferSize);
    interpolationProcessor.initialize(numChannels);

    for(SampleTime i = 0; i < GENERAL_RING_TIME_BOUNDS_QUEUE_SIZE; ++i) {
        timeBoundsQueue[i].startTime = 0;
        timeBoundsQueue[i].endTime = 0;
        timeBoundsQueue[i].writeCounter = 0;
    }
    timeBoundsQueuePtr.store(0);

    DBG("After allocation: internalBuffer samples=" << internalBuffer.getNumSamples() << ", ringBufferSize=" << juce::String(ringBufferSize));
}

void RingBuffer::deallocateBuffer() {
    channelCount = 0;
    ringBufferSize = 0;
    internalBuffer.setSize(0, 0);
}

void RingBuffer::writeBufferMultiChannel(const WriteFrame& writeFrame) {
    int destinationOffset = static_cast<int>(writeFrame.writeBounds.writeStart);
    int srcOffset = static_cast<int>(writeFrame.writeBounds.writeOffset);
    int numSamples = static_cast<int>(writeFrame.writeBounds.writeDuration);

    auto sourceBuffer = writeFrame.sourceBuffer;
    auto destinationBuffer = writeFrame.destinationBuffer;

    int numChannels = std::min(sourceBuffer->getNumChannels(), destinationBuffer->getNumChannels());
    for(int ch = 0; ch < numChannels; ++ch) {
        if(srcOffset >= destinationBuffer->getNumSamples()) {
            continue;
        }

        destinationBuffer->copyFrom(ch,
                                    destinationOffset,
                                    *sourceBuffer,
                                    ch,
                                    srcOffset,
                                    std::min(numSamples, sourceBuffer->getNumSamples() - srcOffset));
    }
}

RingBufferResult RingBuffer::writeAudioData(juce::AudioBuffer<float>* audioBuffer,
                                            SampleTime sizeOfBufferInFrames,
                                            int writeOffset) {
    if(sizeOfBufferInFrames == 0) {
        return RingBufferResult::OK;
    }
    if(sizeOfBufferInFrames > ringBufferSize) {
        return RingBufferResult::BUFFER_OVERFLOW;
    }

    auto writeStart = computeStartWrite(sizeOfBufferInFrames, writeOffset);
    auto endWrite = adjustWriteBounds(writeStart, sizeOfBufferInFrames);
    auto destinationWriteOffset = static_cast<SampleTime>(writeOffset);

    auto writeBounds = WriteBounds {
        writeStart,
        destinationWriteOffset,
        sizeOfBufferInFrames,
    };
    writeAudioBlock(writeBounds, audioBuffer);

    updateTimeBounds(getStartTime(), endWrite);
    return RingBufferResult::OK;
}

SampleTime RingBuffer::computeStartWrite(SampleTime durationInFrames, int writeOffset) {
    SampleTime writeStart = (timeBoundsQueuePtr.load() * durationInFrames);

    auto wrappedOffset = (writeOffset < 0)
                             ? (static_cast<int>(ringBufferSize) + writeOffset)
                             : writeOffset;

    return (writeStart + static_cast<SampleTime>(wrappedOffset)) & (ringBufferSize - 1);
}

SampleTime RingBuffer::adjustWriteBounds(SampleTime& writeStart, SampleTime durationInFrames) {
    SampleTime endWrite = writeStart + durationInFrames;

    if(writeStart < getEndTime()) {
        updateTimeBounds(writeStart, writeStart);
    } else if(endWrite - getStartTime() > ringBufferSize) {
        writeStart = writeStart % ringBufferSize;
        endWrite = writeStart + durationInFrames;
    }
    return endWrite;
}

void RingBuffer::writeAudioBlock(WriteBounds writeBounds,
                                 juce::AudioBuffer<float>* audioBuffer) {
    if((writeBounds.writeStart + writeBounds.writeDuration) <= ringBufferSize) {
        WriteFrame writeFrame = createWriteFrame(writeBounds, audioBuffer, &internalBuffer);
        handleSingleWrite(writeFrame);
    } else {
        WriteFrame writeFrame = createWriteFrame(writeBounds, audioBuffer, &internalBuffer);
        handleSplitWrite(writeFrame);
    }
}

void RingBuffer::handleSingleWrite(WriteFrame writeFrame) {
    writeBufferMultiChannel(writeFrame);
    writeStartFrame = writeFrame.writeBounds.writeStart;
}

void RingBuffer::handleSplitWrite(WriteFrame& writeFrame) {
    auto duration = writeFrame.writeBounds.writeDuration;
    auto startOffset = DEFAULT_ZERO;
    auto writeOffset = writeFrame.writeBounds.writeOffset;

    writeFrame.writeBounds.writeStart = startOffset;
    auto newWriteOffset = duration - writeOffset;
    writeFrame.writeBounds.writeOffset = newWriteOffset;

    writeBufferMultiChannel(writeFrame);

    auto writeDuration = duration - writeOffset;
    auto primaryOffset = writeOffset;
    auto secondaryOffset = DEFAULT_ZERO;

    writeFrame.writeBounds.writeDuration = writeDuration;
    writeFrame.writeBounds.writeStart = primaryOffset;
    writeFrame.writeBounds.writeOffset = secondaryOffset;

    writeBufferMultiChannel(writeFrame);
}

void RingBuffer::copyBufferSingleChannel(const ReadFrame& readFrame) {
    auto srcOffset = static_cast<int>(readFrame.firstFrameMap.sourceFrame.offset.value_or(0));
    auto destOffset = static_cast<int>(readFrame.firstFrameMap.destinationFrame.offset.value_or(0));
    auto numSamples = readFrame.firstFrameMap.readDuration.value_or(DEFAULT_ZERO);

    if(numSamples == 0) {
        return;
    }
    auto& destinationBuffer = readFrame.destinationBuffer;
    int sourceChannel = readFrame.firstFrameMap.sourceFrame.channel;
    int destinationChannel = readFrame.firstFrameMap.destinationFrame.channel;

    auto numSamplesToCopy = std::min(
        static_cast<SampleRange>(numSamples),
        static_cast<SampleRange>(destinationBuffer->getNumSamples() - destOffset));
    int numSamplesToCopyInt = static_cast<int>(numSamplesToCopy);

    auto& sourceBuffer = getSourceBuffer(readFrame);

    if(destOffset < sourceBuffer.getNumSamples()) {
        destinationBuffer->copyFrom(destinationChannel, destOffset, sourceBuffer, sourceChannel, srcOffset, numSamplesToCopyInt);
    }
}

juce::AudioBuffer<float>& RingBuffer::getSourceBuffer(const ReadFrame& readFrame) {
    if(readFrame.sourceBuffer)
        return *readFrame.sourceBuffer;
    return internalBuffer;
}

RingBufferResult RingBuffer::readSingleChannelAudioData(ReadFrame& readFrame) {
    auto readSize = readFrame.firstFrameMap.readDuration.value_or(0);
    if(readSize == 0) {
        return RingBufferResult::OK;
    }

    auto delayValue = readFrame.firstFrameMap.sourceFrame.offset.value_or(DEFAULT_OFFSET);

    SampleRange maxSampleRange = static_cast<int32_t>(ringBufferSize);
    SampleTime timeIndex = static_cast<SampleTime>(timeBoundsQueuePtr.load()) - 1;
    SampleTime readPosition = timeIndex * readSize;
    SampleRange adjustedReadPosition = static_cast<SampleRange>(readPosition) - delayValue;
    SampleRange startRead = adjustedReadPosition % maxSampleRange;
    SampleRange sourceOffset = startRead % maxSampleRange;

    if((sourceOffset + static_cast<int32_t>(readSize)) <= static_cast<int32_t>(ringBufferSize)) {
        readFrame.firstFrameMap.sourceFrame.offset = sourceOffset;
        readFrame.firstFrameMap.destinationFrame.offset = DEFAULT_OFFSET;
        readFrame.firstFrameMap.readDuration = readSize;
        copyBufferSingleChannel(readFrame);
    } else {
        auto totalDuration = ringBufferSize - static_cast<SampleTime>(sourceOffset);

        if(totalDuration > 0) {
            readFrame.firstFrameMap.sourceFrame.offset = sourceOffset;
            readFrame.firstFrameMap.destinationFrame.offset = DEFAULT_OFFSET;
            readFrame.firstFrameMap.readDuration = totalDuration;

            copyBufferSingleChannel(readFrame);
        }

        SampleTime remainingDuration = readSize - totalDuration;

        if(remainingDuration > 0) {
            readFrame.firstFrameMap.sourceFrame.offset = 0;
            readFrame.firstFrameMap.destinationFrame.offset = totalDuration;
            readFrame.firstFrameMap.readDuration = remainingDuration;

            copyBufferSingleChannel(readFrame);
        }
    }

    return RingBufferResult::OK;
}

RingBufferResult RingBuffer::readLargerBuffer(ReadFrame& readFrame, SampleTime readSize) {
    if(readSize == 0) {
        return RingBufferResult::OK;
    }
    SampleTime numSamplesToCopy = readFrame.firstFrameMap.readDuration.value_or(DEFAULT_ZERO);
    SampleRange delayValue = readFrame.firstFrameMap.sourceFrame.offset.value_or(DEFAULT_OFFSET);
    SampleRange samplesToCopy = static_cast<SampleRange>(numSamplesToCopy);

    SampleTime timeIndex = static_cast<SampleTime>(timeBoundsQueuePtr.load()) - 1;
    SampleTime readPosition = timeIndex * readSize;
    SampleRange maxSampleRange = static_cast<int32_t>(ringBufferSize);
    SampleRange adjustedReadPosition = static_cast<SampleRange>(readPosition) - delayValue;
    SampleRange startRead = adjustedReadPosition % maxSampleRange;

    SampleRange readOffset = static_cast<SampleRange>(readSize);
    SampleRange internalBufferSize = static_cast<SampleRange>(ringBufferSize);
    SampleRange sourceOffset = (readOffset + startRead) % internalBufferSize;

    readFrame.destinationBuffer = &internalBuffer;

    if(sourceOffset + samplesToCopy <= internalBufferSize) {
        readFrame.firstFrameMap.sourceFrame.offset = sourceOffset;
        readFrame.firstFrameMap.destinationFrame.offset = DEFAULT_OFFSET;
        readFrame.firstFrameMap.readDuration = numSamplesToCopy;
        copyBufferSingleChannel(readFrame);
    } else {
        auto totalDuration = ringBufferSize - static_cast<SampleTime>(sourceOffset);
        readFrame.firstFrameMap.sourceFrame.offset = sourceOffset;
        readFrame.firstFrameMap.destinationFrame.offset = DEFAULT_OFFSET;
        readFrame.firstFrameMap.readDuration = totalDuration;
        copyBufferSingleChannel(readFrame);
        readFrame.firstFrameMap.sourceFrame.offset = DEFAULT_OFFSET;
        readFrame.firstFrameMap.destinationFrame.offset = internalBufferSize - sourceOffset;
        readFrame.firstFrameMap.readDuration = numSamplesToCopy - totalDuration;
        copyBufferSingleChannel(readFrame);
    }

    return RingBufferResult::OK;
}

SampleRange RingBuffer::computeBufferOffset(SampleRange delayInSamples, SampleTime blockSize) {
    if(ringBufferSize == 0) {
        DBG("Error: ringBufferSize is 0! Preventing modulo crash.");
        return 0;
    }
    SampleRange framesPerBlock = static_cast<SampleRange>(blockSize);
    SampleRange previousBlockIndex = static_cast<SampleRange>((static_cast<SampleTime>(timeBoundsQueuePtr.load()) - 1));
    auto framePosition = (previousBlockIndex * framesPerBlock) - delayInSamples;

    if(ringBufferSize > 0) {
        return wrappedOffset(framePosition);
    } else {
        DBG("Error: ringBufferSize is zero, cannot compute startRead.");
        return 0;
    }
}

SampleRange RingBuffer::wrappedOffset(SampleRange framePosition) {
    auto wrapLimit = static_cast<int64_t>(ringBufferSize);
    auto startRead = (framePosition % wrapLimit + wrapLimit) % wrapLimit;
    auto offset = static_cast<int32_t>((wrapLimit + startRead) % wrapLimit);
    return offset;
}

RingBufferResult RingBuffer::readCrossFade(ReadFrame& readFrame) {
    auto readDuration = readFrame.firstFrameMap.readDuration.value_or(DEFAULT_ZERO);
    auto blendFactor = static_cast<int>(readFrame.firstFrameMap.blendFactor.value_or(DEFAULT_BLEND));

    RingBufferResult error = validateCrossFadeParameters(readDuration, blendFactor);
    if(error != RingBufferResult::OK) {
        return error;
    }

    auto [sourceOffset, destinationOffset] = computeSourceOffsets(readFrame);

    readFrame.firstFrameMap.sourceFrame.offset = sourceOffset;
    readFrame.firstFrameMap.destinationFrame.offset = destinationOffset;

    applyCrossFadeMixing(readFrame);
    readRemainingSamples(readFrame);

    return RingBufferResult::OK;
}

RingBufferResult RingBuffer::validateCrossFadeParameters(SampleTime& readDuration, int blendFactor) {
    if(blendFactor > static_cast<int>(readDuration)) {
        readDuration = static_cast<uint32_t>(blendFactor);
    }
    if(readDuration == 0) {
        return RingBufferResult::INVALID_FRAME_COUNT;
    }
    return RingBufferResult::OK;
}

std::pair<int32_t, int32_t> RingBuffer::computeSourceOffsets(ReadFrame readFrame) {
    SampleRange firstOffset = readFrame.firstFrameMap.sourceFrame.offset.value_or(DEFAULT_OFFSET);
    SampleRange numSamplesCrossFade = readFrame.firstFrameMap.blendFactor.value_or(DEFAULT_BLEND);

    auto durationInFrames = static_cast<SampleTime>(readFrame.firstFrameMap.readDuration.value_or(DEFAULT_ZERO));

    SampleRange sourceOffset1 = computeBufferOffset(firstOffset + numSamplesCrossFade, durationInFrames);
    SampleRange sourceOffset2 = computeBufferOffset(firstOffset, durationInFrames);

    return { sourceOffset1, sourceOffset2 };
}

void RingBuffer::applyCrossFadeMixing(ReadFrame readFrame) {
    auto destinationBuffer = readFrame.destinationBuffer;

    auto sourceChannel = readFrame.firstFrameMap.sourceFrame.channel;
    auto sourceOffset = readFrame.firstFrameMap.sourceFrame.offset.value_or(DEFAULT_OFFSET);

    auto destinationChannel = readFrame.firstFrameMap.destinationFrame.channel;
    auto destinationOffset = readFrame.firstFrameMap.destinationFrame.offset.value_or(DEFAULT_OFFSET);

    auto numSamplesCrossFade = readFrame.firstFrameMap.blendFactor.value_or(DEFAULT_BLEND);
    auto sourceBuffer = getSourceBuffer(readFrame);

    float factor = 1.0f / static_cast<float>(numSamplesCrossFade);

    for(SampleRange i = 0; i < numSamplesCrossFade; i++) {
        auto bufferSize = internalBuffer.getNumSamples();
        auto internalRingBufferSize = static_cast<SampleRange>(ringBufferSize);

        auto sourceIndex = computeWrappedIndex(sourceOffset + i, bufferSize);
        auto earlierSample = sourceBuffer.getSample(sourceChannel, static_cast<int>(sourceIndex));

        auto destinationIndex = computeWrappedIndex(destinationOffset + i - numSamplesCrossFade, internalRingBufferSize);
        auto laterSample = sourceBuffer.getSample(sourceChannel, static_cast<int>(destinationIndex));

        auto crossfadeWeight = factor * i;
        auto mixedSample = (earlierSample * (1.0 - crossfadeWeight)) + (laterSample * crossfadeWeight);
        destinationBuffer->setSample(destinationChannel, static_cast<int>(i), static_cast<float>(mixedSample));
    }
}
SampleRange RingBuffer::computeWrappedIndex(SampleRange index, SampleRange bufferSize) {
    return ((index % bufferSize) + bufferSize) % bufferSize;
}

void RingBuffer::readRemainingSamples(ReadFrame& readFrame) {
    auto copyOffset = static_cast<uint64_t>(readFrame.firstFrameMap.destinationFrame.offset.value_or(DEFAULT_OFFSET));
    auto duration = readFrame.firstFrameMap.readDuration.value_or(DEFAULT_ZERO);
    auto numSamplesCrossFade = readFrame.firstFrameMap.blendFactor.value_or(DEFAULT_BLEND);

    auto remainingSamples = duration - static_cast<uint64_t>(numSamplesCrossFade);

    if(copyOffset + remainingSamples <= static_cast<uint64_t>(ringBufferSize)) {
        readFrame.firstFrameMap.sourceFrame.offset = copyOffset;
        readFrame.firstFrameMap.destinationFrame.offset = numSamplesCrossFade;
        readFrame.firstFrameMap.readDuration = remainingSamples;
        copyBufferSingleChannel(readFrame);

    } else {
        auto samplesToEnd = ringBufferSize - copyOffset;
        readFrame.firstFrameMap.sourceFrame.offset = copyOffset;
        readFrame.firstFrameMap.destinationFrame.offset = numSamplesCrossFade;
        readFrame.firstFrameMap.readDuration = samplesToEnd;

        copyBufferSingleChannel(readFrame);

        auto offset = static_cast<SampleRange>(samplesToEnd);
        readFrame.firstFrameMap.sourceFrame.offset = DEFAULT_OFFSET;
        readFrame.firstFrameMap.destinationFrame.offset = offset + numSamplesCrossFade;
        readFrame.firstFrameMap.readDuration = remainingSamples - samplesToEnd;
        copyBufferSingleChannel(readFrame);
    }
}

void RingBuffer::updateTimeBounds(SampleTime startTime, SampleTime endTime) {
    uint32_t nextPtr = timeBoundsQueuePtr.load() + 1;
    uint32_t index = nextPtr & GENERAL_RING_TIME_BOUNDS_QUEUE_MASK;

    timeBoundsQueue[index].startTime = startTime;
    timeBoundsQueue[index].endTime = endTime;
    timeBoundsQueue[index].writeCounter = nextPtr;
    atomicCompareAndSwap(timeBoundsQueuePtr.load(), timeBoundsQueuePtr.load() + 1, &timeBoundsQueuePtr);
}

SampleTime RingBuffer::getStartTime() const {
    return timeBoundsQueue[timeBoundsQueuePtr.load() & GENERAL_RING_TIME_BOUNDS_QUEUE_MASK].startTime;
}
SampleTime RingBuffer::getEndTime() const {
    return timeBoundsQueue[timeBoundsQueuePtr.load() & GENERAL_RING_TIME_BOUNDS_QUEUE_MASK].endTime;
}

SampleTime RingBuffer::getBufferSize() const {
    return ringBufferSize;
}

int RingBuffer::getNumChannels() const {
    return channelCount;
}

juce::AudioBuffer<float> RingBuffer::getInternalBuffer() const {
    return internalBuffer;
}

float RingBuffer::getSample(int channel, int sampleNumber) const {
    return internalBuffer.getSample(channel, sampleNumber);
}

float RingBuffer::getMaxAmplitude(int channel, int delay, SampleTime numSamples, SampleTime bufferSize) {
    if(numSamples == 0) {
        DBG("Error: numSamples cannot be zero. Returning default value.");
        return 0.0f;
    }
    float maxSample = 0;
    auto sourceOffset = computeBufferOffset(delay, bufferSize);

    if(internalBuffer.getNumSamples() == 0) {
        DBG("Error: internalBuffer has zero samples! Preventing modulo crash.");
        return 0.0f;
    }

    auto blockSize = static_cast<int>(numSamples);
    for(int i = 0; i < blockSize; i++) {
        int off = static_cast<int>((sourceOffset + i) % internalBuffer.getNumSamples());
        float sample = internalBuffer.getSample(channel, off);

        if(sample > maxSample) {
            maxSample = sample;
        }
    }

    return maxSample;
}

float RingBuffer::getAverageAmplitude(int channel, int delay, SampleTime numSamples, SampleTime bufferSize) {
    if(numSamples == 0) {
        DBG("Error: numSamples cannot be zero. Returning default value.");
        return 0.0f;
    }

    float promSample = 0;
    auto sourceOffset = computeBufferOffset(delay, bufferSize);
    if(internalBuffer.getNumSamples() == 0) {
        DBG("Error: internalBuffer has zero samples! Preventing modulo crash.");
        return 0.0f;
    }

    auto blockSize = static_cast<int>(numSamples);
    for(int i = 0; i < blockSize; i++) {
        int offset = static_cast<int>((sourceOffset + i) % internalBuffer.getNumSamples());
        float sample = internalBuffer.getSample(channel, offset);
        promSample = promSample + sample;
    }
    promSample = promSample / numSamples;
    return promSample;
}

inline bool RingBuffer::atomicCompareAndSwap(uint32_t oldValue, uint32_t newValue, std::atomic<uint32_t>* targetValue) {
#if TARGET_OS_WIN32
    long lRetVal = InterlockedCompareExchange((volatile long*) targetValue, newValue, oldValue);
    return (oldValue == lRetVal);
#else
    return std::atomic_compare_exchange_strong(targetValue, &oldValue, newValue);
#endif
}

inline uint32_t RingBuffer::nextPowerOfTwo(uint32_t x) {
    return 1 << log2Ceil(x);
}

inline uint32_t RingBuffer::log2Ceil(uint32_t x) {
    return 32 - countLeadingZeroBits(x - 1);
}

inline uint32_t RingBuffer::countLeadingZeroBits(uint32_t value) {
    if(value <= 0)
        return 32;

#if defined(__GNUC__) || defined(__llvm__)
    return static_cast<uint32_t>(__builtin_clz(static_cast<uint32_t>(value)));

#elif defined(_MSC_VER) // MSVC (Windows)
    unsigned long index;
    _BitScanReverse(&index, value);
    return 31 - index; // Convert to leading zero count

#else
    #error "Unsupported architecture"
#endif
}
} // namespace audio_plugin
