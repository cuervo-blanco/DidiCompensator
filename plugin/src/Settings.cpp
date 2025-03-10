#include "DidiCompensate/Settings.h" 

void Settings::initialize(RingBuffer* ringBufferSystem) {
  compensationSettings.detectionThreshold = 0.05f;
  compensationSettings.referenceTrack = 0;
  compensationSettings.interpolationSamples = 500;
  compensationSettings.crossCorrelationWindowSize = 4096;
  compensationSettings.maxDelaySamples = 800;

  inputChannels = 2;
  outputChannels = 2;
  ringBuffer = ringBufferSystem;
};
