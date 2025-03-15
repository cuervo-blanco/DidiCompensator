#include "DidiCompensate/Utilities/FrameConfig.h"
#include "DidiCompensate/PluginProcessor.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <optional>

using namespace juce;


namespace audio_plugin {

SampleFrame createSampleFrame(const int channel, 
                              const std::optional<SampleRange> offset){
  return SampleFrame {
    .channel = channel,
    .offset = offset.value_or(0)
  };
}

ReadFrameMap createReadMap(const SampleFrame sourceFrame,
                            const SampleFrame destinationFrame,
                            const std::optional<SampleTime> readDuration,
                            const std::optional<SampleRange> blendFactor){
  return ReadFrameMap {
    .sourceFrame = sourceFrame,
    .destinationFrame = destinationFrame,
    .readDuration = readDuration,
    .blendFactor = blendFactor
  };
}

ReadFrame createReadFrame(const ReadFrameMap& map1,
                          const std::optional<ReadFrameMap> map2,
                          juce::AudioBuffer<float>* sourceBuffer,
                          juce::AudioBuffer<float>* destinationBuffer){
  ReadFrame readFrame;
  readFrame.firstFrameMap  = map1;
  readFrame.secondFrameMap = map2;
  readFrame.sourceBuffer = sourceBuffer;
  readFrame.destinationBuffer = destinationBuffer;

  return readFrame;
  
}

WriteFrame createWriteFrame(const WriteBounds writeBounds,
                            juce::AudioBuffer<float>* sourceBuffer,
                            juce::AudioBuffer<float>* destinationBuffer) { 
  WriteFrame writeFrame;
  writeFrame.writeBounds = writeBounds;
  writeFrame.sourceBuffer = sourceBuffer;
  writeFrame.destinationBuffer = destinationBuffer;

  return writeFrame;
}
}
