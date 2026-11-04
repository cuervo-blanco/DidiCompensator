#pragma once

#include <algorithm>
#include <array>
#include <cstddef>

namespace didi_compensator::processing {

// Saved sessions and host automation store indices into these tables, so existing
// entries must keep their order and value. Everything else derives from this file.
inline constexpr std::array<int, 4> analysisWindowOptions {512, 1024, 2048, 4096};
inline constexpr int maximumAnalysisWindowIndex = static_cast<int>(analysisWindowOptions.size()) - 1;
inline constexpr int defaultAnalysisWindowIndex = 3;

inline constexpr std::array<int, 4> adaptiveFirTapOptions {24, 48, 96, 192};
inline constexpr int maximumAdaptiveFirTapIndex = static_cast<int>(adaptiveFirTapOptions.size()) - 1;
inline constexpr int defaultAdaptiveFirTapIndex = 0;

inline constexpr int maximumSupportedChannelCount = 8;

inline constexpr float minimumAnalysisThresholdDb = -96.0f;
inline constexpr float defaultAnalysisThresholdDb = -34.0f;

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
    return std::clamp(valueDb, minimumAnalysisThresholdDb, 0.0f);
}

} // namespace didi_compensator::processing
