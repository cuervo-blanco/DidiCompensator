#pragma once

#include "DelayProcessor.h"
#include "Utilities/Interpolation.h"
#include "Utilities/FrameConfig.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_core/juce_core.h>
#include <atomic>
#include <vector>

namespace audio_plugin {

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
  RingBuffer();
  ~RingBuffer() override;

  inline static constexpr uint32_t GENERAL_RING_TIME_BOUNDS_QUEUE_SIZE = 32;
  inline static constexpr uint32_t GENERAL_RING_TIME_BOUNDS_QUEUE_MASK = GENERAL_RING_TIME_BOUNDS_QUEUE_SIZE - 1;
  inline static constexpr uint32_t RING_BUFFER_SIZE = 65536;

  static constexpr SampleRange DEFAULT_OFFSET = 0;
  static constexpr SampleTime DEFAULT_ZERO = 0;
  static constexpr SampleTime DEFAULT_BLEND = 16;

  void allocateBuffer(int numChannels, uint32_t capacityFrames);
  void deallocateBuffer();

  RingBufferError storeAudioData(juce::AudioBuffer<float>* audioBuffer, SampleTime sizeOfBufferInFrames, int writeOffset);
  RingBufferError fetchSingleChannelAudioData(FetchFrame& fetchFrame);
  RingBufferError fetchCrossFade(FetchFrame& fetchFrame);
  RingBufferError fetchLargerBuffer(FetchFrame& fetchFrame, SampleTime fetchSize);

  SampleRange computeBufferOffset(SampleRange delaySamples, SampleTime frameCount);
  float getMaxAmplitude(int channel, int delay, SampleTime numSamples, SampleTime bufferSize);
  float getAverageAmplitude(int channel, int delay, SampleTime numSamples, SampleTime bufferSize);

  private:
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RingBuffer)

  SampleTime computeStartWrite(SampleTime durationInFrames, int writeOffset);
  SampleTime adjustWriteBounds(SampleTime& startWrite, SampleTime durationInFrames);
  SampleTime computeWriteOffset(SampleTime& startWrite);

  void handleSingleWrite(WriteFrame writeFrame);
  void handleSplitWrite(WriteFrame& writeFrame);
  void writeAudioData(WriteBounds writeBounds, juce::AudioBuffer<float>* audioBuffer);
  SampleRange wrappedOffset(SampleRange framePosition);
  RingBufferError validateCrossFadeParameters(SampleTime durationInFrames, int numSamplesCrossFade);
  std::pair<int32_t, int32_t> computeSourceOffsets(FetchFrame fetchFrame);

  void applyCrossFadeMixing(const FetchFrame fetchFrame);
  void fetchRemainingSamples(FetchFrame& fetchFrame);

  SampleTime getStartTime() const;
  SampleTime getEndTime() const;
  void updateTimeBounds(SampleTime startTime, SampleTime endTime);

  void storeBufferMultiChannel(const WriteFrame& writeFrame);
  void copyBufferSingleChannel(const FetchFrame& fetchFrame);

  int channelCount;
  juce::AudioBuffer<float> internalBuffer;
  SampleTime ringBufferSize; // Must be a power of 2
  SampleTime writeStartFrame;

  TimeBounds timeBoundsQueue[GENERAL_RING_TIME_BOUNDS_QUEUE_SIZE];
  std::atomic<uint32_t> timeBoundsQueuePtr;

  inline bool atomicCompareAndSwap(uint32_t oldValue, uint32_t newValue, std::atomic<uint32_t>* targetValue);
  inline uint32_t nextPowerOfTwo(uint32_t x);
  inline uint32_t log2Ceil(uint32_t x);
  inline uint32_t countLeadingZeroBits(uint32_t value);

  Interpolation interpolationProcessor;
};
} // namespace audio_plugin
