#pragma once
#include "DidiCompensator/core/RingBuffer.h"
#include "DidiCompensator/core/AnalysisBuffer.h"
#include "DidiCompensator/core/DelayHistory.h"
#include "DidiCompensator/dsp/AdaptiveFirFilter.h"
#include "DidiCompensator/dsp/CrossCorrelator.h"
#include "DidiCompensator/dsp/PhaseAssist.h"
#include "DidiCompensator/processing/DelayPlanner.h"

#include <complex>
namespace didi_compensator::testing {
struct RingAccess : core::RingBuffer {
    using core::RingBuffer::internalBuffer;
    using core::RingBuffer::size;

    static auto bufferSize(core::RingBuffer& r) -> uint32_t
    {
        return r.size;
    }
    static auto channels(core::RingBuffer& r) -> int
    {
        return r.numChannels;
    }
};
struct CorrelatorAccess : dsp::CrossCorrelator {
    using LagEstimate = dsp::correlator::LagEstimate;
    using PathState = dsp::correlator::PathState;

    static auto response(const dsp::CrossCorrelator& correlator) -> dsp::TrackingResponse
    {
        return correlator.trackingResponse;
    }
    auto path(int channel) -> PathState&
    {
        return pathStates.at(static_cast<size_t>(channel));
    }
    [[nodiscard]] auto path(int channel) const -> const PathState&
    {
        return pathStates.at(static_cast<size_t>(channel));
    }
    using dsp::CrossCorrelator::analysisWindowSize;
    using dsp::CrossCorrelator::inputChannelCount;

    using dsp::CrossCorrelator::analysisStepSeconds;
    using dsp::CrossCorrelator::estimatesLastAnalysis;
    using dsp::CrossCorrelator::lastReferenceChannel;
    using dsp::CrossCorrelator::pathStates;
    using dsp::CrossCorrelator::stabilizeLagEstimate;

    using dsp::CrossCorrelator::correlation;
    using dsp::CrossCorrelator::estimateLagGccPhat;
    using dsp::CrossCorrelator::nextAnalysisChannel;
    using dsp::CrossCorrelator::samplesSinceAnalysis;
};
struct GccPhatCorrelationAccess {
    static auto fftSize(const dsp::correlator::GccPhatCorrelation& correlation) -> int
    {
        return correlation.fftSize;
    }
    // Any path's coherence history differs from the zeroed state.
    static auto hasCoherenceHistory(const dsp::correlator::GccPhatCorrelation& correlation) -> bool
    {
        for(const auto& curve : correlation.smoothedReferenceAutoPowerByChannel)
            for(const auto value : curve)
                if(value != 0.0f)
                    return true;
        for(const auto& curve : correlation.smoothedTargetAutoPowerByChannel)
            for(const auto value : curve)
                if(value != 0.0f)
                    return true;
        for(const auto& curve : correlation.smoothedCrossPowerByChannel)
            for(const auto& value : curve)
                if(value != std::complex<float> {})
                    return true;
        return false;
    }
};
struct FirAccess : dsp::AdaptiveFirFilter {
    using dsp::AdaptiveFirFilter::defaultTapCount;
    using dsp::AdaptiveFirFilter::lastReferenceChannel;
    using dsp::AdaptiveFirFilter::learnedCoefficients;
};
struct PhaseAssistAccess : dsp::PhaseAssist {
    using dsp::PhaseAssist::cachedSearch;
    using dsp::PhaseAssist::candidateEvaluationsLastBlock;
    using dsp::PhaseAssist::nextCandidate;
    using dsp::PhaseAssist::searchReferenceSamples;
};
} // namespace didi_compensator::testing
