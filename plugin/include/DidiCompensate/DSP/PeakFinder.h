#pragma once

#include <vector>
#include <juce_gui_basics/juce_gui_basics.h>

namespace audio_plugin::dsp {
class PeakFinder : public juce::Component
{
private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PeakFinder)
    const float EPS = 2.2204e-16f;

public:
    PeakFinder() = default;
    ~PeakFinder() override = default;

    void findPeaks(std::vector<float> x0,
                   std::vector<int>& peakInds,
                   bool includeEndpoints = true,
                   float extrema = 1) const;
};
} // namespace audio_plugin::dsp
