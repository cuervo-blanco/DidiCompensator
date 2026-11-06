#pragma once

// Internal to CrossCorrelator (dsp/CrossCorrelator.h); not part of the dsp API.

#include "Common.h"
#include "DidiCompensator/dsp/LagTracking.h"

#include <optional>

namespace didi_compensator::dsp::correlator {

class AnalysisHistory;
class GccPhatCorrelation;
struct CorrelationPeak;
struct PathState;

/**
 * What one pair's tracking decision runs under, built by CrossCorrelator from
 * its configuration and schedule: the elapsed step since this pair's last
 * estimate, the running rate, policy and analysis geometry.
 */
struct TrackingStep {
    double stepSeconds {0.0};
    double sampleRate {0.0};
    float minimumConfidence {0.0f};
    TrackingResponse response {defaultTrackingResponse};
    int maxDelaySamples {0};
    int windowSize {0};
};

// Lag tracking: stateless policy over a path's committed track. Every hold
// reports the committed lag with decayed, floored and capped confidence.

// GCC stage, for a path with a committed track that is not reacquiring: keep a
// global peak near the track, otherwise take a competitive local peak around
// it, or let a strong global peak jump; a peak within the tracking radius is
// blended toward the track. Returns the hold, with coherence undecayed, when
// neither peak may replace the track; otherwise updates selected in place.
[[nodiscard]] auto followTrack(const GccPhatCorrelation& correlation,
                               const PathState& path,
                               CorrelationPeak& selected,
                               const TrackingStep& step) -> std::optional<LagEstimate>;

// GCC stage hold of the committed track, with coherence undecayed.
[[nodiscard]] auto holdCommittedLag(const PathState& path, const TrackingStep& step) noexcept -> LagEstimate;

// Stabilizes a raw estimate against path's committed track using fresh
// waveform evidence from history: unchanged and small changes pass (small
// ones median-filtered), jumps without common audio or worse than a strong
// old fit hold or revalidate the old lag, and larger jumps need confirmation
// over elapsed time (path.trackingMemory) before they are accepted.
[[nodiscard]] auto stabilizeLagEstimate(PathState& path,
                                        const LagEstimate& rawEstimate,
                                        AnalysisHistory& history,
                                        int referenceChannel,
                                        int targetChannel,
                                        const TrackingStep& step) -> LagEstimate;
} // namespace didi_compensator::dsp::correlator
