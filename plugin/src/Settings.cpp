#include "DidiCompensate/Settings.h" 

void Settings::initialize(RingBuffer* ringBufferSystem) {
  detectionThreshold = 0.05f;
  referenceTrack = 0;
  interpolationSamples = 500;
  inputChannels = 2;
  outputChannels = 2;
  crossCorrelationWindowSize = 4096;
  maxDelaySamples = 800;
  ringBuffer = ringBufferSystem;
};
