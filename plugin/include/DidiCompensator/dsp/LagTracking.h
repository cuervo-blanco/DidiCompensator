#pragma once

#include "DidiCompensator/processing/Options.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace didi_compensator::dsp {
enum class TrackingResponse { ultraFast, fast, medium, slow, ultraSlow };
static_assert(static_cast<int>(TrackingResponse::ultraSlow) == processing::maximumTrackingResponseIndex,
              "TrackingResponse must follow processing::trackingResponseNames");
inline constexpr auto defaultTrackingResponse = static_cast<TrackingResponse>(processing::defaultTrackingResponseIndex);

inline auto trackingResponseFromIndex(int index) noexcept -> TrackingResponse
{
    return static_cast<TrackingResponse>(std::clamp(index, 0, processing::maximumTrackingResponseIndex));
}

struct TrackingProfile {
    double confirmationSeconds;
    float localBlend;
    int medianWidth;
};

inline auto trackingProfile(TrackingResponse response) noexcept -> TrackingProfile
{
    constexpr std::array<TrackingProfile, processing::trackingResponseNames.size()> profiles {
        TrackingProfile {0.004, 0.8f, 1}, {0.016, 0.35f, 1}, {0.080, 0.35f, 3}, {0.250, 0.35f, 5}, {0.500, 0.35f, 7}};
    return profiles[static_cast<size_t>(trackingResponseFromIndex(static_cast<int>(response)))];
}

// Per-path, audio-thread-owned evidence. No allocation and no wall-clock time.
// The accepted delay belongs to the correlator, not this pending proposal.
class LagTrackingMemory
{
public:
    void reset() noexcept
    {
        discardProposal();
        medianCount = medianPosition = 0;
    }

    void discardProposal() noexcept
    {
        count = 0;
        duration = trendDuration = 0;
        anchor = last = velocity = 0;
        confidence = 0;
    }

    [[nodiscard]] auto observations() const noexcept -> int
    {
        return count;
    }
    [[nodiscard]] auto proposal() const noexcept -> float
    {
        return static_cast<float>(last);
    }
    [[nodiscard]] auto proposalConfidence() const noexcept -> float
    {
        return confidence;
    }

    auto confirm(float proposal, double elapsed, double required, float tolerance, float score = 0) noexcept -> bool
    {
        medianCount = medianPosition = 0;
        if(! std::isfinite(proposal) || ! std::isfinite(elapsed) || elapsed <= 0) {
            discardProposal();
            return false;
        }
        const auto predicted = last + velocity * elapsed;
        const auto sameDirection = (proposal - last) * velocity >= 0;
        const auto followsTrend = count >= 3 && sameDirection && std::abs(proposal - predicted) <= tolerance * 0.5;
        // Compare stable proposals with the original anchor, not a moving chain
        // of neighbours. A consistent trajectory may move beyond that cluster.
        if(count == 0 || (std::abs(proposal - anchor) > tolerance && ! followsTrend)) {
            discardProposal();
            anchor = proposal;
        } else {
            trendDuration += elapsed;
            velocity = (proposal - anchor) / trendDuration;
        }
        last = proposal;
        confidence = score;
        ++count;
        duration += elapsed;
        // One analysis window cannot prove persistence, even in a large callback.
        return count >= 2 && duration + 1.0e-9 >= required;
    }

    auto filterSmallChange(float proposal, float previous, int width) noexcept -> float
    {
        discardProposal();
        width = std::clamp(width, 1, 7);
        if(width == 1)
            return proposal;
        if(medianCount != width) {
            recent.fill(previous);
            medianCount = width;
            medianPosition = 0;
        }
        recent[static_cast<size_t>(medianPosition)] = proposal;
        medianPosition = (medianPosition + 1) % width;
        auto sorted = recent;
        std::sort(sorted.begin(), sorted.begin() + width);
        return sorted[static_cast<size_t>(width / 2)];
    }

private:
    int count {0};
    float confidence {0};
    double duration {0}, trendDuration {0}, anchor {0}, last {0}, velocity {0};
    std::array<float, 7> recent {};
    int medianCount {0}, medianPosition {0};
};
} // namespace didi_compensator::dsp
