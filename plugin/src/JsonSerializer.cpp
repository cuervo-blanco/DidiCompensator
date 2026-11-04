#include "DidiCompensator/JsonSerializer.h"
#include "DidiCompensator/ParameterIds.h"
#include "DidiCompensator/ProductIdentity.h"
#include "DidiCompensator/processing/LookaheadBuffer.h"
#include "DidiCompensator/processing/Options.h"

#include <juce_core/juce_core.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

namespace didi_compensator {
namespace {
    constexpr int currentStateVersion = 11;
    constexpr int thresholdStoredAsDbSinceStateVersion = 4;
    constexpr int adaptiveFirModeStoredAsOffAutoHoldSinceStateVersion = 4;
    constexpr int maximumSerializedChannels = JsonSerializer::maximumSerializedChannels;
    constexpr float minimumAnalysisThresholdDb = -96.0f;
    constexpr float defaultAnalysisThresholdDb = -34.0f;
    constexpr auto focusChannelId = "focusChannel";
    constexpr auto invertMeasuredPolarityId = "invertMeasuredPolarity";
    constexpr auto appearanceModeId = "appearanceMode";
    constexpr auto stateVersionId = "stateVersion";
    constexpr auto channelAlignmentEnabledPrefix = "channelAlignmentEnabled";
    constexpr auto channelNamePrefix = "channelName";

    auto clampAnalysisThresholdDb(float value) noexcept -> float
    {
        return juce::jlimit(minimumAnalysisThresholdDb, 0.0f, value);
    }

    auto legacyAnalysisThresholdGainToDb(float legacyGain) noexcept -> float
    {
        const auto minimumGain = juce::Decibels::decibelsToGain(minimumAnalysisThresholdDb);
        const auto clampedGain = std::max(minimumGain, legacyGain);
        return clampAnalysisThresholdDb(juce::Decibels::gainToDecibels(clampedGain, minimumAnalysisThresholdDb));
    }

    auto getChannelAlignmentEnabledId(int channel) -> juce::String
    {
        return channelAlignmentEnabledPrefix + juce::String(channel + 1);
    }

    auto getChannelNameId(int channel) -> juce::String
    {
        return channelNamePrefix + juce::String(channel + 1);
    }

    auto appearanceModeToStorageCode(AppearanceMode mode) -> juce::String
    {
        switch(mode) {
            case AppearanceMode::system:
                return "system";
            case AppearanceMode::light:
                return "light";
            case AppearanceMode::dark:
            default:
                return "dark";
        }
    }

    auto parseAppearanceMode(const juce::String& value) noexcept -> AppearanceMode
    {
        if(value.equalsIgnoreCase("system")) {
            return AppearanceMode::system;
        }

        if(value.equalsIgnoreCase("light")) {
            return AppearanceMode::light;
        }

        return AppearanceMode::dark;
    }

    struct SerializablePluginState {
        juce::String pluginName {JucePlugin_Name};
        bool compensationEnabled {true};
        int referenceChannel {0};
        int focusChannel {1};
        float analysisThreshold {defaultAnalysisThresholdDb};
        float minimumConfidence {0.10f};
        int analysisWindowIndex {processing::defaultAnalysisWindowIndex};
        int lookaheadIndex {0};
        int trackingResponseIndex {1};
        int framesPerSecondIndex {1};
        bool invertMeasuredPolarity {false};
        std::array<bool, maximumSerializedChannels> invertPolarityByChannel {};
        std::array<float, maximumSerializedChannels> postGainDbByChannel {};
        int phaseAssistModeIndex {0};
        bool adaptiveFirEnabled {false};
        int adaptiveFirModeIndex {0};
        int adaptiveFirTapCountIndex {processing::defaultAdaptiveFirTapIndex};
        float adaptiveFirMix {0.35f};
        float adaptiveFirIntensity {0.35f};
    };

    auto migrateLegacyAdaptiveFirModeIndex(bool legacyEnabled, int legacyModeIndex) noexcept -> int
    {
        if(! legacyEnabled) {
            return 0;
        }

        return legacyModeIndex <= 0 ? 1 : 2;
    }

    auto readFloatParameter(const juce::AudioProcessorValueTreeState& parameters,
                            juce::StringRef parameterId,
                            float fallbackValue) -> float
    {
        if(auto* parameter = parameters.getRawParameterValue(parameterId)) {
            return parameter->load(std::memory_order_relaxed);
        }

        return fallbackValue;
    }

    auto createSerializableState(const juce::AudioProcessorValueTreeState& parameters) -> SerializablePluginState
    {
        SerializablePluginState state;
        state.compensationEnabled = readFloatParameter(parameters, parameter_ids::compensationEnabled, 1.0f) >= 0.5f;
        state.referenceChannel =
            juce::roundToInt(readFloatParameter(parameters, parameter_ids::referenceChannel, 0.0f));
        state.analysisThreshold =
            readFloatParameter(parameters, parameter_ids::analysisThreshold, defaultAnalysisThresholdDb);
        state.minimumConfidence = readFloatParameter(parameters, parameter_ids::minimumConfidence, 0.10f);
        state.analysisWindowIndex = juce::roundToInt(readFloatParameter(
            parameters, parameter_ids::analysisWindowSize, static_cast<float>(processing::defaultAnalysisWindowIndex)));
        state.lookaheadIndex = juce::roundToInt(readFloatParameter(parameters, parameter_ids::lookahead, 0.0f));
        state.trackingResponseIndex =
            juce::roundToInt(readFloatParameter(parameters, parameter_ids::trackingResponse, 1.0f));
        state.framesPerSecondIndex =
            juce::roundToInt(readFloatParameter(parameters, parameter_ids::framesPerSecond, 1.0f));
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            state.invertPolarityByChannel[static_cast<size_t>(channel)] =
                readFloatParameter(parameters, parameter_ids::invertChannelPolarity(channel), 0.0f) >= 0.5f;
            state.postGainDbByChannel[static_cast<size_t>(channel)] =
                readFloatParameter(parameters, parameter_ids::channelPostGain(channel), 0.0f);
        }
        state.phaseAssistModeIndex =
            juce::roundToInt(readFloatParameter(parameters, parameter_ids::phaseAssistMode, 0.0f));
        state.adaptiveFirModeIndex =
            juce::roundToInt(readFloatParameter(parameters, parameter_ids::adaptiveFirMode, 0.0f));
        state.adaptiveFirEnabled = state.adaptiveFirModeIndex != 0;
        state.adaptiveFirTapCountIndex =
            juce::roundToInt(readFloatParameter(parameters,
                                                parameter_ids::adaptiveFirTapCount,
                                                static_cast<float>(processing::defaultAdaptiveFirTapIndex)));
        state.adaptiveFirMix = readFloatParameter(parameters, parameter_ids::adaptiveFirMix, 0.35f);
        state.adaptiveFirIntensity = readFloatParameter(parameters, parameter_ids::adaptiveFirIntensity, 0.35f);
        return state;
    }

    auto readPropertyOrDefault(const juce::DynamicObject* object,
                               const juce::Identifier& propertyName,
                               juce::var fallbackValue) -> juce::var
    {
        if(object != nullptr && object->hasProperty(propertyName)) {
            return object->getProperty(propertyName);
        }

        return fallbackValue;
    }

    auto createSerializedVar(const SerializablePluginState& state,
                             const JsonSerializer::AdditionalState& additionalState) -> juce::var
    {
        auto serializedState = juce::DynamicObject::Ptr(new juce::DynamicObject());
        serializedState->setProperty(stateVersionId, currentStateVersion);
        serializedState->setProperty("productId", product_identity::id);
        serializedState->setProperty("pluginName", state.pluginName);
        serializedState->setProperty(parameter_ids::compensationEnabled, state.compensationEnabled);
        serializedState->setProperty(parameter_ids::referenceChannel, state.referenceChannel);
        serializedState->setProperty(parameter_ids::analysisThreshold, state.analysisThreshold);
        serializedState->setProperty(parameter_ids::minimumConfidence, state.minimumConfidence);
        serializedState->setProperty("analysisWindowIndex", state.analysisWindowIndex);
        serializedState->setProperty("lookaheadIndex", state.lookaheadIndex);
        serializedState->setProperty("trackingResponseIndex", state.trackingResponseIndex);
        serializedState->setProperty("framesPerSecondIndex", state.framesPerSecondIndex);
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            serializedState->setProperty(parameter_ids::invertChannelPolarity(channel),
                                         state.invertPolarityByChannel[static_cast<size_t>(channel)]);
            serializedState->setProperty(parameter_ids::channelPostGain(channel),
                                         state.postGainDbByChannel[static_cast<size_t>(channel)]);
        }
        serializedState->setProperty("phaseAssistModeIndex", state.phaseAssistModeIndex);
        serializedState->setProperty(parameter_ids::adaptiveFirEnabled, state.adaptiveFirEnabled);
        serializedState->setProperty("adaptiveFirModeIndex", state.adaptiveFirModeIndex);
        serializedState->setProperty("adaptiveFirTapCountIndex", state.adaptiveFirTapCountIndex);
        serializedState->setProperty(parameter_ids::adaptiveFirMix, state.adaptiveFirMix);
        serializedState->setProperty(parameter_ids::adaptiveFirIntensity, state.adaptiveFirIntensity);
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            serializedState->setProperty(getChannelAlignmentEnabledId(channel),
                                         additionalState.channelAlignmentEnabled[static_cast<size_t>(channel)]);
            serializedState->setProperty(getChannelNameId(channel),
                                         additionalState.channelNames[static_cast<size_t>(channel)]);
        }
        serializedState->setProperty(appearanceModeId, appearanceModeToStorageCode(additionalState.appearanceMode));
        const auto& calibration = additionalState.calibration;
        if(dsp::AdaptiveFirFilter::isValidCalibration(calibration)
           && calibration.taps == processing::adaptiveFirTapsForIndex(state.adaptiveFirTapCountIndex)) {
            auto* learned = new juce::DynamicObject();
            learned->setProperty("reference", calibration.reference);
            learned->setProperty("target", calibration.target);
            learned->setProperty("sampleRate", calibration.sampleRate);
            learned->setProperty("taps", calibration.taps);
            juce::Array<juce::var> coefficients, applied;
            for(int i = 0; i < calibration.taps; ++i) {
                coefficients.add(calibration.learned[static_cast<size_t>(i)]);
                applied.add(calibration.applied[static_cast<size_t>(i)]);
            }
            learned->setProperty("learned", coefficients);
            learned->setProperty("applied", applied);
            serializedState->setProperty("firCalibration", juce::var(learned));
        }
        return juce::var(serializedState.get());
    }

    auto parseSerializableState(const juce::var& parsedResult,
                                SerializablePluginState& state,
                                JsonSerializer::AdditionalState& additionalState) -> juce::Result
    {
        const auto* object = parsedResult.getDynamicObject();
        if(object == nullptr) {
            return juce::Result::fail("Failed to parse plugin parameters from JSON");
        }

        for(const auto* name : {"stateVersion",
                                parameter_ids::referenceChannel,
                                "focusChannel",
                                "analysisWindowIndex",
                                "lookaheadIndex",
                                "trackingResponseIndex",
                                "framesPerSecondIndex",
                                "phaseAssistModeIndex",
                                "adaptiveFirModeIndex",
                                "adaptiveFirTapCountIndex",
                                parameter_ids::analysisThreshold,
                                parameter_ids::minimumConfidence,
                                parameter_ids::adaptiveFirMix,
                                parameter_ids::adaptiveFirIntensity}) {
            if(! object->hasProperty(name))
                continue;
            const auto value = object->getProperty(name);
            const auto number = static_cast<double>(value);
            if(! (value.isInt() || value.isInt64() || value.isDouble()) || ! std::isfinite(number)
               || number < std::numeric_limits<int>::min() || number > std::numeric_limits<int>::max()) {
                return juce::Result::fail("Invalid numeric state property: " + juce::String(name));
            }
        }
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            const auto property = parameter_ids::channelPostGain(channel);
            if(! object->hasProperty(property))
                continue;
            const auto value = object->getProperty(property);
            if(! (value.isInt() || value.isInt64() || value.isDouble())
               || ! std::isfinite(static_cast<float>(double(value)))) {
                return juce::Result::fail("Invalid channel gain");
            }
        }

        const auto stateVersion = static_cast<int>(readPropertyOrDefault(object, stateVersionId, 1));
        if(stateVersion < 1 || stateVersion > currentStateVersion) {
            return juce::Result::fail("Unsupported state version");
        }
        const auto hasProductId = object->hasProperty("productId");
        const auto pluginName = readPropertyOrDefault(object, "pluginName", JucePlugin_Name).toString();
        if(hasProductId
               ? object->getProperty("productId").toString() != product_identity::id
               : (stateVersion >= 8 || (pluginName != JucePlugin_Name && pluginName != product_identity::legacyName))) {
            return juce::Result::fail("State belongs to a different plugin");
        }

        state.pluginName = readPropertyOrDefault(object, "pluginName", JucePlugin_Name).toString();
        state.compensationEnabled =
            static_cast<bool>(readPropertyOrDefault(object, parameter_ids::compensationEnabled, true));
        state.referenceChannel = static_cast<int>(readPropertyOrDefault(object, parameter_ids::referenceChannel, 0));
        state.focusChannel = static_cast<int>(readPropertyOrDefault(object, focusChannelId, 1));
        const auto storedThreshold = static_cast<float>(
            double(readPropertyOrDefault(object, parameter_ids::analysisThreshold, defaultAnalysisThresholdDb)));
        state.analysisThreshold = stateVersion >= thresholdStoredAsDbSinceStateVersion
                                      ? clampAnalysisThresholdDb(storedThreshold)
                                      : legacyAnalysisThresholdGainToDb(storedThreshold);
        state.minimumConfidence =
            static_cast<float>(double(readPropertyOrDefault(object, parameter_ids::minimumConfidence, 0.10)));
        state.analysisWindowIndex = static_cast<int>(
            readPropertyOrDefault(object, "analysisWindowIndex", processing::defaultAnalysisWindowIndex));
        state.lookaheadIndex = juce::jlimit(
            0, processing::maximumLookaheadIndex, static_cast<int>(readPropertyOrDefault(object, "lookaheadIndex", 0)));
        state.trackingResponseIndex =
            juce::jlimit(0, 4, static_cast<int>(readPropertyOrDefault(object, "trackingResponseIndex", 1)));
        state.framesPerSecondIndex = static_cast<int>(readPropertyOrDefault(object, "framesPerSecondIndex", 1));
        state.invertMeasuredPolarity =
            static_cast<bool>(readPropertyOrDefault(object, invertMeasuredPolarityId, false));
        auto foundPerChannelInvertState = false;
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            const auto propertyId = juce::Identifier(parameter_ids::invertChannelPolarity(channel));
            if(object->hasProperty(propertyId)) {
                foundPerChannelInvertState = true;
            }

            state.invertPolarityByChannel[static_cast<size_t>(channel)] =
                static_cast<bool>(readPropertyOrDefault(object, propertyId, false));
            state.postGainDbByChannel[static_cast<size_t>(channel)] =
                static_cast<float>(double(readPropertyOrDefault(object, parameter_ids::channelPostGain(channel), 0.0)));
        }

        if(! foundPerChannelInvertState && state.invertMeasuredPolarity) {
            const auto fallbackChannel = juce::jlimit(0, maximumSerializedChannels - 1, state.focusChannel);
            state.invertPolarityByChannel[static_cast<size_t>(fallbackChannel)] = true;
        }
        state.phaseAssistModeIndex = static_cast<int>(readPropertyOrDefault(object, "phaseAssistModeIndex", 0));
        state.adaptiveFirEnabled =
            static_cast<bool>(readPropertyOrDefault(object, parameter_ids::adaptiveFirEnabled, false));
        state.adaptiveFirModeIndex = static_cast<int>(readPropertyOrDefault(object, "adaptiveFirModeIndex", 0));
        if(stateVersion < adaptiveFirModeStoredAsOffAutoHoldSinceStateVersion) {
            state.adaptiveFirModeIndex =
                migrateLegacyAdaptiveFirModeIndex(state.adaptiveFirEnabled, state.adaptiveFirModeIndex);
        }
        state.adaptiveFirTapCountIndex = static_cast<int>(
            readPropertyOrDefault(object, "adaptiveFirTapCountIndex", processing::defaultAdaptiveFirTapIndex));
        if(stateVersion >= adaptiveFirModeStoredAsOffAutoHoldSinceStateVersion) {
            state.adaptiveFirEnabled = state.adaptiveFirModeIndex != 0;
        }
        state.adaptiveFirMix =
            static_cast<float>(double(readPropertyOrDefault(object, parameter_ids::adaptiveFirMix, 0.35)));
        state.adaptiveFirIntensity =
            static_cast<float>(double(readPropertyOrDefault(object, parameter_ids::adaptiveFirIntensity, 0.35)));
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            additionalState.channelAlignmentEnabled[static_cast<size_t>(channel)] =
                static_cast<bool>(readPropertyOrDefault(object, getChannelAlignmentEnabledId(channel), true));
            additionalState.channelNames[static_cast<size_t>(channel)] =
                readPropertyOrDefault(object, getChannelNameId(channel), juce::String {}).toString();
        }
        additionalState.hasAppearanceMode = object->hasProperty(appearanceModeId);
        additionalState.appearanceMode =
            parseAppearanceMode(readPropertyOrDefault(object, appearanceModeId, "dark").toString());
        if(object->hasProperty("firCalibration")) {
            const auto value = object->getProperty("firCalibration");
            auto& calibration = additionalState.calibration;
            if(value.getDynamicObject() == nullptr)
                return juce::Result::fail("Invalid FIR calibration");
            for(const auto* key : {"reference", "target", "taps", "sampleRate"}) {
                const auto number = value[key];
                if(! (number.isInt() || number.isInt64() || number.isDouble()) || ! std::isfinite(double(number))
                   || double(number) < -1.0 || double(number) > 768000.0)
                    return juce::Result::fail("Invalid FIR calibration field");
            }
            calibration.reference = int(value["reference"]);
            calibration.target = int(value["target"]);
            calibration.taps = int(value["taps"]);
            calibration.sampleRate = double(value["sampleRate"]);
            calibration.valid = true;
            const auto* learned = value["learned"].getArray();
            const auto* applied = value["applied"].getArray();
            if(calibration.taps < dsp::AdaptiveFirFilter::defaultTapCount
               || calibration.taps > dsp::AdaptiveFirFilter::maximumTapCount || learned == nullptr || applied == nullptr
               || learned->size() != calibration.taps || applied->size() != calibration.taps)
                return juce::Result::fail("Invalid FIR coefficient count");
            for(int i = 0; i < calibration.taps; ++i) {
                const auto& first = (*learned)[i];
                const auto& second = (*applied)[i];
                if(! (first.isDouble() || first.isInt() || first.isInt64())
                   || ! (second.isDouble() || second.isInt() || second.isInt64()))
                    return juce::Result::fail("Invalid FIR coefficient type");
                calibration.learned[static_cast<size_t>(i)] = static_cast<float>(double(first));
                calibration.applied[static_cast<size_t>(i)] = static_cast<float>(double(second));
            }
            if(calibration.taps != processing::adaptiveFirTapsForIndex(state.adaptiveFirTapCountIndex))
                return juce::Result::fail("FIR calibration does not match the selected tap count");
            if(! dsp::AdaptiveFirFilter::isValidCalibration(calibration))
                return juce::Result::fail("Invalid FIR calibration bounds");
        }
        return juce::Result::ok();
    }

    auto applyParameterValueIfPresent(juce::AudioProcessorValueTreeState& parameters,
                                      juce::StringRef parameterId,
                                      float plainValue) -> juce::Result
    {
        auto* parameter = parameters.getParameter(parameterId);
        if(parameter == nullptr) {
            return juce::Result::ok();
        }

        parameter->setValueNotifyingHost(parameter->convertTo0to1(plainValue));
        return juce::Result::ok();
    }

    auto applyState(juce::AudioProcessorValueTreeState& parameters, const SerializablePluginState& state)
        -> juce::Result
    {
        std::vector<juce::Result> results;
        results.reserve(10 + maximumSerializedChannels);
        results.push_back(applyParameterValueIfPresent(
            parameters, parameter_ids::compensationEnabled, state.compensationEnabled ? 1.0f : 0.0f));
        results.push_back(applyParameterValueIfPresent(
            parameters, parameter_ids::referenceChannel, static_cast<float>(state.referenceChannel)));
        results.push_back(
            applyParameterValueIfPresent(parameters, parameter_ids::analysisThreshold, state.analysisThreshold));
        results.push_back(
            applyParameterValueIfPresent(parameters, parameter_ids::minimumConfidence, state.minimumConfidence));
        results.push_back(applyParameterValueIfPresent(
            parameters, parameter_ids::analysisWindowSize, static_cast<float>(state.analysisWindowIndex)));
        results.push_back(applyParameterValueIfPresent(
            parameters, parameter_ids::lookahead, static_cast<float>(state.lookaheadIndex)));
        results.push_back(applyParameterValueIfPresent(
            parameters, parameter_ids::trackingResponse, static_cast<float>(state.trackingResponseIndex)));
        results.push_back(applyParameterValueIfPresent(
            parameters, parameter_ids::framesPerSecond, static_cast<float>(state.framesPerSecondIndex)));
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            results.push_back(applyParameterValueIfPresent(
                parameters,
                parameter_ids::invertChannelPolarity(channel),
                state.invertPolarityByChannel[static_cast<size_t>(channel)] ? 1.0f : 0.0f));
            results.push_back(applyParameterValueIfPresent(parameters,
                                                           parameter_ids::channelPostGain(channel),
                                                           state.postGainDbByChannel[static_cast<size_t>(channel)]));
        }
        results.push_back(applyParameterValueIfPresent(
            parameters, parameter_ids::phaseAssistMode, static_cast<float>(state.phaseAssistModeIndex)));
        results.push_back(applyParameterValueIfPresent(
            parameters, parameter_ids::adaptiveFirEnabled, state.adaptiveFirModeIndex != 0 ? 1.0f : 0.0f));
        results.push_back(applyParameterValueIfPresent(
            parameters, parameter_ids::adaptiveFirMode, static_cast<float>(state.adaptiveFirModeIndex)));
        results.push_back(applyParameterValueIfPresent(
            parameters, parameter_ids::adaptiveFirTapCount, static_cast<float>(state.adaptiveFirTapCountIndex)));
        results.push_back(
            applyParameterValueIfPresent(parameters, parameter_ids::adaptiveFirMix, state.adaptiveFirMix));
        results.push_back(
            applyParameterValueIfPresent(parameters, parameter_ids::adaptiveFirIntensity, state.adaptiveFirIntensity));

        for(const auto& result : results) {
            if(result.failed()) {
                return result;
            }
        }

        return juce::Result::ok();
    }
} // namespace

void JsonSerializer::serialize(const juce::AudioProcessorValueTreeState& parameters,
                               const AdditionalState& additionalState,
                               juce::OutputStream& output)
{
    const auto stateToSerialize = createSerializableState(parameters);

    juce::JSON::writeToStream(
        output,
        createSerializedVar(stateToSerialize, additionalState),
        juce::JSON::FormatOptions {}.withSpacing(juce::JSON::Spacing::multiLine).withMaxDecimalPlaces(9));
}

auto JsonSerializer::deserialize(juce::InputStream& input,
                                 juce::AudioProcessorValueTreeState& parameters,
                                 AdditionalState& additionalState) -> juce::Result
{
    juce::var parsedResult;
    const auto parseResult = juce::JSON::parse(input.readEntireStreamAsString(), parsedResult);
    if(parseResult.failed()) {
        return parseResult;
    }

    SerializablePluginState parsedState;
    AdditionalState parsedAdditionalState {};
    const auto stateResult = parseSerializableState(parsedResult, parsedState, parsedAdditionalState);
    if(stateResult.failed()) {
        return stateResult;
    }

    const auto result = applyState(parameters, parsedState);
    if(result.wasOk()) {
        additionalState = std::move(parsedAdditionalState);
    }
    return result;
}

} // namespace didi_compensator
