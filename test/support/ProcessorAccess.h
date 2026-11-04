#pragma once
#include "DspAccess.h"
#include "DidiCompensator/PluginProcessor.h"
namespace didi_compensator::testing {
struct EngineAccess {
    static auto delayHistory(processing::AlignmentEngine& e) -> auto&
    {
        return e.delayHistory;
    }
    static auto adaptiveFirFilter(processing::AlignmentEngine& e) -> auto&
    {
        return e.adaptiveFirFilter;
    }
    static auto delayLine(processing::AlignmentEngine& e) -> auto&
    {
        return e.delayLine;
    }
    static auto delayEstimator(processing::AlignmentEngine& e) -> auto&
    {
        return e.delayEstimator;
    }
    static auto expectedBlockSize(processing::AlignmentEngine& e) -> auto&
    {
        return e.expectedBlockSize;
    }
    static auto analysisWindowSize(processing::AlignmentEngine& e) -> auto&
    {
        return e.analysisWindowSize;
    }
    static auto maxDelaySamples(processing::AlignmentEngine& e) -> auto&
    {
        return e.maxDelaySamples;
    }
    static auto interpolationSamples(processing::AlignmentEngine& e) -> auto&
    {
        return e.interpolationSamples;
    }
    static auto inputChannelCount(processing::AlignmentEngine& e) -> auto&
    {
        return e.inputChannelCount;
    }
    static auto step(processing::AlignmentEngine& e, float from, float to, int n) -> float
    {
        return e.stepAppliedDelayTowardTarget(from, to, n);
    }
};
struct ProcessorAccess : AudioPluginAudioProcessor {
    using AudioPluginAudioProcessor::adaptiveFirEnabledParameter;
    using AudioPluginAudioProcessor::adaptiveFirIntensityParameter;
    using AudioPluginAudioProcessor::adaptiveFirMixParameter;
    using AudioPluginAudioProcessor::adaptiveFirModeParameter;
    using AudioPluginAudioProcessor::adaptiveFirTapCountParameter;
    using AudioPluginAudioProcessor::analysisThresholdParameter;
    using AudioPluginAudioProcessor::analysisWindowParameter;
    using AudioPluginAudioProcessor::channelPostGainParameters;
    using AudioPluginAudioProcessor::compensationEnabledParameter;
    using AudioPluginAudioProcessor::framesPerSecondParameter;
    using AudioPluginAudioProcessor::invertChannelPolarityParameters;
    using AudioPluginAudioProcessor::lookaheadParameter;
    using AudioPluginAudioProcessor::minimumConfidenceParameter;
    using AudioPluginAudioProcessor::phaseAssistModeParameter;
    using AudioPluginAudioProcessor::referenceChannelParameter;
    using AudioPluginAudioProcessor::timerCallback;
    using AudioPluginAudioProcessor::trackingResponseParameter;

    auto firTapCount() -> int
    {
        return EngineAccess::adaptiveFirFilter(engine).getTapCount();
    }

    decltype(EngineAccess::delayHistory(engine)) delayHistory = EngineAccess::delayHistory(engine);
    decltype(EngineAccess::delayLine(engine)) delayLine = EngineAccess::delayLine(engine);
    decltype(EngineAccess::delayEstimator(engine)) delayEstimator = EngineAccess::delayEstimator(engine);
    decltype(EngineAccess::expectedBlockSize(engine)) expectedBlockSize = EngineAccess::expectedBlockSize(engine);
    decltype(EngineAccess::analysisWindowSize(engine)) analysisWindowSize = EngineAccess::analysisWindowSize(engine);
    decltype(EngineAccess::maxDelaySamples(engine)) maxDelaySamples = EngineAccess::maxDelaySamples(engine);
    decltype(EngineAccess::interpolationSamples(engine)) interpolationSamples =
        EngineAccess::interpolationSamples(engine);
    decltype(EngineAccess::inputChannelCount(engine)) inputChannelCount = EngineAccess::inputChannelCount(engine);
    auto stepAppliedDelayTowardTarget(float from, float to, int n) -> float
    {
        return EngineAccess::step(engine, from, to, n);
    }
};
} // namespace didi_compensator::testing
