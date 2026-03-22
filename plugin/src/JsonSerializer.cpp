#include "DidiCompensate/JsonSerializer.h"

#include <juce_core/juce_core.h>

#include <array>
#include <string>

namespace audio_plugin {
namespace {
    constexpr auto compensationEnabledId = "compensationEnabled";
    constexpr auto referenceChannelId = "referenceChannel";
    constexpr auto analysisThresholdId = "analysisThreshold";
    constexpr auto minimumConfidenceId = "minimumConfidence";
    constexpr auto analysisWindowSizeId = "analysisWindowSize";
    constexpr auto framesPerSecondId = "framesPerSecond";
    constexpr auto invertMeasuredPolarityId = "invertMeasuredPolarity";
    constexpr auto reverbRobustId = "reverbRobust";

    struct SerializablePluginState {
        std::string pluginName {JucePlugin_Name};
        bool compensationEnabled {true};
        int referenceChannel {0};
        float analysisThreshold {0.02f};
        float minimumConfidence {0.10f};
        int analysisWindowIndex {3};
        int framesPerSecondIndex {1};
        bool invertMeasuredPolarity {false};
        bool reverbRobust {false};

        static constexpr int marshallingVersion = 1;

        template <typename Archive, typename T>
        static void serialise(Archive& archive, T& state)
        {
            using namespace juce;
            archive(named("pluginName", state.pluginName),
                    named("compensationEnabled", state.compensationEnabled),
                    named("referenceChannel", state.referenceChannel),
                    named("analysisThreshold", state.analysisThreshold),
                    named("minimumConfidence", state.minimumConfidence),
                    named("analysisWindowIndex", state.analysisWindowIndex),
                    named("framesPerSecondIndex", state.framesPerSecondIndex),
                    named("invertMeasuredPolarity", state.invertMeasuredPolarity),
                    named("reverbRobust", state.reverbRobust));
        }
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
        state.analysisThreshold = readFloatParameter(parameters, analysisThresholdId, 0.02f);
        state.minimumConfidence = readFloatParameter(parameters, minimumConfidenceId, 0.10f);
        state.analysisWindowIndex = juce::roundToInt(readFloatParameter(parameters, analysisWindowSizeId, 3.0f));
        state.framesPerSecondIndex = juce::roundToInt(readFloatParameter(parameters, framesPerSecondId, 1.0f));
        state.invertMeasuredPolarity = readFloatParameter(parameters, invertMeasuredPolarityId, 0.0f) >= 0.5f;
        state.reverbRobust = readFloatParameter(parameters, reverbRobustId, 0.0f) >= 0.5f;
        return state;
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

        const std::array<juce::Result, 8> results {
            applyParameterValue(parameters, compensationEnabledId, state.compensationEnabled ? 1.0f : 0.0f),
            applyParameterValue(parameters, referenceChannelId, static_cast<float>(state.referenceChannel)),
            applyParameterValue(parameters, analysisThresholdId, state.analysisThreshold),
            applyParameterValue(parameters, minimumConfidenceId, state.minimumConfidence),
            applyParameterValue(parameters, analysisWindowSizeId, static_cast<float>(state.analysisWindowIndex)),
            applyParameterValue(parameters, framesPerSecondId, static_cast<float>(state.framesPerSecondIndex)),
            applyParameterValue(parameters, invertMeasuredPolarityId, state.invertMeasuredPolarity ? 1.0f : 0.0f),
            applyParameterValue(parameters, reverbRobustId, state.reverbRobust ? 1.0f : 0.0f),
        };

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
    const auto json = juce::ToVar::convert(stateToSerialize);
    if(! json.has_value()) {
        return;
    }

    juce::JSON::writeToStream(
        output,
        *json,
        juce::JSON::FormatOptions {}.withSpacing(juce::JSON::Spacing::multiLine).withMaxDecimalPlaces(4));
}

juce::Result JsonSerializer::deserialize(juce::InputStream& input, juce::AudioProcessorValueTreeState& parameters)
{
    juce::var parsedResult;
    const auto parseResult = juce::JSON::parse(input.readEntireStreamAsString(), parsedResult);
    if(parseResult.failed()) {
        return parseResult;
    }

    const auto parsedState = juce::FromVar::convert<SerializablePluginState>(parsedResult);
    if(! parsedState.has_value()) {
        return juce::Result::fail("Failed to parse plugin parameters from JSON");
    }

    return applyState(parameters, *parsedState);
}

} // namespace audio_plugin
