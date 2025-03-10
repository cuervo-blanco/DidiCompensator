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

  void findPeaks (std::vector<float> x0, std::vector<int>& peakInds, bool includeEndpoints = true, float extrema = 1);

  private:
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PeakFinder)

  void diff (std::vector<float> input, std::vector<float>& output);
  void vectorElementsProduct(std::vector<float> a, std::vector<float> b, std::vector<float>& product);
  void scalarProduct(float scalar, std::vector<float> input, std::vector<float>& output);
  void findIndicesLessThan (std::vector<float> input, float threshold, std::vector<int>& indices);
  void selectElementsFromIndices (std::vector<float> input, std::vector<int> indices, std::vector<float>& output);
  void selectElementsFromIndices (std::vector<int> input, std::vector<int> indices, std::vector<int>& output);
  void signVector (std::vector<float> input, std::vector<int>& output);
};
