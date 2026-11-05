#pragma once
#include "EngineAccess.h"
#include "DidiCompensator/PluginProcessor.h"
namespace didi_compensator::testing {
// White-box view of the processor, for behaviour with no host-API or telemetry
// observation. Write parameters with HostParameters.h and read state from getUiState().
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
    using AudioPluginAudioProcessor::trackingResponseParameter;

    auto firTapCount() const -> int
    {
        return EngineAccess::firTaps(engine);
    }
    auto trackingResponse() const -> dsp::TrackingResponse
    {
        return EngineAccess::trackingResponse(engine);
    }
};
} // namespace didi_compensator::testing
