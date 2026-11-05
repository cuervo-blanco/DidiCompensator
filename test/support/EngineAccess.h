#pragma once
#include "DspAccess.h"
#include "DidiCompensator/processing/AlignmentEngine.h"
namespace didi_compensator::testing {
// Engine internals with no telemetry. Prefer AlignmentEngine::telemetry() wherever it
// reports the value under test.
struct EngineAccess {
    static auto delayHistory(processing::AlignmentEngine& engine) -> core::DelayHistory&
    {
        return engine.delayHistory;
    }
    static auto delayLine(processing::AlignmentEngine& engine) -> core::RingBuffer&
    {
        return engine.delayLine;
    }
    static auto expectedBlockSize(const processing::AlignmentEngine& engine) -> int
    {
        return engine.expectedBlockSize;
    }
    static auto interpolationSamples(const processing::AlignmentEngine& engine) -> int
    {
        return engine.interpolationSamples;
    }
    static auto firTaps(const processing::AlignmentEngine& engine) -> int
    {
        return engine.adaptiveFirFilter.getTapCount();
    }
    static auto trackingResponse(const processing::AlignmentEngine& engine) -> dsp::TrackingResponse
    {
        return CorrelatorAccess::response(engine.delayEstimator);
    }
};
} // namespace didi_compensator::testing
