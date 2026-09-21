#pragma once
#include "DidiCompensator/core/RingBuffer.h"
#include "DidiCompensator/core/AnalysisBuffer.h"
#include "DidiCompensator/core/DelayHistory.h"
#include "DidiCompensator/dsp/AdaptiveFirFilter.h"
#include "DidiCompensator/dsp/CrossCorrelator.h"
#include "DidiCompensator/processing/DelayPlanner.h"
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
    using dsp::CrossCorrelator::analysisWindowSize;
    using dsp::CrossCorrelator::inputChannelCount;

    using dsp::CrossCorrelator::analysisStepSeconds;
    using dsp::CrossCorrelator::committedLagSamples;
    using dsp::CrossCorrelator::fftSize;
    using dsp::CrossCorrelator::LagEstimate;
    using dsp::CrossCorrelator::lastCoherenceByChannel;
    using dsp::CrossCorrelator::lastConfidenceByChannel;
    using dsp::CrossCorrelator::lastReferenceChannel;
    using dsp::CrossCorrelator::trackedLagInitializedByChannel;

    using dsp::CrossCorrelator::pendingRepeatCountByChannel;
    using dsp::CrossCorrelator::stabilizeLagEstimate;
};
struct FirAccess : dsp::AdaptiveFirFilter {
    using dsp::AdaptiveFirFilter::defaultTapCount;
    using dsp::AdaptiveFirFilter::lastReferenceChannel;
    using dsp::AdaptiveFirFilter::learnedCoefficients;
};
} // namespace didi_compensator::testing
