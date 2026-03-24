#include "DidiCompensate/JsonSerializer.h"

#include <juce_core/juce_core.h>

#include <array>
#include <vector>

namespace didi_compensate {
namespace {
    constexpr int maximumSerializedChannels = 4;
    constexpr auto compensationEnabledId = "compensationEnabled";
    constexpr auto referenceChannelId = "referenceChannel";
    constexpr auto focusChannelId = "focusChannel";
    constexpr auto analysisThresholdId = "analysisThreshold";
    constexpr auto minimumConfidenceId = "minimumConfidence";
    constexpr auto analysisWindowSizeId = "analysisWindowSize";
    constexpr auto framesPerSecondId = "framesPerSecond";
    constexpr auto invertMeasuredPolarityId = "invertMeasuredPolarity";
    constexpr auto reverbRobustId = "reverbRobust";
    constexpr auto phaseAssistModeId = "phaseAssistMode";
    constexpr auto adaptiveFirEnabledId = "adaptiveFirEnabled";
    constexpr auto adaptiveFirModeId = "adaptiveFirMode";
    constexpr auto adaptiveFirMixId = "adaptiveFirMix";

    juce::String getInvertChannelPolarityId(int channel)
    {
        return "invertChannel" + juce::String(channel + 1) + "Polarity";
    }

    struct SerializablePluginState {
        juce::String pluginName {JucePlugin_Name};
        bool compensationEnabled {true};
        int referenceChannel {0};
        int focusChannel {1};
        float analysisThreshold {0.02f};
        float minimumConfidence {0.10f};
        int analysisWindowIndex {3};
        int framesPerSecondIndex {1};
        bool invertMeasuredPolarity {false};
        std::array<bool, maximumSerializedChannels> invertPolarityByChannel {};
        bool reverbRobust {false};
        int phaseAssistModeIndex {0};
        bool adaptiveFirEnabled {false};
        int adaptiveFirModeIndex {0};
        float adaptiveFirMix {0.35f};
    };

    float readFloatParameter(const juce::AudioProcessorValueTreeState& parameters,
                             juce::StringRef parameterId,
                             float fallbackValue)
    {
        if(auto* parameter = parameters.getRawParameterValue(parameterId)) {
            return parameter->load(std::memory_order_relaxed);
        }

        return fallbackValue;
    }

    SerializablePluginState createSerializableState(const juce::AudioProcessorValueTreeState& parameters)
    {
        SerializablePluginState state;
        state.compensationEnabled = readFloatParameter(parameters, compensationEnabledId, 1.0f) >= 0.5f;
        state.referenceChannel = juce::roundToInt(readFloatParameter(parameters, referenceChannelId, 0.0f));
        state.focusChannel = juce::roundToInt(readFloatParameter(parameters, focusChannelId, 1.0f));
        state.analysisThreshold = readFloatParameter(parameters, analysisThresholdId, 0.02f);
        state.minimumConfidence = readFloatParameter(parameters, minimumConfidenceId, 0.10f);
        state.analysisWindowIndex = juce::roundToInt(readFloatParameter(parameters, analysisWindowSizeId, 3.0f));
        state.framesPerSecondIndex = juce::roundToInt(readFloatParameter(parameters, framesPerSecondId, 1.0f));
        state.invertMeasuredPolarity = readFloatParameter(parameters, invertMeasuredPolarityId, 0.0f) >= 0.5f;
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            state.invertPolarityByChannel[static_cast<size_t>(channel)] =
                readFloatParameter(parameters, getInvertChannelPolarityId(channel), 0.0f) >= 0.5f;
        }
        state.reverbRobust = readFloatParameter(parameters, reverbRobustId, 0.0f) >= 0.5f;
        state.phaseAssistModeIndex = juce::roundToInt(readFloatParameter(parameters, phaseAssistModeId, 0.0f));
        state.adaptiveFirEnabled = readFloatParameter(parameters, adaptiveFirEnabledId, 0.0f) >= 0.5f;
        state.adaptiveFirModeIndex = juce::roundToInt(readFloatParameter(parameters, adaptiveFirModeId, 0.0f));
        state.adaptiveFirMix = readFloatParameter(parameters, adaptiveFirMixId, 0.35f);
        return state;
    }

    juce::var readPropertyOrDefault(const juce::DynamicObject* object,
                                    const juce::Identifier& propertyName,
                                    juce::var fallbackValue)
    {
        if(object != nullptr && object->hasProperty(propertyName)) {
            return object->getProperty(propertyName);
        }

        return fallbackValue;
    }

    juce::var createSerializedVar(const SerializablePluginState& state)
    {
        auto serializedState = juce::DynamicObject::Ptr(new juce::DynamicObject());
        serializedState->setProperty("pluginName", state.pluginName);
        serializedState->setProperty("compensationEnabled", state.compensationEnabled);
        serializedState->setProperty("referenceChannel", state.referenceChannel);
        serializedState->setProperty("focusChannel", state.focusChannel);
        serializedState->setProperty("analysisThreshold", state.analysisThreshold);
        serializedState->setProperty("minimumConfidence", state.minimumConfidence);
        serializedState->setProperty("analysisWindowIndex", state.analysisWindowIndex);
        serializedState->setProperty("framesPerSecondIndex", state.framesPerSecondIndex);
        serializedState->setProperty("invertMeasuredPolarity", state.invertMeasuredPolarity);
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            serializedState->setProperty(getInvertChannelPolarityId(channel),
                                         state.invertPolarityByChannel[static_cast<size_t>(channel)]);
        }
        serializedState->setProperty("reverbRobust", state.reverbRobust);
        serializedState->setProperty("phaseAssistModeIndex", state.phaseAssistModeIndex);
        serializedState->setProperty("adaptiveFirEnabled", state.adaptiveFirEnabled);
        serializedState->setProperty("adaptiveFirModeIndex", state.adaptiveFirModeIndex);
        serializedState->setProperty("adaptiveFirMix", state.adaptiveFirMix);
        return juce::var(serializedState.get());
    }

    juce::Result parseSerializableState(const juce::var& parsedResult, SerializablePluginState& state)
    {
        const auto* object = parsedResult.getDynamicObject();
        if(object == nullptr) {
            return juce::Result::fail("Failed to parse plugin parameters from JSON");
        }

        state.pluginName = readPropertyOrDefault(object, "pluginName", JucePlugin_Name).toString();
        state.compensationEnabled = static_cast<bool>(readPropertyOrDefault(object, "compensationEnabled", true));
        state.referenceChannel = static_cast<int>(readPropertyOrDefault(object, "referenceChannel", 0));
        state.focusChannel = static_cast<int>(readPropertyOrDefault(object, "focusChannel", 1));
        state.analysisThreshold = static_cast<float>(double(readPropertyOrDefault(object, "analysisThreshold", 0.02)));
        state.minimumConfidence = static_cast<float>(double(readPropertyOrDefault(object, "minimumConfidence", 0.10)));
        state.analysisWindowIndex = static_cast<int>(readPropertyOrDefault(object, "analysisWindowIndex", 3));
        state.framesPerSecondIndex = static_cast<int>(readPropertyOrDefault(object, "framesPerSecondIndex", 1));
        state.invertMeasuredPolarity =
            static_cast<bool>(readPropertyOrDefault(object, "invertMeasuredPolarity", false));
        auto foundPerChannelInvertState = false;
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            const auto propertyId = juce::Identifier(getInvertChannelPolarityId(channel));
            if(object->hasProperty(propertyId)) {
                foundPerChannelInvertState = true;
            }

            state.invertPolarityByChannel[static_cast<size_t>(channel)] =
                static_cast<bool>(readPropertyOrDefault(object, propertyId, false));
        }

        if(! foundPerChannelInvertState && state.invertMeasuredPolarity) {
            const auto fallbackChannel = juce::jlimit(0, maximumSerializedChannels - 1, state.focusChannel);
            state.invertPolarityByChannel[static_cast<size_t>(fallbackChannel)] = true;
        }
        state.reverbRobust = static_cast<bool>(readPropertyOrDefault(object, "reverbRobust", false));
        state.phaseAssistModeIndex = static_cast<int>(readPropertyOrDefault(object, "phaseAssistModeIndex", 0));
        state.adaptiveFirEnabled = static_cast<bool>(readPropertyOrDefault(object, "adaptiveFirEnabled", false));
        state.adaptiveFirModeIndex = static_cast<int>(readPropertyOrDefault(object, "adaptiveFirModeIndex", 0));
        state.adaptiveFirMix = static_cast<float>(double(readPropertyOrDefault(object, "adaptiveFirMix", 0.35)));
        return juce::Result::ok();
    }

    juce::Result applyParameterValue(juce::AudioProcessorValueTreeState& parameters,
                                     juce::StringRef parameterId,
                                     float plainValue)
    {
        auto* parameter = parameters.getParameter(parameterId);
        if(parameter == nullptr) {
            return juce::Result::fail("Missing parameter: " + parameterId);
        }

        parameter->setValueNotifyingHost(parameter->convertTo0to1(plainValue));
        return juce::Result::ok();
    }

    juce::Result applyState(juce::AudioProcessorValueTreeState& parameters, const SerializablePluginState& state)
    {
        if(state.pluginName != JucePlugin_Name) {
            return juce::Result::fail("State belongs to a different plugin");
        }

        std::vector<juce::Result> results;
        results.reserve(13 + maximumSerializedChannels);
        results.push_back(
            applyParameterValue(parameters, compensationEnabledId, state.compensationEnabled ? 1.0f : 0.0f));
        results.push_back(
            applyParameterValue(parameters, referenceChannelId, static_cast<float>(state.referenceChannel)));
        results.push_back(applyParameterValue(parameters, focusChannelId, static_cast<float>(state.focusChannel)));
        results.push_back(applyParameterValue(parameters, analysisThresholdId, state.analysisThreshold));
        results.push_back(applyParameterValue(parameters, minimumConfidenceId, state.minimumConfidence));
        results.push_back(
            applyParameterValue(parameters, analysisWindowSizeId, static_cast<float>(state.analysisWindowIndex)));
        results.push_back(
            applyParameterValue(parameters, framesPerSecondId, static_cast<float>(state.framesPerSecondIndex)));
        results.push_back(
            applyParameterValue(parameters, invertMeasuredPolarityId, state.invertMeasuredPolarity ? 1.0f : 0.0f));
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            results.push_back(
                applyParameterValue(parameters,
                                    getInvertChannelPolarityId(channel),
                                    state.invertPolarityByChannel[static_cast<size_t>(channel)] ? 1.0f : 0.0f));
        }
        results.push_back(applyParameterValue(parameters, reverbRobustId, state.reverbRobust ? 1.0f : 0.0f));
        results.push_back(
            applyParameterValue(parameters, phaseAssistModeId, static_cast<float>(state.phaseAssistModeIndex)));
        results.push_back(
            applyParameterValue(parameters, adaptiveFirEnabledId, state.adaptiveFirEnabled ? 1.0f : 0.0f));
        results.push_back(
            applyParameterValue(parameters, adaptiveFirModeId, static_cast<float>(state.adaptiveFirModeIndex)));
        results.push_back(applyParameterValue(parameters, adaptiveFirMixId, state.adaptiveFirMix));

        for(const auto& result : results) {
            if(result.failed()) {
                return result;
            }
        }

        return juce::Result::ok();
    }
} // namespace

void JsonSerializer::serialize(const juce::AudioProcessorValueTreeState& parameters, juce::OutputStream& output)
{
    const auto stateToSerialize = createSerializableState(parameters);

    juce::JSON::writeToStream(
        output,
        createSerializedVar(stateToSerialize),
        juce::JSON::FormatOptions {}.withSpacing(juce::JSON::Spacing::multiLine).withMaxDecimalPlaces(4));
}

juce::Result JsonSerializer::deserialize(juce::InputStream& input, juce::AudioProcessorValueTreeState& parameters)
{
    juce::var parsedResult;
    const auto parseResult = juce::JSON::parse(input.readEntireStreamAsString(), parsedResult);
    if(parseResult.failed()) {
        return parseResult;
    }

    SerializablePluginState parsedState;
    const auto stateResult = parseSerializableState(parsedResult, parsedState);
    if(stateResult.failed()) {
        return stateResult;
    }

    return applyState(parameters, parsedState);
}

} // namespace didi_compensate
