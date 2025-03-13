#include "DidiCompensate/Utilities/FrameConfig.h"
#include "DidiCompensate/PluginProcessor.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <optional>

using namespace juce;


namespace audio_plugin {

SampleFrame createSampleFrame(const int index, 
                              const std::optional<SampleRange> offset){
  return SampleFrame {
    .index = index,
    .offset = offset.value_or(0)
  };
}

FetchFrameMap createFetchMap(const SampleFrame firstFrame,
                                    const SampleFrame secondFrame,
                                    const std::optional<SampleTime> duration,
                                    const std::optional<SampleRange> blendFactor){
  return FetchFrameMap {
    .firstFrame = firstFrame,
    .secondFrame = secondFrame,
    .duration = duration,
    .blendFactor = blendFactor
  };
}

FetchFrame createFetchFrame(const FetchFrameMap& map1,
                                  const std::optional<FetchFrameMap> map2,
                                  juce::AudioBuffer<float>* firstBuffer,
                                  juce::AudioBuffer<float>* secondBuffer){
    return FetchFrame {
      .firstFrameMap  = map1,
      .secondFrameMap = map2,
      .firstBuffer    = firstBuffer,
      .secondBuffer   = secondBuffer
    };
}

WriteFrame createWriteFrame(const WriteBounds writeBounds,
                                    juce::AudioBuffer<float>* firstBuffer,
                                    juce::AudioBuffer<float>* secondBuffer) { 

  return WriteFrame {
    .writeBounds = writeBounds,
    .firstBuffer = firstBuffer,
    .secondBuffer = secondBuffer,
  };
}
}
