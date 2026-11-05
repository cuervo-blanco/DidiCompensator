#pragma once

#include "Options.h"

#include <array>
#include <cstdint>

namespace didi_compensator::processing {

// One immutable set of controls for an entire host callback, including any
// internal subdivisions. Host parameters and UI metadata stay outside DSP.
struct Settings {
    bool compensationEnabled {defaultCompensationEnabled};
    int referenceChannel {defaultReferenceChannel};
    int analysisWindowIndex {defaultAnalysisWindowIndex};
    int lookaheadIndex {defaultLookaheadIndex};
    int trackingResponseIndex {defaultTrackingResponseIndex};
    float analysisThreshold {defaultAnalysisThresholdDb};
    float minimumConfidence {defaultMinimumConfidence};
    int phaseAssistMode {defaultPhaseAssistModeIndex};
    int adaptiveFirMode {defaultAdaptiveFirModeIndex};
    int adaptiveFirTapIndex {defaultAdaptiveFirTapIndex};
    float adaptiveFirMix {defaultAdaptiveFirMix};
    float adaptiveFirIntensity {defaultAdaptiveFirIntensity};
    std::array<bool, maximumSupportedChannelCount> enabled = [] {
        std::array<bool, maximumSupportedChannelCount> all {};
        all.fill(true);
        return all;
    }();
    std::array<bool, maximumSupportedChannelCount> inverted {};
    std::array<float, maximumSupportedChannelCount> gainDb {};
    uint64_t generation {0};
    uint64_t resetGeneration {0};
};

} // namespace didi_compensator::processing
