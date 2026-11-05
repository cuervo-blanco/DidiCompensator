#pragma once

#include <algorithm>
#include <array>
#include <cstddef>

namespace didi_compensator::processing {

// Saved sessions and host automation store indices into these tables, so existing
// entries must keep their order and value. Everything else derives from this file:
// the host parameter layout, the restored session domain, DSP and the editor.

inline constexpr int maximumSupportedChannelCount = 8;
inline constexpr int defaultReferenceChannel = 0;

inline constexpr bool defaultCompensationEnabled = true;

inline constexpr std::array<int, 4> analysisWindowOptions {512, 1024, 2048, 4096};
inline constexpr int maximumAnalysisWindowIndex = static_cast<int>(analysisWindowOptions.size()) - 1;
inline constexpr int defaultAnalysisWindowIndex = 3;

inline constexpr std::array<int, 10> lookaheadMilliseconds {0, 5, 10, 20, 40, 80, 120, 160, 250, 500};
inline constexpr int maximumLookaheadIndex = static_cast<int>(lookaheadMilliseconds.size()) - 1;
inline constexpr int defaultLookaheadIndex = 0;

// Order matches dsp::TrackingResponse.
inline constexpr std::array<const char*, 5> trackingResponseNames {"Ultra Fast",
                                                                   "Fast",
                                                                   "Medium",
                                                                   "Slow",
                                                                   "Ultra Slow"};
inline constexpr int maximumTrackingResponseIndex = static_cast<int>(trackingResponseNames.size()) - 1;
inline constexpr int defaultTrackingResponseIndex = 1;

// Display only: the frame rate never reaches DSP. `label` is the number shown before the unit.
struct FramesPerSecondOption {
    double framesPerSecond;
    const char* label;
};
inline constexpr std::array<FramesPerSecondOption, 5> framesPerSecondOptions {
    {{23.976, "23.976"}, {24.0, "24"}, {25.0, "25"}, {29.97, "29.97"}, {30.0, "30"}}};
inline constexpr int maximumFramesPerSecondIndex = static_cast<int>(framesPerSecondOptions.size()) - 1;
inline constexpr int defaultFramesPerSecondIndex = 1;

// Order matches dsp::PhaseAssist::Mode.
inline constexpr std::array<const char*, 3> phaseAssistModeNames {"Off", "Broad", "Cascade"};
inline constexpr int maximumPhaseAssistModeIndex = static_cast<int>(phaseAssistModeNames.size()) - 1;
inline constexpr int defaultPhaseAssistModeIndex = 0;

// Order matches dsp::AdaptiveFirFilter::Mode.
inline constexpr std::array<const char*, 3> adaptiveFirModeNames {"Off", "Auto", "Hold"};
inline constexpr int maximumAdaptiveFirModeIndex = static_cast<int>(adaptiveFirModeNames.size()) - 1;
inline constexpr int defaultAdaptiveFirModeIndex = 0;

inline constexpr std::array<int, 4> adaptiveFirTapOptions {24, 48, 96, 192};
inline constexpr int maximumAdaptiveFirTapIndex = static_cast<int>(adaptiveFirTapOptions.size()) - 1;
inline constexpr int defaultAdaptiveFirTapIndex = 0;

// Plain range of a continuous host parameter. The host parameter quantizes to `step`;
// clamp() only bounds a value and leaves in-range values bit-exact.
struct ParameterRange {
    float minimum;
    float maximum;
    float step;

    [[nodiscard]] constexpr auto clamp(float value) const noexcept -> float
    {
        return std::clamp(value, minimum, maximum);
    }
};

inline constexpr ParameterRange analysisThresholdRangeDb {-96.0f, 0.0f, 0.5f};
inline constexpr float minimumAnalysisThresholdDb = analysisThresholdRangeDb.minimum;
inline constexpr float defaultAnalysisThresholdDb = -34.0f;

inline constexpr ParameterRange minimumConfidenceRange {0.0f, 0.95f, 0.01f};
inline constexpr float defaultMinimumConfidence = 0.10f;

inline constexpr ParameterRange channelPostGainRangeDb {-24.0f, 24.0f, 0.1f};
inline constexpr float defaultChannelPostGainDb = 0.0f;

inline constexpr ParameterRange adaptiveFirMixRange {0.0f, 1.0f, 0.01f};
inline constexpr float defaultAdaptiveFirMix = 0.35f;

inline constexpr ParameterRange adaptiveFirIntensityRange {0.0f, 1.0f, 0.01f};
inline constexpr float defaultAdaptiveFirIntensity = 0.35f;

// Invalid indices select the nearest option.
constexpr auto analysisWindowSamplesForIndex(int index) noexcept -> int
{
    return analysisWindowOptions[static_cast<size_t>(std::clamp(index, 0, maximumAnalysisWindowIndex))];
}

constexpr auto adaptiveFirTapsForIndex(int index) noexcept -> int
{
    return adaptiveFirTapOptions[static_cast<size_t>(std::clamp(index, 0, maximumAdaptiveFirTapIndex))];
}

constexpr auto clampAnalysisThresholdDb(float valueDb) noexcept -> float
{
    return analysisThresholdRangeDb.clamp(valueDb);
}

} // namespace didi_compensator::processing
