#include "DidiCompensate/RingBuffer.h"
#include "DidiCompensate/Utilities/PeakFinder.h"
#include "DidiCompensate/Utilities/Interpolation.h"
#include "DidiCompensate/PluginProcessor.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#if defined(_MSC_VER)
  #include <intrin.h>
#elif defined(__GNUC__) || defined(__clang__)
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

void RingBuffer::allocateBuffer(int numChannels, uint32_t capacityFrames) {
  DBG("Allocating buffer with numChannels=" << numChannels << " and capacityFrames=" << juce::String(capacityFrames));
  deallocateBuffer();
  capacityFrames = nextPowerOfTwo(capacityFrames);

  internalBuffer.setSize(numChannels, static_cast<int>(capacityFrames));
  DBG("internalBuffer after setSize: channels=" << internalBuffer.getNumChannels()
                                                << ", samples=" << internalBuffer.getNumSamples());

  if(internalBuffer.getNumSamples() == 0) {
    DBG("Error: internalBuffer allocation failed!");
  }

  internalBuffer.clear();
  channelCount = numChannels;
  ringBufferSize = static_cast<uint64_t>(capacityFrames);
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

void RingBuffer::storeBufferMultiChannel(const WriteFrame& writeFrame){

  int srcOffset = writeFrame.writeBounds.startWrite;
  int destinationOffset = writeFrame.writeBounds.writeOffset;

  int nbytes = writeFrame.writeBounds.duration;
  auto audioBuffer = writeFrame.firstBuffer;
  auto JBuffer = writeFrame.secondBuffer;

  int nchannels = std::min(audioBuffer->getNumChannels(), JBuffer->getNumChannels());

  while(--nchannels >= 0) {
    if(srcOffset > audioBuffer->getNumSamples())
      continue;

    JBuffer->copyFrom(nchannels, destinationOffset, *audioBuffer, nchannels, srcOffset, std::min(nbytes, audioBuffer->getNumSamples() - srcOffset));
  }
}

RingBufferError RingBuffer::storeAudioData(juce::AudioBuffer<float>* audioBuffer, 
    SampleTime sizeOfBufferInFrames, int writeOffset) {

    if (sizeOfBufferInFrames == 0){
      return RingBufferError::OK;
    } 
    if (sizeOfBufferInFrames > ringBufferSize){
      return RingBufferError::BUFFER_OVERFLOW;
    } 

    SampleTime startWrite = computeStartWrite(sizeOfBufferInFrames, writeOffset);
    SampleTime endWrite = adjustWriteBounds(startWrite, sizeOfBufferInFrames);

    SampleTime destinationWriteOffset = computeWriteOffset(startWrite);
    auto writeBounds = WriteBounds {
      startWrite, 
      destinationWriteOffset, 
      sizeOfBufferInFrames,
    };
    writeAudioData(writeBounds, audioBuffer);

    updateTimeBounds(getStartTime(), endWrite);
    return RingBufferError::OK;
}

SampleTime RingBuffer::computeStartWrite(SampleTime durationInFrames, int writeOffset) {
    SampleTime startWrite = (static_cast<SampleTime>(timeBoundsQueuePtr.load()) * durationInFrames);
    SampleTime wrappedOffset;
    if (writeOffset < 0) {
        wrappedOffset = ringBufferSize - static_cast<SampleTime>(-writeOffset);
    } else {
        wrappedOffset = static_cast<SampleTime>(writeOffset);
    }
    return (startWrite + wrappedOffset) % ringBufferSize;
}

SampleTime RingBuffer::adjustWriteBounds(SampleTime& startWrite, SampleTime durationInFrames) {
    SampleTime endWrite = startWrite + durationInFrames;

    if (startWrite < getEndTime()) {
        updateTimeBounds(startWrite, startWrite);
    } else if (endWrite - getStartTime() > ringBufferSize) {
        startWrite = startWrite % ringBufferSize;
        endWrite = startWrite + durationInFrames;
    }
    return endWrite;
}

SampleTime RingBuffer::computeWriteOffset(SampleTime& startWrite) {
    return (ringBufferSize - startWrite) % ringBufferSize;
}

void RingBuffer::writeAudioData(WriteBounds writeBounds, 
                                juce::AudioBuffer<float>* audioBuffer) {

  if ((writeBounds.startWrite + writeBounds.duration) <= ringBufferSize) {
    WriteFrame writeFrame = createWriteFrame(writeBounds, audioBuffer, &internalBuffer);
    handleSingleWrite(writeFrame);
  } else {
    WriteFrame writeFrame = createWriteFrame(writeBounds, audioBuffer, &internalBuffer);
    handleSplitWrite(writeFrame);
  }
}

void RingBuffer::handleSingleWrite(WriteFrame writeFrame){
  storeBufferMultiChannel(writeFrame);
  writeStartFrame = writeFrame.writeBounds.startWrite;
}

void RingBuffer::handleSplitWrite(WriteFrame& writeFrame){
  auto duration = writeFrame.writeBounds.duration;
  auto startOffset = DEFAULT_ZERO;
  auto writeOffset = writeFrame.writeBounds.writeOffset;

  writeFrame.writeBounds.startWrite = startOffset;
  auto newWriteOffset = duration - writeOffset;
  writeFrame.writeBounds.writeOffset = newWriteOffset;

  storeBufferMultiChannel(writeFrame);

  auto writeDuration = duration - writeOffset;
  auto primaryOffset = writeOffset;
  auto secondaryOffset = DEFAULT_ZERO;

  writeFrame.writeBounds.duration = writeDuration;
  writeFrame.writeBounds.startWrite = primaryOffset;
  writeFrame.writeBounds.writeOffset = secondaryOffset;

  storeBufferMultiChannel(writeFrame);
}

void RingBuffer::copyBufferSingleChannel(const FetchFrame& fetchFrame) {
  auto srcOffset = fetchFrame.firstFrameMap.firstFrame.index;
  auto destOffset = fetchFrame.firstFrameMap.firstFrame.index;
  auto nbytes = fetchFrame.firstFrameMap.duration.value_or(DEFAULT_ZERO);

  if (fetchFrame.secondFrameMap.has_value()) {
    auto sourceChannel = fetchFrame.secondFrameMap->firstFrame.index;
    auto destinationChannel = fetchFrame.secondFrameMap->secondFrame.index;

    auto& audioBuffer = fetchFrame.firstBuffer;
    int chunkSize = static_cast<int>(nbytes);

    if (destOffset < internalBuffer.getNumSamples()) {
        audioBuffer->copyFrom(destinationChannel, destOffset, internalBuffer, sourceChannel, srcOffset, 
                             std::min(chunkSize, audioBuffer->getNumSamples()));
    }
  }
}

RingBufferError RingBuffer::fetchSingleChannelAudioData(FetchFrame& fetchFrame){
  auto fetchSize = fetchFrame.firstFrameMap.duration.value_or(0);
  if(fetchSize == 0){
    return RingBufferError::OK;
  }

  auto delayValue = fetchFrame.firstFrameMap.firstFrame.offset.value_or(DEFAULT_OFFSET);

  SampleRange maxSampleRange = static_cast<int32_t>(ringBufferSize);
  SampleTime timeIndex = static_cast<SampleTime>(timeBoundsQueuePtr.load()) - 1;
  SampleTime readPosition = timeIndex * fetchSize;
  SampleRange adjustedReadPosition = static_cast<SampleRange>(readPosition) - delayValue;
  SampleRange startRead = adjustedReadPosition % maxSampleRange;
  SampleRange sourceOffset = maxSampleRange + startRead  % maxSampleRange;

  if((sourceOffset + static_cast<int32_t>(fetchSize)) <= static_cast<int32_t>(ringBufferSize)) {
    fetchFrame.firstFrameMap.firstFrame.offset = sourceOffset;
    fetchFrame.firstFrameMap.secondFrame.offset = DEFAULT_OFFSET;
    copyBufferSingleChannel(fetchFrame);
  } else {
    auto totalDuration = ringBufferSize - static_cast<SampleTime>(sourceOffset);
    fetchFrame.firstFrameMap.firstFrame.offset = sourceOffset;
    fetchFrame.firstFrameMap.secondFrame.offset = DEFAULT_OFFSET;
    fetchFrame.firstFrameMap.duration = totalDuration;
    copyBufferSingleChannel(fetchFrame);

    fetchFrame.firstFrameMap.firstFrame.offset = DEFAULT_OFFSET;
    fetchFrame.firstFrameMap.secondFrame.offset = totalDuration;
    auto duration = fetchSize - totalDuration;
    fetchFrame.firstFrameMap.duration = duration;
    copyBufferSingleChannel(fetchFrame);
  }

  return RingBufferError::OK;
}

RingBufferError RingBuffer::fetchLargerBuffer(FetchFrame& fetchFrame, SampleTime fetchSize){
  if(fetchSize == 0){
    return RingBufferError::OK;
  }
  SampleTime numSamplesToCopy = fetchFrame.firstFrameMap.duration.value_or(DEFAULT_ZERO);
  SampleRange delayValue = fetchFrame.firstFrameMap.firstFrame.offset.value_or(DEFAULT_OFFSET);
  SampleRange samplesToCopy = static_cast<SampleRange>(numSamplesToCopy);

  SampleTime timeIndex = static_cast<SampleTime>(timeBoundsQueuePtr.load()) - 1;
  SampleTime readPosition = timeIndex * fetchSize;
  SampleRange maxSampleRange = static_cast<int32_t>(ringBufferSize);
  SampleRange adjustedReadPosition = static_cast<SampleRange>(readPosition) - delayValue;
  SampleRange startRead = adjustedReadPosition % maxSampleRange;

  SampleRange fetchOffset = static_cast<SampleRange>(fetchSize);
  SampleRange internalBufferSize = static_cast<SampleRange>(ringBufferSize);
  SampleRange sourceOffset = (fetchOffset + startRead) % internalBufferSize;

  fetchFrame.secondBuffer = &internalBuffer;

  if(sourceOffset + samplesToCopy <= internalBufferSize) {
    fetchFrame.firstFrameMap.firstFrame.offset = sourceOffset;
    fetchFrame.firstFrameMap.secondFrame.offset = DEFAULT_OFFSET;
    fetchFrame.firstFrameMap.duration = numSamplesToCopy;
    copyBufferSingleChannel(fetchFrame);
  } else {
    auto totalDuration = ringBufferSize - static_cast<SampleTime>(sourceOffset);
    fetchFrame.firstFrameMap.firstFrame.offset = sourceOffset;
    fetchFrame.firstFrameMap.secondFrame.offset = DEFAULT_OFFSET;
    fetchFrame.firstFrameMap.duration = totalDuration;
    copyBufferSingleChannel(fetchFrame);
    fetchFrame.firstFrameMap.firstFrame.offset = DEFAULT_OFFSET;
    fetchFrame.firstFrameMap.secondFrame.offset = internalBufferSize - sourceOffset;
    fetchFrame.firstFrameMap.duration = numSamplesToCopy - totalDuration;
    copyBufferSingleChannel(fetchFrame);
  }

  return RingBufferError::OK;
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

SampleRange RingBuffer::wrappedOffset(SampleRange framePosition){
  auto wrapLimit = static_cast<int64_t>(ringBufferSize);
  auto startRead = (framePosition % wrapLimit + wrapLimit) % wrapLimit;
  auto offset = static_cast<int32_t>((wrapLimit + startRead) % wrapLimit);
  return offset;
}

RingBufferError RingBuffer::fetchCrossFade(FetchFrame& fetchFrame){
  auto durationInFrames = fetchFrame.firstFrameMap.duration.value_or(DEFAULT_ZERO);
  auto numSamplesCrossFade = fetchFrame.firstFrameMap.blendFactor.value_or(DEFAULT_BLEND);

  RingBufferError error = validateCrossFadeParameters(durationInFrames, numSamplesCrossFade);
  if (error != RingBufferError::OK) {
      return error;
  }

  auto [sourceOffset1, sourceOffset2] = computeSourceOffsets(fetchFrame);

  fetchFrame.firstFrameMap.firstFrame.offset = sourceOffset1;
  fetchFrame.firstFrameMap.secondFrame.offset = sourceOffset2;

  applyCrossFadeMixing(fetchFrame);
  fetchRemainingSamples(fetchFrame);

  return RingBufferError::OK;
}

RingBufferError RingBuffer::validateCrossFadeParameters(SampleTime durationInFrames, int numSamplesCrossFade) {
    if (numSamplesCrossFade > static_cast<int>(durationInFrames)) {
        durationInFrames = static_cast<uint32_t>(numSamplesCrossFade);
    }
    if (durationInFrames == 0) {
        return RingBufferError::INVALID_FRAME_COUNT;
    }
    return RingBufferError::OK;
}

std::pair<int32_t, int32_t> RingBuffer::computeSourceOffsets(FetchFrame fetchFrame){
  SampleRange firstOffset =  fetchFrame.firstFrameMap.firstFrame.offset.value_or(DEFAULT_OFFSET);
  SampleRange numSamplesCrossFade = fetchFrame.firstFrameMap.blendFactor.value_or(DEFAULT_BLEND);
  SampleRange secondOffset = fetchFrame.firstFrameMap.secondFrame.offset.value_or(DEFAULT_OFFSET) - numSamplesCrossFade;

  auto durationInFrames = static_cast<SampleTime>(fetchFrame.firstFrameMap.duration.value_or(DEFAULT_ZERO));

  SampleRange sourceOffset1 = computeBufferOffset(firstOffset, durationInFrames);
  SampleRange sourceOffset2 = computeBufferOffset(secondOffset, durationInFrames);

  return {sourceOffset1, sourceOffset2};
}

void RingBuffer::applyCrossFadeMixing(FetchFrame fetchFrame){
  auto audioBuffer = fetchFrame.firstBuffer;
  SampleRange sourceOffset1 = fetchFrame.firstFrameMap.firstFrame.offset.value_or(DEFAULT_OFFSET);
  SampleRange sourceOffset2 = fetchFrame.firstFrameMap.secondFrame.offset.value_or(DEFAULT_OFFSET);
  auto sourceChannel = fetchFrame.firstFrameMap.firstFrame.index;
  auto destinationChannel = fetchFrame.firstFrameMap.secondFrame.index;
  SampleRange numSamplesCrossFade = fetchFrame.firstFrameMap.blendFactor.value_or(DEFAULT_BLEND);
  float factor = 1.0f / static_cast<float>(numSamplesCrossFade);

  for (SampleRange i = 0; i < numSamplesCrossFade; i++) {
      auto bufferSize = internalBuffer.getNumSamples();

      auto firstIndex = ((sourceOffset1 + i) % bufferSize + bufferSize) % bufferSize;
      auto earlierSample = internalBuffer.getSample(sourceChannel, firstIndex);

      auto internalRingBufferSize = static_cast<SampleRange>(ringBufferSize);
      auto secondIndex = (sourceOffset2 - (numSamplesCrossFade - i) + internalRingBufferSize) % internalRingBufferSize;
      auto laterSample = internalBuffer.getSample(sourceChannel, secondIndex);

      auto crossfadeWeight = factor * i;
      auto mixedSample = (earlierSample * (1.0 - crossfadeWeight)) + (laterSample * crossfadeWeight);
      audioBuffer->setSample(destinationChannel, i, mixedSample);
  }
}

void RingBuffer::fetchRemainingSamples(FetchFrame& fetchFrame){
  auto fetchOffset = static_cast<uint64_t>(fetchFrame.firstFrameMap.secondFrame.offset.value_or(DEFAULT_OFFSET));
  auto duration = fetchFrame.firstFrameMap.duration.value_or(DEFAULT_ZERO);
  auto numSamplesCrossFade = fetchFrame.firstFrameMap.blendFactor.value_or(DEFAULT_BLEND);

  auto remainingSamples = duration - static_cast<uint64_t>(numSamplesCrossFade);

  if (fetchOffset + remainingSamples <= static_cast<uint64_t>(ringBufferSize)) {
    
    fetchFrame.firstFrameMap.firstFrame.offset = fetchOffset;
    fetchFrame.firstFrameMap.secondFrame.offset = numSamplesCrossFade;
    fetchFrame.firstFrameMap.duration = remainingSamples;
    copyBufferSingleChannel(fetchFrame);

  } else {
    auto samplesToEnd = ringBufferSize - fetchOffset;
    fetchFrame.firstFrameMap.firstFrame.offset = fetchOffset;
    fetchFrame.firstFrameMap.secondFrame.offset = numSamplesCrossFade;
    fetchFrame.firstFrameMap.duration = samplesToEnd;

    copyBufferSingleChannel(fetchFrame);

    auto offset = static_cast<SampleRange>(samplesToEnd);
    fetchFrame.firstFrameMap.firstFrame.offset = DEFAULT_OFFSET;
    fetchFrame.firstFrameMap.secondFrame.offset = offset + numSamplesCrossFade;
    fetchFrame.firstFrameMap.duration = remainingSamples - samplesToEnd;
    copyBufferSingleChannel(fetchFrame);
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

float RingBuffer::getMaxAmplitude(int channel, int delay, SampleTime numSamples, SampleTime bufferSize) {
  if (numSamples == 0) {
      DBG("Error: numSamples cannot be zero. Returning default value.");
      return 0.0f;
  }
  float maxSample = 0;
  int32_t sourceOffset = computeBufferOffset(delay, bufferSize);

  if(internalBuffer.getNumSamples() == 0) {
    DBG("Error: internalBuffer has zero samples! Preventing modulo crash.");
    return 0.0f;
  }

  auto blockSize = static_cast<int>(numSamples);
  for(int i = 0; i < blockSize; i++) {
    int off = (sourceOffset + i) % internalBuffer.getNumSamples();
    float sample = internalBuffer.getSample(channel, off);

    if(sample > maxSample) {
      maxSample = sample;
    }
  }

  return maxSample;
}
float RingBuffer::getAverageAmplitude(int channel, int delay, SampleTime numSamples, SampleTime bufferSize) {
  if (numSamples == 0) {
      DBG("Error: numSamples cannot be zero. Returning default value.");
      return 0.0f;
  }

  float promSample = 0;
  int32_t sourceOffset = computeBufferOffset(delay, bufferSize);
  if(internalBuffer.getNumSamples() == 0) {
    DBG("Error: internalBuffer has zero samples! Preventing modulo crash.");
    return 0.0f;
  }

  auto blockSize = static_cast<int>(numSamples);
  for(int i = 0; i < blockSize; i++) {
    int offset = (sourceOffset + i) % internalBuffer.getNumSamples();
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
