#pragma once

// Internal to CrossCorrelator (dsp/CrossCorrelator.h); not part of the dsp API.

#include "DidiCompensator/dsp/LagTracking.h"

namespace didi_compensator::dsp::correlator {

/**
 * Analysis state of one input path, owned by CrossCorrelator on the audio thread.
 *
 * CrossCorrelator publishes it and performs every reset; the lag tracker reads
 * the committed track and updates the pending evidence. Every reset goes
 * through one named operation, which states what it keeps: clear() uses
 * clearAll(); a reference change, a disabled measured path and analysis with
 * every path disabled use clearTrack(); the reference uses becomeReference();
 * a silent pair uses withdrawLock(); invalidateTracking() uses
 * invalidateLock(). Coherence histories are not path state: they belong to
 * GccPhatCorrelation and are reset together by its resetCoherence().
 */
struct PathState {
    float committedLagSamples {0.0f};
    float confidence {0.0f};
    float coherence {0.0f};
    float rms {0.0f};
    float polarityCorrelation {0.0f};
    int samplesSinceEstimate {0};
    LagTrackingMemory trackingMemory;
    bool analysisEnabled {false};
    bool signalDetected {false};
    bool estimateAccepted {false};
    bool estimateHeld {false};
    bool potentialPolarityInversion {false};
    bool trackedLagInitialized {false};
    bool reacquiring {false};

    // Pending jump evidence only; keeps everything else.
    void clearPendingEvidence() noexcept
    {
        trackingMemory.reset();
    }

    // Forget the track (lag, lock, polarity, evidence); keeps the enable
    // flag, levels and the elapsed-time counter.
    void clearTrack() noexcept
    {
        committedLagSamples = 0.0f;
        confidence = 0.0f;
        coherence = 0.0f;
        estimateAccepted = false;
        estimateHeld = false;
        polarityCorrelation = 0.0f;
        potentialPolarityInversion = false;
        trackedLagInitialized = false;
        reacquiring = false;
        clearPendingEvidence();
    }

    // clearTrack() plus the enable flag, levels and elapsed time: keeps nothing.
    void clearAll() noexcept
    {
        clearTrack();
        rms = 0.0f;
        samplesSinceEstimate = 0;
        analysisEnabled = false;
        signalDetected = false;
    }

    // The reference measures itself: zero lag, full confidence and polarity,
    // accepted when it has signal; keeps the enable flag, levels and elapsed time.
    void becomeReference() noexcept
    {
        committedLagSamples = 0.0f;
        confidence = 1.0f;
        coherence = 1.0f;
        estimateAccepted = signalDetected;
        estimateHeld = false;
        polarityCorrelation = 1.0f;
        potentialPolarityInversion = false;
        trackedLagInitialized = false;
        reacquiring = false;
        clearPendingEvidence();
    }

    // Confidence no longer holds: withdraw the lock and reacquire; keeps
    // lag, track, polarity, the enable flag, levels and elapsed time.
    void invalidateLock() noexcept
    {
        clearPendingEvidence();
        confidence = 0.0f;
        coherence = 0.0f;
        estimateAccepted = false;
        estimateHeld = false;
        reacquiring = true;
    }

    // invalidateLock() plus polarity, for a silent pair; keeps lag and
    // track, the enable flag, levels and elapsed time.
    void withdrawLock() noexcept
    {
        invalidateLock();
        polarityCorrelation = 0.0f;
        potentialPolarityInversion = false;
    }
};
} // namespace didi_compensator::dsp::correlator
