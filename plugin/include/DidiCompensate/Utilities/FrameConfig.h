#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace audio_plugin {

  using SampleTime = uint64_t;
  using SampleRange = int64_t;
  using BlockSize = uint32_t;

  struct SampleFrame {
    int channel;
    std::optional<SampleRange> offset;
  };

  struct ReadFrameMap {
    SampleFrame sourceFrame;
    SampleFrame destinationFrame;
    std::optional<SampleTime> readDuration;
    std::optional<SampleRange> blendFactor;
  };

  class ReadFrame {
    public:
    ReadFrameMap firstFrameMap;
    std::optional<ReadFrameMap> secondFrameMap;
    juce::AudioBuffer<float>* sourceBuffer;
    juce::AudioBuffer<float>* destinationBuffer;

    ReadFrame()
      : sourceBuffer(nullptr),
      destinationBuffer(nullptr){}
    private:
  };

  struct TimeBounds {
    volatile SampleTime startTime;
    volatile SampleTime endTime;
    volatile SampleTime writeCounter;
  };

  struct WriteBounds {
    volatile SampleTime writeStart;
    volatile SampleTime writeOffset;
    volatile SampleTime writeDuration;

    WriteBounds(SampleTime start, SampleTime offset, SampleTime duration)
      : writeStart(start), writeOffset(offset), writeDuration(duration) {}
    
  };

  class WriteFrame {
    public:
    WriteBounds writeBounds;
    const juce::AudioBuffer<float>* sourceBuffer;
    juce::AudioBuffer<float>* destinationBuffer;

    WriteFrame()
      : writeBounds(0,0,0),
      sourceBuffer(nullptr),
      destinationBuffer(nullptr){}
    private:
  };

  struct TimeWriteBounds {
      volatile SampleTime start;
      volatile SampleTime end;
      volatile SampleTime offset;
      volatile SampleTime counter;
      std::optional<SampleTime> duration;

      TimeWriteBounds(SampleTime startTime, SampleTime offsetValue, SampleTime durationValue = 0)
          : start(startTime), end(startTime + durationValue), offset(offsetValue), counter(0), duration(durationValue) {}
  };

  SampleFrame createSampleFrame(const int channel,
      const std::optional<SampleRange> offset = std::nullopt);

  ReadFrameMap createReadMap(const SampleFrame sourceFrame, 
      const SampleFrame destinationFrame,
      const std::optional<SampleTime> duration = std::nullopt,
      const std::optional<SampleRange> blendFactor = std::nullopt);

  ReadFrame createReadFrame(const ReadFrameMap& map1,
      const std::optional<ReadFrameMap> map2 = std::nullopt,
      juce::AudioBuffer<float>* sourceBuffer = nullptr,
      juce::AudioBuffer<float>* destinationBuffer = nullptr);

  WriteFrame createWriteFrame(const WriteBounds writeBounds,
      juce::AudioBuffer<float>* sourceBuffer = nullptr,
      juce::AudioBuffer<float>* destinationBuffer = nullptr);

} // namespace audio_plugin
