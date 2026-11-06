#include "DidiCompensator/dsp/correlator/LagTracker.h"

#include "DidiCompensator/dsp/correlator/AnalysisHistory.h"
#include "DidiCompensator/dsp/correlator/GccPhatCorrelation.h"
#include "DidiCompensator/dsp/correlator/PathState.h"
#include "DidiCompensator/dsp/correlator/WaveformMatching.h"

#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>

namespace didi_compensator::dsp::correlator {
namespace {
    // Private tuning. Each value and its literal type (float or double) is
    // part of the estimator's behaviour; change them only to retune.

    // Local tracking around the committed lag inside the GCC stage.
    // Tracking radius = maxDelay / divisor, clamped to [minimum, maximum] (samples).
    constexpr int minimumTrackingRadiusSamples = 16;
    constexpr int maximumTrackingRadiusSamples = 48;
    constexpr int trackingRadiusDivisor = 64;
    // A local peak this fraction of the global one keeps the track (linear).
    constexpr float localPeakCompetitiveRatio = 0.30f;
    // A global jump needs this multiple of the local peak (linear).
    constexpr float jumpPeakStrengthRatio = 1.60f;
    // A global jump needs confidence >= max(minimum, floor + bias) (0..1).
    constexpr float jumpConfidenceBias = 0.20f;
    constexpr float minimumJumpConfidence = 0.55f;

    // Stabilization of committed lags and jump confirmation.
    // Change (samples) treated as no change at all.
    constexpr float unchangedLagToleranceSamples = 1.0e-6f;
    // Jump classes (samples at the running rate, not rescaled): up to
    // immediate is filtered without confirmation; larger jumps need more.
    constexpr float immediateJumpThresholdSamples = 6.0f;
    constexpr float mediumJumpThresholdSamples = 24.0f;
    constexpr float largeJumpThresholdSamples = 96.0f;
    // Confirmation weight per jump class; the far class takes a tracking
    // profile's full confirmationSeconds, the others a proportional share.
    // immediateJumpConfirmations is defensive (see getRequiredJumpConfirmations).
    constexpr int immediateJumpConfirmations = 1;
    constexpr int mediumJumpConfirmations = 2;
    constexpr int largeJumpConfirmations = 4;
    constexpr int farJumpConfirmations = 6;
    constexpr double fullConfirmationCount = static_cast<double>(farJumpConfirmations);
    // Pending proposals within this many samples at referenceSampleRate
    // (rescaled to the running rate) count as the same proposal.
    constexpr float pendingLagToleranceSamples = 10.0f;
    // |Aligned correlation| (0..1) thresholds for comparing old and new lags:
    // a pending lag above exact replaces an old lag that is no longer strong;
    // an old lag above strong survives any worse proposal; a jump below
    // minimumJump shares no audio; above convincing, a jump must improve the
    // fit by more than minimumJumpMatchImprovement.
    constexpr double exactWaveformMatch = 0.99999;
    constexpr double strongWaveformMatch = 0.95;
    constexpr double minimumJumpWaveformMatch = 0.5;
    constexpr double convincingWaveformMatch = 0.8;
    constexpr double minimumJumpMatchImprovement = 0.01;

    // Held estimates (see heldConfidence).
    // Held confidence and coherence retention per decay unit (0..1).
    constexpr float holdConfidenceDecay = 0.85f;
    // A held estimate never reports more confidence than this (0..1).
    constexpr float maximumHeldConfidence = 0.99f;

    // Confidence of a held estimate: previous decayed by holdConfidenceDecay
    // over the step, at least floor, at most maximumHeldConfidence.
    auto heldConfidence(float previous, float floor, double stepSeconds) noexcept -> float
    {
        return std::min(maximumHeldConfidence,
                        std::max(floor, previous * decayOverStep(holdConfidenceDecay, stepSeconds)));
    }

    auto getRequiredJumpConfirmations(float jumpMagnitudeSamples) -> int
    {
        // Defensive: not reached through stabilizeLagEstimate, which handles
        // these jumps before asking for a count.
        if(jumpMagnitudeSamples <= immediateJumpThresholdSamples) {
            return immediateJumpConfirmations;
        }

        if(jumpMagnitudeSamples <= mediumJumpThresholdSamples) {
            return mediumJumpConfirmations;
        }

        if(jumpMagnitudeSamples <= largeJumpThresholdSamples) {
            return largeJumpConfirmations;
        }

        return farJumpConfirmations;
    }
} // namespace

auto followTrack(const GccPhatCorrelation& correlation,
                 const PathState& path,
                 CorrelationPeak& selected,
                 const TrackingStep& step) -> std::optional<LagEstimate>
{
    const auto maxDelaySamples = step.maxDelaySamples;
    const auto minimumConfidence = step.minimumConfidence;
    const auto previousLag = path.committedLagSamples;
    const auto previousConfidence = path.confidence;
    const auto trackingRadius =
        juce::jlimit(minimumTrackingRadiusSamples,
                     maximumTrackingRadiusSamples,
                     std::max(minimumTrackingRadiusSamples, maxDelaySamples / trackingRadiusDivisor));
    const auto trackedIndex =
        juce::jlimit(0, correlation.curveSize() - 1, maxDelaySamples - juce::roundToInt(previousLag));
    const auto localCandidate = correlation.findPeak(
        trackedIndex - trackingRadius, trackedIndex + trackingRadius, maxDelaySamples, minimumConfidence);

    const auto globalNearTracked = selected.bestValue > spectrumEpsilon
                                   && std::abs(selected.lagSamples - previousLag) <= static_cast<float>(trackingRadius);
    const auto localCompetitive = localCandidate.bestValue > spectrumEpsilon
                                  && (selected.bestValue <= spectrumEpsilon
                                      || localCandidate.bestValue >= (selected.bestValue * localPeakCompetitiveRatio));
    const auto allowJump =
        selected.valid && selected.confidence >= std::max(minimumJumpConfidence, minimumConfidence + jumpConfidenceBias)
        && (localCandidate.bestValue <= spectrumEpsilon
            || selected.bestValue >= (localCandidate.bestValue * jumpPeakStrengthRatio));

    if(globalNearTracked) {
        // Keep the normal solution when it already agrees with the current track.
    } else if(localCompetitive) {
        selected = localCandidate;
        selected.valid = true;
        selected.confidence = std::max(localCandidate.confidence,
                                       heldConfidence(previousConfidence, minimumConfidence, step.stepSeconds));
    } else if(! allowJump) {
        return holdCommittedLag(path, step);
    }

    if(selected.valid && std::abs(selected.lagSamples - previousLag) <= static_cast<float>(trackingRadius)) {
        selected.lagSamples =
            previousLag + (trackingProfile(step.response).localBlend * (selected.lagSamples - previousLag));
        selected.lagSamples = juce::jlimit(
            static_cast<float>(-maxDelaySamples), static_cast<float>(maxDelaySamples), selected.lagSamples);
    }
    return std::nullopt;
}

auto holdCommittedLag(const PathState& path, const TrackingStep& step) noexcept -> LagEstimate
{
    // Unlike the stabilizer's hold, coherence stays undecayed here.
    return {.lagSamples = path.committedLagSamples,
            .confidence = heldConfidence(path.confidence, step.minimumConfidence, step.stepSeconds),
            .coherence = path.coherence,
            .valid = true,
            .held = true};
}

auto stabilizeLagEstimate(PathState& path,
                          const LagEstimate& incoming,
                          AnalysisHistory& history,
                          int referenceChannel,
                          int targetChannel,
                          const TrackingStep& step) -> LagEstimate
{
    auto rawEstimate = incoming;
    const auto hasCommittedTrack = path.trackedLagInitialized;
    if(! hasCommittedTrack) {
        path.clearPendingEvidence();
        return rawEstimate;
    }

    const auto windowSize = step.windowSize;
    const auto previousLag = path.committedLagSamples;
    const auto previousConfidence = path.confidence;
    const auto previousCoherence = path.coherence;
    auto& memory = path.trackingMemory;

    // PHAT peak contrast can vanish in a voiced syllable while a pending delay
    // still matches the new overlapping samples nearly exactly. This is fresh
    // waveform evidence, not credit for a held or disconnected observation.
    if(memory.observations() > 0) {
        const auto* reference = history.linearSamples(referenceChannel);
        const auto* target = history.linearSamples(targetChannel);
        const auto pendingMatch = std::abs(alignedCorrelation(reference, target, windowSize, memory.proposal()));
        const auto oldMatch = std::abs(alignedCorrelation(reference, target, windowSize, previousLag));
        if(pendingMatch > exactWaveformMatch && oldMatch < strongWaveformMatch)
            rawEstimate = {memory.proposal(), memory.proposalConfidence(), rawEstimate.coherence, true, false};
    }

    // Unlike the GCC stage's holds, this hold decays coherence too, and never
    // below the fresh observation's.
    const auto holdPrevious = [&]() -> LagEstimate {
        return {.lagSamples = previousLag,
                .confidence = heldConfidence(previousConfidence, step.minimumConfidence, step.stepSeconds),
                .coherence = std::max(previousCoherence * decayOverStep(holdConfidenceDecay, step.stepSeconds),
                                      rawEstimate.coherence),
                .valid = true,
                .held = true};
    };
    if(! rawEstimate.valid || rawEstimate.held || ! std::isfinite(rawEstimate.lagSamples)) {
        path.clearPendingEvidence();
        return holdPrevious();
    }

    if(std::abs(rawEstimate.lagSamples - previousLag) < unchangedLagToleranceSamples) {
        path.clearPendingEvidence();
        return rawEstimate;
    }

    // Windowed PHAT peaks can move on consonants even when the overlapping
    // waveforms still match. Evidence for a new delay must beat a strong old fit.
    const auto* reference = history.linearSamples(referenceChannel);
    const auto* target = history.linearSamples(targetChannel);
    const auto previousMatch = std::abs(alignedCorrelation(reference, target, windowSize, previousLag));
    const auto proposedMatch = std::abs(alignedCorrelation(reference, target, windowSize, rawEstimate.lagSamples));
    const auto jumpMagnitude = std::abs(rawEstimate.lagSamples - previousLag);
    // Peak contrast alone is not proof of common audio. Repeating an unrelated
    // peak must not eventually pass the large-jump confirmation counter.
    if(jumpMagnitude > immediateJumpThresholdSamples && proposedMatch < minimumJumpWaveformMatch) {
        path.clearPendingEvidence();
        return holdPrevious();
    }
    if(previousMatch > strongWaveformMatch && proposedMatch + correlationRoundingTolerance < previousMatch) {
        path.clearPendingEvidence();
        // This is a fresh validation of the old timing, not an uncertain hold.
        return {previousLag, rawEstimate.confidence, rawEstimate.coherence, true, false};
    }

    // Periodic voices can support several equally strong delays. A different
    // peak needs to improve on an already convincing fit, not merely equal it.
    if(jumpMagnitude > immediateJumpThresholdSamples && previousMatch > convincingWaveformMatch
       && proposedMatch <= previousMatch + minimumJumpMatchImprovement) {
        path.clearPendingEvidence();
        return holdPrevious();
    }

    const auto profile = trackingProfile(step.response);
    if(jumpMagnitude <= immediateJumpThresholdSamples) {
        auto filtered = rawEstimate;
        filtered.lagSamples = memory.filterSmallChange(rawEstimate.lagSamples, previousLag, profile.medianWidth);
        return filtered;
    }

    const auto required =
        profile.confirmationSeconds * getRequiredJumpConfirmations(jumpMagnitude) / fullConfirmationCount;
    if(! memory.confirm(rawEstimate.lagSamples,
                        step.stepSeconds,
                        required,
                        pendingLagToleranceSamples * static_cast<float>(step.sampleRate / referenceSampleRate),
                        rawEstimate.confidence)) {
        return holdPrevious();
    }

    path.clearPendingEvidence();
    return rawEstimate;
}
} // namespace didi_compensator::dsp::correlator
