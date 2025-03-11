
#pragma once

#include <juce_core/juce_core.h>

class Interpolation {
  public:
  Interpolation();
  ~Interpolation();

  void initialize(int numChannels);
  void interpolate(int frameRate, float y1, float y2, float y3, float y4, int steps);
  float computeNextValue(int frameRate, int index);
  bool isInterpolationActive(int frameRate);
  int computeDifferenceVectors(float y1, float y2, float y3, float y4);

  private:
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Interpolation)

  juce::Array<float> interpolationBuffer;
};
