#include "DidiCompensate/RingBuffer.h"
#include "DidiCompensate/Utilities/PeakFinder.h"
#include "DidiCompensate/Utilities/Interpolation.h"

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
  ringBufferSize = capacityFrames;
  interpolationProcessor.initialize(numChannels);

  for(uint32_t i = 0; i < GENERAL_RING_TIME_BOUNDS_QUEUE_SIZE; ++i) {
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

inline void StoreABL(int destinationOffset, const juce::AudioBuffer<float>* audioBuffer, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer) {
  int nchannels = std::min(audioBuffer->getNumChannels(), JBuffer->getNumChannels());

  while(--nchannels >= 0) {
    if(srcOffset > audioBuffer->getNumSamples())
      continue;

    JBuffer->copyFrom(nchannels, destinationOffset, *audioBuffer, nchannels, srcOffset, std::min(nbytes, audioBuffer->getNumSamples() - srcOffset));
  }
}

RingBufferError RingBuffer::storeAudioData(const juce::AudioBuffer<float>* audioBuffer, 
    SampleTime durationInFrames, int writeOffset) {

    if (durationInFrames == 0){
      return RingBufferError::OK;
    } 
    if (durationInFrames > ringBufferSize){
      return RingBufferError::BUFFER_OVERFLOW;
    } 

    SampleTime startWrite = computeStartWrite(durationInFrames, writeOffset);
    SampleTime endWrite = adjustWriteBounds(startWrite, durationInFrames);

    SampleTime destinationWriteOffset = computeWriteOffset(startWrite);
    WriteBounds writeBounds = {
      startWrite, 
      destinationWriteOffset, 
      durationInFrames
    };
    writeAudioData(writeBounds, audioBuffer);

    updateTimeBounds(getStartTime(), endWrite);
    return RingBufferError::OK;
}

RingBuffer::SampleTime RingBuffer::computeStartWrite(SampleTime durationInFrames, int writeOffset) {
    SampleTime startWrite = (timeBoundsQueuePtr.load() * durationInFrames);
    SampleTime wrappedOffset;
    if (writeOffset < 0) {
        wrappedOffset = ringBufferSize - static_cast<SampleTime>(-writeOffset);
    } else {
        wrappedOffset = static_cast<SampleTime>(writeOffset);
    }
    return (startWrite + wrappedOffset) % ringBufferSize;
}

RingBuffer::SampleTime RingBuffer::adjustWriteBounds(SampleTime& startWrite, SampleTime durationInFrames) {
    SampleTime endWrite = startWrite + durationInFrames;

    if (startWrite < getEndTime()) {
        updateTimeBounds(startWrite, startWrite);
    } else if (endWrite - getStartTime() > ringBufferSize) {
        startWrite = startWrite % ringBufferSize;
        endWrite = startWrite + durationInFrames;
    }
    return endWrite;
}

RingBuffer::SampleTime RingBuffer::computeWriteOffset(SampleTime startWrite) {
    return (ringBufferSize - startWrite) % ringBufferSize;
}

void RingBuffer::writeAudioData(WriteBounds writeBounds, const juce::AudioBuffer<float>* audioBuffer) {
  auto startWrite = writeBounds.startWrite;
  auto durationInFrames = writeBounds.durationInFrames;
  auto writeOffset = writeBounds.writeOffset;

  if ((startWrite + durationInFrames) <= ringBufferSize) {
      StoreABL(static_cast<int>(startWrite), audioBuffer, 0, static_cast<int>(durationInFrames), &internalBuffer);
      writeStartFrame = static_cast<int>(startWrite);
  } else {
      StoreABL(static_cast<int>(ringBufferSize) - static_cast<int>(writeOffset), audioBuffer, 0, static_cast<int>(writeOffset), &internalBuffer);
      StoreABL(0, audioBuffer, static_cast<int>(writeOffset), static_cast<int>(durationInFrames) - static_cast<int>(writeOffset), &internalBuffer);
      writeStartFrame = static_cast<int>(ringBufferSize) - static_cast<int>(writeOffset);
  }
}

inline void FetchABL(juce::AudioBuffer<float>* audioBuffer, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer) {
  int nchannels = std::min(audioBuffer->getNumChannels(), JBuffer->getNumChannels());

  while(--nchannels >= 0) {
    if(destOffset > JBuffer->getNumSamples())
      continue;
    audioBuffer->copyFrom(nchannels, destOffset, *JBuffer, nchannels, srcOffset, std::min(nbytes, audioBuffer->getNumSamples()));
  }
}

inline void FetchABLAdd(juce::AudioBuffer<float>* audioBuffer, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer) {
  int nchannels = std::min(audioBuffer->getNumChannels(), JBuffer->getNumChannels());

  while(--nchannels >= 0) {
    if(destOffset > JBuffer->getNumSamples()) {
      continue;
    }
    audioBuffer->addFrom(nchannels, destOffset, *JBuffer, nchannels, srcOffset, std::min(nbytes, audioBuffer->getNumSamples()));
  }
}

inline void FetchABL(juce::AudioBuffer<float>* audioBuffer, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer, int sourceChannel, int destinationChannel) {
  if(destOffset < JBuffer->getNumSamples()) {
    audioBuffer->copyFrom(destinationChannel, destOffset, *JBuffer, sourceChannel, srcOffset, std::min(nbytes, audioBuffer->getNumSamples()));
  }
}

inline void FetchABLAdd(juce::AudioBuffer<float>* audioBuffer, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer, int sourceChannel, int destinationChannel) {
  if(destOffset < JBuffer->getNumSamples()) {
    audioBuffer->addFrom(destinationChannel, destOffset, *JBuffer, sourceChannel, srcOffset, std::min(nbytes, audioBuffer->getNumSamples()));
  }
}

inline void sumarBuffer(juce::AudioBuffer<float>* dest,
                        int destChannel,
                        int destStartSample,
                        const juce::AudioBuffer<float>* source,
                        int sourceChannel,
                        int sourceStartSample,
                        int numSamples,
                        float gainLevel) {
  jassert(juce::isPositiveAndBelow(destChannel, dest->getNumChannels()));
  jassert(destStartSample >= 0 && numSamples >= 0 && destStartSample + numSamples <= dest->getNumSamples());
  jassert(juce::isPositiveAndBelow(sourceChannel, source->getNumChannels()));
  jassert(sourceStartSample >= 0 && sourceStartSample + numSamples <= source->getNumSamples());

  if(std::fabs(gainLevel - 0.0f) < PeakFinder::EPS && numSamples > 0) {
    auto* d = dest->getWritePointer(destChannel, destStartSample);
    auto* s = source->getReadPointer(sourceChannel, sourceStartSample);
    if(std::fabs(gainLevel - 1.0f) < PeakFinder::EPS) {
      juce::FloatVectorOperations::addWithMultiply(d, s, gainLevel, numSamples);
    } else {
      juce::FloatVectorOperations::add(d, s, numSamples);
    }
  }
}

inline void FetchABL(juce::AudioBuffer<float>* audioBuffer, int destOffset, int srcOffset, int nbytes, juce::AudioBuffer<float>* JBuffer, int sourceChannel, int destinationChannel, float gainLevel) {
  if(destOffset < JBuffer->getNumSamples()) {
    sumarBuffer(audioBuffer, destinationChannel, destOffset, JBuffer, sourceChannel, srcOffset, std::min(nbytes, audioBuffer->getNumSamples()), gainLevel);
  }
}

RingBufferError RingBuffer::fetchAudioData(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples) {
  if(ringBufferSize == 0) {
    DBG("Error: ringBufferSize is 0! Preventing modulo crash.");
    return RingBufferError::BUFFER_UNDERFLOW;
  }

  int64_t timeBounds = timeBoundsQueuePtr.load();
  int64_t computedOffset = (timeBounds - 1) * static_cast<int64_t>(frameCount) - delaySamples;
  int startRead = (computedOffset % static_cast<int>(ringBufferSize) + static_cast<int>(ringBufferSize)) % static_cast<int>(ringBufferSize);

  if(frameCount == 0) {
    return RingBufferError::OK;
  }

  int32_t sourceOffset = (static_cast<int32_t>(ringBufferSize) + startRead) % static_cast<int32_t>(ringBufferSize);
  if(sourceOffset < 0 || sourceOffset >= static_cast<int>(ringBufferSize)) {
    DBG("Error: Computed sourceOffset is out of range: " << sourceOffset);
    return RingBufferError::CHANNEL_OUT_OF_RANGE;
  }

  if((static_cast<uint32_t>(sourceOffset) + frameCount) <= static_cast<uint32_t>(ringBufferSize)) {
    FetchABL(audioBuffer, 0, static_cast<int>(sourceOffset), static_cast<int>(frameCount), &internalBuffer);
  } else {
    int firstChunk = static_cast<int>(ringBufferSize) - sourceOffset;
    uint32_t secondChunk = frameCount > static_cast<uint32_t>(firstChunk) ? frameCount - static_cast<uint32_t>(firstChunk) : 0;

    FetchABL(audioBuffer, 0, static_cast<int>(sourceOffset), firstChunk, &internalBuffer);
    FetchABL(audioBuffer, firstChunk, 0, static_cast<int>(secondChunk), &internalBuffer);
  }
  return RingBufferError::OK;
}

RingBufferError RingBuffer::fetchAudioData(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel) {
  int startRead = (static_cast<int>(((timeBoundsQueuePtr.load() - 1)) * frameCount) - delaySamples) % static_cast<int>(ringBufferSize);

  if(frameCount == 0)
    return RingBufferError::OK;

  int32_t sourceOffset = (static_cast<int32_t>(ringBufferSize) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(ringBufferSize);

  if((sourceOffset + static_cast<int32_t>(frameCount)) <= static_cast<int32_t>(ringBufferSize)) {
    FetchABL(audioBuffer, 0, static_cast<int>(sourceOffset), static_cast<int>(frameCount), &internalBuffer, sourceChannel, destinationChannel);
  } else {
    FetchABL(audioBuffer, 0, static_cast<int>(sourceOffset), static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), &internalBuffer, sourceChannel, destinationChannel);
    FetchABL(audioBuffer, static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), 0, static_cast<int>(frameCount) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset)), &internalBuffer, sourceChannel, destinationChannel);
  }

  return RingBufferError::OK;
}

RingBufferError RingBuffer::fetchLargerBuffer(juce::AudioBuffer<float>* audioBuffer, uint32_t bufferSize, uint32_t numSamplesToCopy, int delaySamples, int sourceChannel, int destinationChannel) {
  int startRead = ((static_cast<int>(timeBoundsQueuePtr.load() - 1) * static_cast<int>(bufferSize)) - delaySamples) % static_cast<int>(ringBufferSize);

  if(bufferSize == 0)
    return RingBufferError::OK;

  int32_t sourceOffset = (static_cast<int32_t>(ringBufferSize) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(ringBufferSize);

  if((sourceOffset + static_cast<int32_t>(numSamplesToCopy)) <= static_cast<int32_t>(ringBufferSize)) {
    FetchABL(audioBuffer, 0, static_cast<int>(sourceOffset), static_cast<int>(numSamplesToCopy), &internalBuffer, sourceChannel, destinationChannel);
  } else {
    FetchABL(audioBuffer, 0, static_cast<int>(sourceOffset), static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), &internalBuffer, sourceChannel, destinationChannel);
    FetchABL(audioBuffer, static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), 0, static_cast<int>(numSamplesToCopy) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset)), &internalBuffer, sourceChannel, destinationChannel);
  }

  return RingBufferError::OK;
}

RingBufferError RingBuffer::fetchWithGain(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel, float gainLevel) {
  int startRead = ((static_cast<int>(timeBoundsQueuePtr.load() - 1) * static_cast<int>(frameCount)) - delaySamples) % static_cast<int>(ringBufferSize);
  if(frameCount == 0)
    return RingBufferError::OK;
  int32_t sourceOffset = (static_cast<int32_t>(ringBufferSize) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(ringBufferSize);
  if((sourceOffset + static_cast<int32_t>(frameCount)) <= static_cast<int32_t>(ringBufferSize)) {
    FetchABL(audioBuffer, 0, static_cast<int>(sourceOffset), static_cast<int>(frameCount), &internalBuffer, sourceChannel, destinationChannel, gainLevel);
  } else {
    FetchABL(audioBuffer, 0, static_cast<int>(sourceOffset), static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), &internalBuffer, sourceChannel, destinationChannel, gainLevel);
    FetchABL(audioBuffer, static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), 0, static_cast<int>(frameCount) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset)), &internalBuffer, sourceChannel, destinationChannel, gainLevel);
  }
  return RingBufferError::OK;
}

int32_t RingBuffer::computeBufferOffset(int delayInSamples, int blockSize) {
  if(ringBufferSize == 0) {
    DBG("Error: ringBufferSize is 0! Preventing modulo crash.");
    return 0;
  }
  auto previousBlockIndex = (timeBoundsQueuePtr.load() - 1);
  auto framesPerBlock = static_cast<int64_t>(blockSize);
  int64_t framePosition = (previousBlockIndex * framesPerBlock) - delayInSamples;

  if(ringBufferSize > 0) {
    return wrappedOffset(framePosition);
  } else {
    DBG("Error: ringBufferSize is zero, cannot compute startRead.");
    return 0;
  }
}

int32_t RingBuffer::wrappedOffset(int64_t framePosition){
  auto wrapLimit = static_cast<int64_t>(ringBufferSize);
  auto startRead = (framePosition % wrapLimit + wrapLimit) % wrapLimit;
  auto offset = static_cast<int32_t>((wrapLimit + startRead) % wrapLimit);
  return offset;
}

RingBufferError RingBuffer::fetchCrossFade(juce::AudioBuffer<float>* audioBuffer, SampleTime durationInFrames,
                                             int delaySamples1, int delaySamples2, 
                                             int sourceChannel, int destinationChannel, 
                                             int numSamplesCrossFade) {
    RingBufferError error = validateCrossFadeParameters(durationInFrames, numSamplesCrossFade);
    if (error != RingBufferError::OK) {
        return error;
    }
    auto [sourceOffset1, sourceOffset2] = computeSourceOffsets(delaySamples1, delaySamples2, durationInFrames, numSamplesCrossFade);

    applyCrossFadeMixing(audioBuffer, sourceOffset1, sourceOffset2, sourceChannel, destinationChannel, numSamplesCrossFade);
    fetchRemainingSamples(audioBuffer, sourceOffset2, durationInFrames, numSamplesCrossFade, sourceChannel, destinationChannel);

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

std::pair<int32_t, int32_t> RingBuffer::computeSourceOffsets(int delayInSample1, int delayInSample2, 
                                                             SampleTime durationInFrames, int numSamplesCrossFade) {
    int32_t sourceOffset1 = computeBufferOffset(delayInSample1, static_cast<int>(durationInFrames));
    int32_t sourceOffset2 = computeBufferOffset(delayInSample2 - numSamplesCrossFade, static_cast<int>(durationInFrames));
    return {sourceOffset1, sourceOffset2};
}

void RingBuffer::applyCrossFadeMixing(juce::AudioBuffer<float>* audioBuffer, 
                                      int32_t sourceOffset1, int32_t sourceOffset2, 
                                      int sourceChannel, int destinationChannel, 
                                      int numSamplesCrossFade) {
  float factor = 1.0f / static_cast<float>(numSamplesCrossFade);

  for (int i = 0; i < numSamplesCrossFade; i++) {
      int firstIndex = (sourceOffset1 + i) % internalBuffer.getNumSamples();
      float earlierSample = internalBuffer.getSample(sourceChannel, firstIndex);

      int secondIndex = sourceOffset2 - (numSamplesCrossFade - i);
      if (secondIndex < 0) {
          secondIndex += static_cast<int>(ringBufferSize);
      }
      float laterSample = internalBuffer.getSample(sourceChannel, secondIndex);

      float crossfadeWeight = factor * i;
      float mixedSample = (earlierSample * (1 - crossfadeWeight)) + (laterSample * crossfadeWeight);
      audioBuffer->setSample(destinationChannel, i, mixedSample);
  }
}

void RingBuffer::fetchRemainingSamples(juce::AudioBuffer<float>* audioBuffer, 
                                       int32_t sourceOffset2, uint32_t frameCount, 
                                       int numSamplesCrossFade, int sourceChannel, 
                                       int destinationChannel) {
    int remainingSamples = static_cast<int>(frameCount) - numSamplesCrossFade;

    if (sourceOffset2 + remainingSamples <= static_cast<int32_t>(ringBufferSize)) {
        FetchABL(audioBuffer, numSamplesCrossFade, sourceOffset2, remainingSamples, &internalBuffer, sourceChannel, destinationChannel);
    } else {
        int samplesToEnd = static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2);
        FetchABL(audioBuffer, numSamplesCrossFade, sourceOffset2, samplesToEnd, &internalBuffer, sourceChannel, destinationChannel);
        FetchABL(audioBuffer, samplesToEnd + numSamplesCrossFade, 0, remainingSamples - samplesToEnd, &internalBuffer, sourceChannel, destinationChannel);
    }
}


RingBufferError RingBuffer::fetchCrossFadeAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, float amp1, float amp2, int sourceChannel, int destinationChannel, int numSamplesCrossFade) {
  if(numSamplesCrossFade > static_cast<int>(frameCount)) {
    frameCount = static_cast<uint32_t>(numSamplesCrossFade);
  }
  if(frameCount == 0)
    return RingBufferError::OK;

  int32_t sourceOffset1 = computeBufferOffset(delaySamples1, static_cast<int>(frameCount));
  int32_t sourceOffset2 = computeBufferOffset(delaySamples2 - numSamplesCrossFade, static_cast<int>(frameCount));

  float fact = 1.0f / float(numSamplesCrossFade);

  for(int i = 0; i < numSamplesCrossFade; i++) {
    int off1 = (sourceOffset1 + i) % internalBuffer.getNumSamples();
    float sample1 = internalBuffer.getSample(sourceChannel, off1) * amp1;
    int off = sourceOffset2 - (numSamplesCrossFade - i);
    if(off < 0) {
      off = static_cast<int>(ringBufferSize) + off;
    }
    float sample2 = internalBuffer.getSample(sourceChannel, off) * amp2;
    float sample = (sample1 * (1 - (fact * i))) + (sample2 * (fact * i));
    audioBuffer->setSample(destinationChannel, i, sample + audioBuffer->getSample(destinationChannel, i));
  }

  if((sourceOffset2 + (static_cast<int>(frameCount) - numSamplesCrossFade)) <= static_cast<int>(ringBufferSize)) {
    FetchABL(audioBuffer, numSamplesCrossFade, static_cast<int>(sourceOffset2), static_cast<int>(frameCount) - static_cast<int>(numSamplesCrossFade), &internalBuffer, sourceChannel, destinationChannel, amp2);
  } else {
    FetchABL(audioBuffer, numSamplesCrossFade, static_cast<int>(sourceOffset2), static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2), &internalBuffer, sourceChannel, destinationChannel, amp2);
    FetchABL(audioBuffer, static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2) + numSamplesCrossFade, 0, (static_cast<int>(frameCount) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2))) - numSamplesCrossFade, &internalBuffer, sourceChannel, destinationChannel, amp2);
  }

  return RingBufferError::OK;
}

RingBufferError RingBuffer::fetchInterpolated(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, int sourceChannel, int destinationChannel, int numSamplesInterp) {
  assert(static_cast<uint32_t>(numSamplesInterp) <= frameCount);

  if(frameCount == 0)
    return RingBufferError::OK;

  int32_t sourceOffset1 = computeBufferOffset(delaySamples1, static_cast<int>(frameCount));
  int32_t sourceOffset11 = computeBufferOffset(delaySamples1 + 1, static_cast<int>(frameCount));
  int32_t sourceOffset2 = computeBufferOffset(delaySamples2 - numSamplesInterp, static_cast<int>(frameCount));
  int32_t sourceOffset21 = computeBufferOffset(delaySamples2 - numSamplesInterp + 1, static_cast<int>(frameCount));

  //Interpolation Samples
  auto y1 = internalBuffer.getSample(sourceChannel, static_cast<int>(sourceOffset1));
  auto y2 = internalBuffer.getSample(sourceChannel, static_cast<int>(sourceOffset11));
  auto y3 = internalBuffer.getSample(sourceChannel, static_cast<int>(sourceOffset2)); //
  auto y4 = internalBuffer.getSample(sourceChannel, static_cast<int>(sourceOffset21)); //
  interpolationProcessor.interpolate(sourceChannel, y1, y2, y3, y4, numSamplesInterp - 2);

  audioBuffer->setSample(destinationChannel, 0, y1);
  audioBuffer->setSample(destinationChannel, 1, y2);

  for(int i = 0; i < numSamplesInterp - 2; i++) {
    auto yi = interpolationProcessor.computeNextValue(sourceChannel, i);
    audioBuffer->setSample(destinationChannel, i + 2, yi);
  }

  if((sourceOffset2 + (static_cast<int32_t>(frameCount) - static_cast<int32_t>(numSamplesInterp))) <= static_cast<int>(ringBufferSize)) {
    FetchABL(audioBuffer, numSamplesInterp, static_cast<int>(sourceOffset2), static_cast<int>(frameCount) - numSamplesInterp, &internalBuffer, sourceChannel, destinationChannel);
  } else {
    FetchABL(audioBuffer, numSamplesInterp, static_cast<int>(sourceOffset2), static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2), &internalBuffer, sourceChannel, destinationChannel);
    FetchABL(audioBuffer, static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2) + numSamplesInterp, 0, (static_cast<int>(frameCount) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2))) - numSamplesInterp, &internalBuffer, sourceChannel, destinationChannel);
  }

  return RingBufferError::OK;
}

RingBufferError RingBuffer::fetchAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples) {
  int startRead = ((static_cast<int32_t>(timeBoundsQueuePtr.load() - 1) * static_cast<int32_t>(frameCount)) - delaySamples) % static_cast<int>(ringBufferSize);

  if(frameCount == 0)
    return RingBufferError::OK;

  int32_t sourceOffset = (static_cast<int32_t>(ringBufferSize) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(ringBufferSize);

  if((sourceOffset + static_cast<int32_t>(frameCount)) <= static_cast<int32_t>(ringBufferSize)) {
    FetchABLAdd(audioBuffer, 0, static_cast<int>(sourceOffset), static_cast<int>(frameCount), &internalBuffer);
  } else {
    FetchABLAdd(audioBuffer, 0, static_cast<int>(sourceOffset), static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), &internalBuffer);
    FetchABLAdd(audioBuffer, static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), 0, static_cast<int>(frameCount) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset)), &internalBuffer);
  }

  return RingBufferError::OK;
}

RingBufferError RingBuffer::fetchAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel) {
  int startRead = ((static_cast<int>(timeBoundsQueuePtr.load() - 1) * static_cast<int>(frameCount)) - delaySamples) % static_cast<int>(ringBufferSize);

  if(frameCount == 0)
    return RingBufferError::OK;

  int32_t sourceOffset = (static_cast<int32_t>(ringBufferSize) + startRead) % static_cast<int32_t>(ringBufferSize);

  if((sourceOffset + static_cast<int32_t>(frameCount)) <= static_cast<int32_t>(ringBufferSize)) {
    FetchABLAdd(audioBuffer, 0, static_cast<int>(sourceOffset), static_cast<int>(frameCount), &internalBuffer, sourceChannel, destinationChannel);
  } else {
    FetchABLAdd(audioBuffer, 0, static_cast<int>(sourceOffset), static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), &internalBuffer, sourceChannel, destinationChannel);
    FetchABLAdd(audioBuffer, static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), 0, static_cast<int>(frameCount) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset)), &internalBuffer, sourceChannel, destinationChannel);
  }

  return RingBufferError::OK;
}

RingBufferError RingBuffer::fetchAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel, float gainLevel) {
  int startRead = ((static_cast<int>(timeBoundsQueuePtr.load() - 1) * static_cast<int>(frameCount)) - static_cast<int>(delaySamples)) % static_cast<int>(ringBufferSize);

  if(frameCount == 0)
    return RingBufferError::OK;

  int32_t sourceOffset = (static_cast<int32_t>(ringBufferSize) + static_cast<int32_t>(startRead)) % static_cast<int32_t>(ringBufferSize);
  if((sourceOffset + static_cast<int32_t>(frameCount)) <= static_cast<int32_t>(ringBufferSize)) {
    FetchABL(audioBuffer, 0, static_cast<int>(sourceOffset), static_cast<int>(frameCount), &internalBuffer, sourceChannel, destinationChannel, gainLevel);
  } else {
    FetchABL(audioBuffer, 0, static_cast<int>(sourceOffset), static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), &internalBuffer, sourceChannel, destinationChannel, gainLevel);
    FetchABL(audioBuffer, static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset), 0, static_cast<int>(frameCount) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset)), &internalBuffer, sourceChannel, destinationChannel, gainLevel);
  }
  return RingBufferError::OK;
}

RingBufferError RingBuffer::fetchInterpolatedAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, int sourceChannel, int destinationChannel, int numSamplesInterp) {
  if(frameCount == 0)
    return RingBufferError::OK;

  int32_t sourceOffset1 = computeBufferOffset(delaySamples1, static_cast<int>(frameCount));
  int32_t sourceOffset2 = computeBufferOffset(delaySamples2 - numSamplesInterp, static_cast<int>(frameCount));
  //Interpolation Samples
  auto y1 = internalBuffer.getSample(sourceChannel, sourceOffset1);
  auto y2 = internalBuffer.getSample(sourceChannel, sourceOffset1 + 1);
  auto y3 = internalBuffer.getSample(sourceChannel, sourceOffset2); //
  auto y4 = internalBuffer.getSample(sourceChannel, sourceOffset2 + 1); //
  interpolationProcessor.interpolate(sourceChannel, y1, y2, y3, y4, numSamplesInterp - 2);

  audioBuffer->setSample(sourceChannel, 0, y1);
  audioBuffer->setSample(sourceChannel, 1, y2);

  for(int i = 0; i < numSamplesInterp - 2; i++) {
    auto yi = interpolationProcessor.computeNextValue(sourceChannel, i);
    audioBuffer->setSample(sourceChannel, i + 2, yi);
  }
  if((sourceOffset2 + (static_cast<int32_t>(frameCount) - static_cast<int32_t>(numSamplesInterp))) <= static_cast<int32_t>(ringBufferSize)) {
    FetchABLAdd(audioBuffer, numSamplesInterp, static_cast<int>(sourceOffset2), static_cast<int>(frameCount) - static_cast<int>(numSamplesInterp), &internalBuffer, sourceChannel, destinationChannel);
  } else {
    FetchABLAdd(audioBuffer, numSamplesInterp, static_cast<int>(sourceOffset2), static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2), &internalBuffer, sourceChannel, destinationChannel);
    FetchABLAdd(audioBuffer, static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2) + static_cast<int>(numSamplesInterp), 0, (static_cast<int>(frameCount) - (static_cast<int>(ringBufferSize) - static_cast<int>(sourceOffset2))) - numSamplesInterp, &internalBuffer, sourceChannel, destinationChannel);
  }
  return RingBufferError::OK;
}

void RingBuffer::updateTimeBounds(SampleTime startTime, SampleTime endTime) {
  uint32_t nextPtr = timeBoundsQueuePtr.load() + 1;
  uint32_t index = nextPtr & GENERAL_RING_TIME_BOUNDS_QUEUE_MASK;

  timeBoundsQueue[index].startTime = startTime;
  timeBoundsQueue[index].endTime = endTime;
  timeBoundsQueue[index].writeCounter = nextPtr;
  atomicCompareAndSwap(timeBoundsQueuePtr.load(), timeBoundsQueuePtr.load() + 1, &timeBoundsQueuePtr);
}

RingBuffer::SampleTime RingBuffer::getStartTime() const {
  return timeBoundsQueue[timeBoundsQueuePtr.load() & GENERAL_RING_TIME_BOUNDS_QUEUE_MASK].startTime;
}
RingBuffer::SampleTime RingBuffer::getEndTime() const {
  return timeBoundsQueue[timeBoundsQueuePtr.load() & GENERAL_RING_TIME_BOUNDS_QUEUE_MASK].endTime;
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

float RingBuffer::getMaxAmplitude(int channel, int delay, int numSamples, int bufferSize) {
  float maxSample = 0;
  int32_t sourceOffset = computeBufferOffset(delay, bufferSize);

  if(internalBuffer.getNumSamples() == 0) {
    DBG("Error: internalBuffer has zero samples! Preventing modulo crash.");
    return 0.0f;
  }

  for(int i = 0; i < numSamples; i++) {
    int off = (sourceOffset + i) % internalBuffer.getNumSamples();
    float sample = internalBuffer.getSample(channel, off);

    if(sample > maxSample) {
      maxSample = sample;
    }
  }

  return maxSample;
}

float RingBuffer::getAverageAmplitude(int channel, int delay, int numSamples, int bufferSize) {
  float promSample = 0;
  int32_t sourceOffset = computeBufferOffset(delay, bufferSize);
  if(internalBuffer.getNumSamples() == 0) {
    DBG("Error: internalBuffer has zero samples! Preventing modulo crash.");
    return 0.0f;
  }

  for(int i = 0; i < numSamples; i++) {
    int off = (sourceOffset + i) % internalBuffer.getNumSamples();
    float sample = internalBuffer.getSample(channel, off);
    promSample = promSample + sample;
  }
  promSample = promSample / numSamples;
  return promSample;
}

