#pragma once

#include <array>
#include <cstdint>

namespace didi_compensator::processing {

// One immutable set of controls for an entire host callback, including any
// internal subdivisions. Host parameters and UI metadata stay outside DSP.
struct Settings {
    bool compensationEnabled {true};
    int referenceChannel {0};
    int analysisWindowIndex {3};
    int lookaheadIndex {0};
    int trackingResponseIndex {1};
    float analysisThreshold {-34.0f};
    float minimumConfidence {0.1f};
    int phaseAssistMode {0};
    int adaptiveFirMode {0};
    int adaptiveFirTapIndex {0};
    float adaptiveFirMix {0.35f};
    float adaptiveFirIntensity {0.35f};
    std::array<bool, 8> enabled {true, true, true, true, true, true, true, true};
    std::array<bool, 8> inverted {};
    std::array<float, 8> gainDb {};
    uint64_t generation {0};
    uint64_t resetGeneration {0};
};

} // namespace didi_compensator::processing
