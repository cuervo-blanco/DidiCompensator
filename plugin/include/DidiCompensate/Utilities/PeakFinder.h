#pragma once

#include <juce_core/juce_core.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>
#include <limits>

class PeakFinder : public juce::Component {
  public:
  PeakFinder();
  ~PeakFinder() override;

  static constexpr float EPS = std::numeric_limits<float>::epsilon();
  /** Detect peaks in `signal` and return their indices in `peaks`.
      @param includeEndpoints  If true, endpoints can be peaks.
      @param extremaType       +1 for maxima, –1 for minima.
  */
  static void findPeaks(const std::vector<float>& inputSignal,
                      std::vector<int>& peakIndices,
                      bool includeEndpoints = true,
                      float extremaType = 1.0f);
  private:
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PeakFinder)

  static void diff(std::vector<float> input, std::vector<float>& output);
  static void product(std::vector<float> a, std::vector<float> b, std::vector<float>& product);
  static void scalar(float scalar, std::vector<float> input, std::vector<float>& output);
  static void indicesLessThan(std::vector<float> input, float threshold, std::vector<int>& indices);

  template<class T>
  static void gather(std::vector<T>& input, std::vector<int>& indices, std::vector<T>& output);
  static void sign(std::vector<float> input, std::vector<int>& output);

  static void scaleSignal (std::vector<float>& signal, float extremaType);
  static void computeDerivative (const std::vector<float>& signal, std::vector<float>& derivative);
  static void findSignChangeIndices (const std::vector<float>& derivative, std::vector<int>& signChangeIndices);
  static void buildCandidateExtrema (const std::vector<float>& scaledSignal,
                             const std::vector<int>& signChangeIndices,
                             bool includeEndpoints,
                             std::vector<float>& candidateMagnitudes,
                             std::vector<int>& candidateIndices,
                             float& leftMin);
  static void ensureAlternatingSigns (std::vector<float>& candidateMagnitudes,
                              std::vector<int>& candidateIndices,
                              bool includeEndpoints);
  static void searchPeaks (const std::vector<float>& candidateMagnitudes,
                    float selectivity,
                    float initialLeftMin,
                    bool includeEndpoints,
                    std::vector<int>& peakLocations);
};
