#pragma once

#include "DelayProcessor.h"
#include "Utilities/Interpolation.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_core/juce_core.h>
#include <atomic>
#include <vector>


enum class RingBufferError {
    OK = 0,                     
    INVALID_FRAME_COUNT,
    CROSSFADE_TOO_LARGE,
    BUFFER_UNDERFLOW, 
    BUFFER_OVERFLOW,
    CHANNEL_OUT_OF_RANGE,
    UNINITIALIZED_BUFFER
};

class RingBuffer : public juce::Component {
  public:
  inline static constexpr uint32_t GENERAL_RING_TIME_BOUNDS_QUEUE_SIZE = 32;
  inline static constexpr uint32_t GENERAL_RING_TIME_BOUNDS_QUEUE_MASK = GENERAL_RING_TIME_BOUNDS_QUEUE_SIZE - 1;
  inline static constexpr uint32_t RING_BUFFER_SIZE = 65536;

  using SampleTime = uint64_t;

  RingBuffer();
  ~RingBuffer() override;

  void allocateBuffer(int numChannels, uint32_t capacityFrames);
  void deallocateBuffer();

  RingBufferError storeAudioData(const juce::AudioBuffer<float>* audioBuffer, SampleTime durationInSamples, int writeOffset);
  // Copy numberOfFrames of data into the ring buffer at the specified sample time.
  // The sample time should normally increase sequentially, though gaps
  // are filled with zeroes. A sufficiently large gap effectively empties
  // the buffer before storing the new data.

  // If frameNumber is less than the previous frame number, the behavior is undefined.
  // Return false for failure (buffer not large enough).

  RingBufferError fetchAudioData(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples);
  RingBufferError fetchAudioData(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel);

  RingBufferError fetchLargerBuffer(juce::AudioBuffer<float>* audioBuffer, uint32_t bufferSize, uint32_t numSamplesToCopy, int delaySamples, int sourceChannel, int destinationChannel);
  RingBufferError fetchWithGain(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel, float gainLevel);

  RingBufferError fetchCrossFade(juce::AudioBuffer<float>* audioBuffer, SampleTime durationInFrames,
                                             int delaySamples1, int delaySamples2, 
                                             int sourceChannel, int destinationChannel, 
                                             int numSamplesCrossFade);
  RingBufferError fetchCrossFadeAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, float amp1, float amp2, int sourceChannel, int destinationChannel, int numSamplesCrossFade);

  RingBufferError fetchInterpolated(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, int sourceChannel, int destinationChannel, int numSamplesInterp);

  RingBufferError fetchAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples);
  RingBufferError fetchAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel);
  RingBufferError fetchAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples, int sourceChannel, int destinationChannel, float gainLevel);

  RingBufferError fetchInterpolatedAdditive(juce::AudioBuffer<float>* audioBuffer, uint32_t frameCount, int delaySamples1, int delaySamples2, int sourceChannel, int destinationChannel, int numSamplesInterp);

  float getMaxAmplitude(int channel, int delaySamples, int numSamples, int bufferSize);
  float getAverageAmplitude(int channel, int delaySamples, int numSamples, int bufferSize);
  int32_t computeBufferOffset(int delaySamples, int frameCount);

  private:
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RingBuffer)

  struct TimeBounds {
    volatile SampleTime startTime;
    volatile SampleTime endTime;
    volatile SampleTime writeCounter;
  };

  struct WriteBounds {
    volatile SampleTime startWrite;
    volatile SampleTime writeOffset;
    volatile SampleTime durationInFrames;

    WriteBounds(SampleTime start, SampleTime offset, SampleTime duration)
        : startWrite(start), writeOffset(offset), durationInFrames(duration) {}
  };

  SampleTime computeStartWrite(SampleTime durationInFrames, int writeOffset);
  SampleTime adjustWriteBounds(SampleTime& startWrite, SampleTime durationInFrames);
  SampleTime computeWriteOffset(SampleTime startWrite);

  void writeAudioData(WriteBounds writeBounds, const juce::AudioBuffer<float>* audioBuffer);
  int32_t wrappedOffset(int64_t framePosition);
  RingBufferError validateCrossFadeParameters(SampleTime durationInFrames, int numSamplesCrossFade);
  std::pair<int32_t, int32_t> computeSourceOffsets(int delayInSample1, int delayInSample2, SampleTime durationInFrames, int numSamplesCrossFade);

  void applyCrossFadeMixing(juce::AudioBuffer<float>* audioBuffer,
                                      int32_t sourceOffset1, int32_t sourceOffset2, 
                                      int sourceChannel, int destinationChannel, 
                                      int numSamplesCrossFade);
  void fetchRemainingSamples(juce::AudioBuffer<float>* audioBuffer,
                                       int32_t sourceOffset2, uint32_t frameCount, 
                                       int numSamplesCrossFade, int sourceChannel, 
                                       int destinationChannel);
  SampleTime getStartTime() const;
  SampleTime getEndTime() const;
  void updateTimeBounds(SampleTime startTime, SampleTime endTime);

  int channelCount;
  uint32_t ringBufferSize; // Must be a power of 2

  juce::AudioBuffer<float> internalBuffer;
  int writeStartFrame;

  TimeBounds timeBoundsQueue[GENERAL_RING_TIME_BOUNDS_QUEUE_SIZE];
  std::atomic<uint32_t> timeBoundsQueuePtr;


  inline bool atomicCompareAndSwap(uint32_t oldValue, uint32_t newValue, std::atomic<uint32_t>* targetValue);

  inline uint32_t nextPowerOfTwo(uint32_t x);
  inline uint32_t log2Ceil(uint32_t x);
  inline uint32_t countLeadingZeroBits(uint32_t value);

  Interpolation interpolationProcessor;
};
