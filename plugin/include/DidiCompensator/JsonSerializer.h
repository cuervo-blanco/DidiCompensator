#pragma once

#include "DidiCompensator/AppearanceMode.h"
#include "DidiCompensator/dsp/AdaptiveFirFilter.h"
#include "DidiCompensator/processing/Options.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <cstddef>
#include <functional>

namespace didi_compensator {

/**
 * JSON persistence layer for the session state.
 *
 * A pure transformation between bytes and SessionState: it never touches the
 * host parameter tree. The processor captures and applies SessionState.
 */
class JsonSerializer
{
public:
    static constexpr int maximumSerializedChannels = processing::maximumSupportedChannelCount;
    static constexpr auto parameterTreeType = "Parameters";

    struct SessionState {
        struct Parameters {
            bool compensationEnabled {true};
            int referenceChannel {0};
            float analysisThreshold {processing::defaultAnalysisThresholdDb};
            float minimumConfidence {0.10f};
            int analysisWindowIndex {processing::defaultAnalysisWindowIndex};
            int lookaheadIndex {0};
            int trackingResponseIndex {1};
            int framesPerSecondIndex {1};
            std::array<bool, maximumSerializedChannels> invertPolarityByChannel {};
            std::array<float, maximumSerializedChannels> postGainDbByChannel {};
            int phaseAssistModeIndex {0};
            int adaptiveFirModeIndex {0};
            int adaptiveFirTapCountIndex {processing::defaultAdaptiveFirTapIndex};
            float adaptiveFirMix {0.35f};
            float adaptiveFirIntensity {0.35f};
        };

        Parameters parameters;
        std::array<juce::String, maximumSerializedChannels> channelNames {};
        std::array<bool, maximumSerializedChannels> channelAlignmentEnabled = [] {
            std::array<bool, maximumSerializedChannels> enabled {};
            enabled.fill(true);
            return enabled;
        }();
        AppearanceMode appearanceMode {AppearanceMode::dark};
        bool hasAppearanceMode {false};
        dsp::AdaptiveFirFilter::Calibration calibration {};
    };

    static void serialize(const SessionState& session, juce::OutputStream& output);

    /** On success `session` is replaced by the parsed state; on failure it is untouched. */
    static auto deserialize(const void* data, size_t sizeInBytes, SessionState& session) -> juce::Result;

    /** Calls `visitor` once per plugin parameter ID with its plain (denormalised) value. */
    static void visitParameters(const SessionState::Parameters& parameters,
                                const std::function<void(const juce::String& parameterId, float plainValue)>& visitor);

    /** Inverse of visitParameters. Returns false for an unknown parameter ID. */
    static auto setParameter(SessionState::Parameters& parameters, juce::StringRef parameterId, float plainValue)
        -> bool;
};

} // namespace didi_compensator
