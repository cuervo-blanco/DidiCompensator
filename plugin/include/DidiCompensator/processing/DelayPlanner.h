#pragma once
#include "DidiCompensator/dsp/CrossCorrelator.h"
#include "Telemetry.h"
#include <span>

namespace didi_compensator::processing {
// Converts relative arrival times into non-negative delays. It never owns or
// changes applied delays, which remain the engine's audio-thread state.
struct DelayPlanner {
    static auto targets(std::span<const dsp::CrossCorrelator::ChannelAnalysisState> paths, int maxDelay) noexcept
        -> std::array<float, maximumSupportedChannelCount>
    {
        std::array<float, maximumSupportedChannelCount> result {};
        float latest = 0.0f;
        for(const auto& path : paths)
            if(path.analysisEnabled)
                latest = std::max(latest, path.trackedLagSamples);
        for(size_t i = 0; i < std::min(paths.size(), result.size()); ++i)
            if(paths[i].analysisEnabled)
                result[i] = juce::jlimit(0.0f, static_cast<float>(maxDelay), latest - paths[i].trackedLagSamples);
        return result;
    }
};
} // namespace didi_compensator::processing
