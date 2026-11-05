#pragma once

#include "DidiCompensator/AppearanceMode.h"
#include "DidiCompensator/dsp/AdaptiveFirFilter.h"
#include "DidiCompensator/processing/Options.h"

#include <juce_core/juce_core.h>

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
            bool compensationEnabled {processing::defaultCompensationEnabled};
            int referenceChannel {processing::defaultReferenceChannel};
            float analysisThreshold {processing::defaultAnalysisThresholdDb};
            float minimumConfidence {processing::defaultMinimumConfidence};
            int analysisWindowIndex {processing::defaultAnalysisWindowIndex};
            int lookaheadIndex {processing::defaultLookaheadIndex};
            int trackingResponseIndex {processing::defaultTrackingResponseIndex};
            int framesPerSecondIndex {processing::defaultFramesPerSecondIndex};
            std::array<bool, maximumSerializedChannels> invertPolarityByChannel {};
            std::array<float, maximumSerializedChannels> postGainDbByChannel = [] {
                std::array<float, maximumSerializedChannels> gains {};
                gains.fill(processing::defaultChannelPostGainDb);
                return gains;
            }();
            int phaseAssistModeIndex {processing::defaultPhaseAssistModeIndex};
            /** Host value of the legacy adaptiveFirEnabled parameter. JSON derives it from the stored (pre-clamp)
                adaptiveFirModeIndex, so a restored session may hold enabled with mode 0; serialize() writes the
                flag from the mode. Only legacy XML sets it on its own. */
            bool adaptiveFirEnabled {processing::defaultAdaptiveFirModeIndex != 0};
            int adaptiveFirModeIndex {processing::defaultAdaptiveFirModeIndex};
            int adaptiveFirTapCountIndex {processing::defaultAdaptiveFirTapIndex};
            float adaptiveFirMix {processing::defaultAdaptiveFirMix};
            float adaptiveFirIntensity {processing::defaultAdaptiveFirIntensity};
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

    /**
     * On success `session` holds the restored state; on failure it is untouched.
     * JSON replaces the whole session. Legacy APVTS XML replaces the parameters,
     * clears the calibration and keeps the channel names, enables and appearance.
     *
     * Restored parameters lie in their host parameter's domain (processing/Options.h): each
     * choice index is in [0, option count - 1] and each continuous value in [minimum, maximum].
     * Both restore paths read and migrate their stored values first (JSON truncates fractional
     * indices, legacy XML rounds them with saturation; the legacy XML FIR mode child instead uses
     * wrapping juce::roundToInt before its Off/Auto/Hold migration), then clamp every parameter in
     * one shared step. Values are not snapped to the parameter step; the host parameter quantizes
     * as it always has, and in-range values pass through bit-exact. JSON rejects non-finite
     * numbers. Legacy XML can hold "inf" and "nan": infinities clamp to the range ends and a NaN
     * choice index rounds to 0. The first legacy analysisThreshold child is a linear gain, whose
     * migration turns NaN into -96 dB; any other NaN continuous value stays NaN, as the host
     * parameter stores it. adaptiveFirEnabled is derived before clamping.
     */
    static auto deserialize(const void* data, size_t sizeInBytes, SessionState& session) -> juce::Result;

    /** Calls `visitor` once per plugin parameter ID with its plain (denormalised) value. */
    static void visitParameters(const SessionState::Parameters& parameters,
                                const std::function<void(const juce::String& parameterId, float plainValue)>& visitor);

    /** Inverse of visitParameters. Returns false for an unknown parameter ID. */
    static auto setParameter(SessionState::Parameters& parameters, juce::StringRef parameterId, float plainValue)
        -> bool;
};

} // namespace didi_compensator
