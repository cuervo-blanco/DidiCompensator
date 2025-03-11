
#include "DidiCompensate/Utilities/Interpolation.h"

Interpolation::Interpolation() {
}
Interpolation::~Interpolation() {
}

void Interpolation::initialize(int numChannels) {
  constexpr int numParametersPerChannel = 6;
  const float defaultValues[numParametersPerChannel] = {0.0f, 0.0f, 0.0f, 0.0f, 0, 0.0f};

  for(int ch = 0; ch < numChannels; ch++) {
    int baseIndex = ch * numParametersPerChannel;
    for (int param = 0; param < numParametersPerChannel; param++) {
      interpolationBuffer.set(baseIndex + param, defaultValues[param]);
    }
  }
}

void Interpolation::interpolate(int frameRate, float y1, float y2, float y3, float y4, int steps) {
  constexpr int numParametersPerChannel = 6;
  float values[numParametersPerChannel] = {y1, y2, y3, y4, static_cast<float>(steps), 3.0f};

  int baseIndex = frameRate * numParametersPerChannel;
  for (int param = 0; param < numParametersPerChannel; param++) {
    interpolationBuffer.set(baseIndex + param, values[param]);
  }
}

float Interpolation::computeNextValue(int frameRate, int index) {
  int n = 4;
  int cantParms = 6;
  juce::Array<float> x;
  x.add(1, 2, interpolationBuffer.getUnchecked((frameRate * cantParms) + 4) + 3, interpolationBuffer.getUnchecked((frameRate * cantParms) + 4) + 4);

  /* Implementing Lagrange Interpolation */

  float yp = 0;

  for(int i = 0; i < n; i++) {
    float p = 1;
    for(int j = 0; j < n; j++) {
      if(i != j) {
        p = p * ((index + 3) - x.getUnchecked(j)) / (x.getUnchecked(i) - x.getUnchecked(j));
      }
    }
    yp = yp + p * interpolationBuffer.getUnchecked((frameRate * cantParms) + i);
  }

  return yp;
}

bool Interpolation::isInterpolationActive(int frameRate) {
  juce::ignoreUnused(frameRate);
  return false;
}

int Interpolation::computeDifferenceVectors(float y1, float y2, float y3, float y4) {
  juce::ignoreUnused(y1);
  juce::ignoreUnused(y2);
  juce::ignoreUnused(y3);
  juce::ignoreUnused(y4);
  int diff = 0;

  return diff;
}

