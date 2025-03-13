#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

namespace audio_plugin {

  using SampleTime = uint64_t;
  using SampleRange = int64_t;

  struct SampleFrame {
    int index;
    std::optional<SampleRange> offset;
  };

  struct FetchFrameMap {
    SampleFrame firstFrame;
    SampleFrame secondFrame;
    std::optional<SampleTime> duration;
    std::optional<SampleRange> blendFactor;
  };

  struct FetchFrame {
    FetchFrameMap firstFrameMap;
    std::optional<FetchFrameMap> secondFrameMap;
    juce::AudioBuffer<float>* firstBuffer;
    juce::AudioBuffer<float>* secondBuffer;
  };

  struct TimeBounds {
    volatile SampleTime startTime;
    volatile SampleTime endTime;
    volatile SampleTime writeCounter;
  };

  struct WriteBounds {
    volatile SampleTime startWrite;
    volatile SampleTime writeOffset;
    volatile SampleTime duration;

    WriteBounds(SampleTime start, SampleTime offset, SampleTime writeDuration)
      : startWrite(start), writeOffset(offset), duration(writeDuration) {}
  };

  struct WriteFrame {
    WriteBounds writeBounds;
    const juce::AudioBuffer<float>* firstBuffer;
    juce::AudioBuffer<float>* secondBuffer;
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

  SampleFrame createSampleFrame(const int index, const std::optional<SampleRange> offset = std::nullopt);
  FetchFrameMap createFetchMap(const SampleFrame firstFrame, 
      const SampleFrame secondFrame,
      const std::optional<SampleTime> duration = std::nullopt,
      const std::optional<SampleRange> blendFactor = std::nullopt);
  FetchFrame createFetchFrame(const FetchFrameMap& map1,
      const std::optional<FetchFrameMap> map2 = std::nullopt,
      juce::AudioBuffer<float>* firstBuffer = nullptr,
      juce::AudioBuffer<float>* secondBuffer = nullptr);
  WriteFrame createWriteFrame(const WriteBounds writeBounds,
      juce::AudioBuffer<float>* firstBuffer = nullptr,
      juce::AudioBuffer<float>* secondBuffer = nullptr);

} // namespace audio_plugin
