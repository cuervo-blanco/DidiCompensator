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

  void diff (std::vector<float> in, std::vector<float>& out);
  void findPeaks (std::vector<float> x0, std::vector<int>& peakInds, bool includeEndpoints = true, float extrema = 1);

  /*
    Inputs:
      x0: input signal
      extrema: 1 if maxima are desired, -1 if minima are desired
      includeEndpoints - If true the endpoints will be included as possible extrema otherwise they will not be included
      Output
      peakInds: Indices of peaks in x0
*/
  private:
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PeakFinder)
};
