#include "DidiCompensator/JsonSerializer.h"
#include "DidiCompensator/ParameterIds.h"
#include "DidiCompensator/ProductIdentity.h"
#include "DidiCompensator/processing/Options.h"

#include <juce_core/juce_core.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

#ifndef DIDICOMPENSATOR_PRODUCT_NAME
    #error "DIDICOMPENSATOR_PRODUCT_NAME must be defined by the DidiPersistence target"
#endif

namespace didi_compensator {
namespace {
    constexpr int currentStateVersion = 11;
    constexpr int thresholdStoredAsDbSinceStateVersion = 4;
    constexpr int adaptiveFirModeStoredAsOffAutoHoldSinceStateVersion = 4;
    constexpr int maximumSerializedChannels = JsonSerializer::maximumSerializedChannels;
    using SessionState = JsonSerializer::SessionState;
    constexpr auto focusChannelId = "focusChannel";
    constexpr auto invertMeasuredPolarityId = "invertMeasuredPolarity";
    constexpr auto appearanceModeId = "appearanceMode";
    constexpr auto stateVersionId = "stateVersion";
    constexpr auto channelAlignmentEnabledPrefix = "channelAlignmentEnabled";
    constexpr auto channelNamePrefix = "channelName";
    constexpr auto productName = DIDICOMPENSATOR_PRODUCT_NAME;

    // Decodes the container written by juce::AudioProcessor::copyXmlToBinary (magic number, little-endian
    // length, UTF-8 XML), exactly as juce::AudioProcessor::getXmlFromBinary in JUCE 8.0.13 does, so persistence
    // needs only juce_core. A processor test checks both decoders agree.
    auto getXmlFromBinary(const void* data, const int sizeInBytes) -> std::unique_ptr<juce::XmlElement>
    {
        constexpr juce::uint32 magicXmlNumber = 0x21324356;
        if(sizeInBytes > 8 && juce::ByteOrder::littleEndianInt(data) == magicXmlNumber) {
            const auto stringLength =
                static_cast<int>(juce::ByteOrder::littleEndianInt(juce::addBytesToPointer(data, 4)));
            if(stringLength > 0) {
                return juce::parseXML(juce::String::fromUTF8(static_cast<const char*>(data) + 8,
                                                             juce::jmin(sizeInBytes - 8, stringLength)));
            }
        }
        return {};
    }

    // A migration, not a bound: normalizeRestoredParameters() clamps the result to the parameter range.
    auto legacyAnalysisThresholdGainToDb(float legacyGain) noexcept -> float
    {
        const auto minimumGain = juce::Decibels::decibelsToGain(processing::minimumAnalysisThresholdDb);
        const auto clampedGain = std::max(minimumGain, legacyGain);
        return juce::Decibels::gainToDecibels(clampedGain, processing::minimumAnalysisThresholdDb);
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

    auto migrateLegacyAdaptiveFirModeIndex(bool legacyEnabled, int legacyModeIndex) noexcept -> int
    {
        if(! legacyEnabled) {
            return 0;
        }

        return legacyModeIndex <= 0 ? 1 : 2;
    }

    // Rounds like juce::roundToInt but saturates instead of wrapping, so an out-of-range legacy value still lands
    // on the matching end of the host parameter's range.
    auto saturatingRoundToInt(float value) noexcept -> int
    {
        return juce::roundToInt(juce::jlimit(static_cast<double>(std::numeric_limits<int>::min()),
                                             static_cast<double>(std::numeric_limits<int>::max()),
                                             static_cast<double>(value)));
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

    auto createSerializedVar(const SessionState& session) -> juce::var
    {
        const auto& parameters = session.parameters;
        auto serializedState = juce::DynamicObject::Ptr(new juce::DynamicObject());
        serializedState->setProperty(stateVersionId, currentStateVersion);
        serializedState->setProperty("productId", product_identity::id);
        serializedState->setProperty("pluginName", productName);
        serializedState->setProperty(parameter_ids::compensationEnabled, parameters.compensationEnabled);
        serializedState->setProperty(parameter_ids::referenceChannel, parameters.referenceChannel);
        serializedState->setProperty(parameter_ids::analysisThreshold, parameters.analysisThreshold);
        serializedState->setProperty(parameter_ids::minimumConfidence, parameters.minimumConfidence);
        serializedState->setProperty("analysisWindowIndex", parameters.analysisWindowIndex);
        serializedState->setProperty("lookaheadIndex", parameters.lookaheadIndex);
        serializedState->setProperty("trackingResponseIndex", parameters.trackingResponseIndex);
        serializedState->setProperty("framesPerSecondIndex", parameters.framesPerSecondIndex);
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            serializedState->setProperty(parameter_ids::invertChannelPolarity(channel),
                                         parameters.invertPolarityByChannel[static_cast<size_t>(channel)]);
            serializedState->setProperty(parameter_ids::channelPostGain(channel),
                                         parameters.postGainDbByChannel[static_cast<size_t>(channel)]);
        }
        serializedState->setProperty("phaseAssistModeIndex", parameters.phaseAssistModeIndex);
        serializedState->setProperty(parameter_ids::adaptiveFirEnabled, parameters.adaptiveFirModeIndex != 0);
        serializedState->setProperty("adaptiveFirModeIndex", parameters.adaptiveFirModeIndex);
        serializedState->setProperty("adaptiveFirTapCountIndex", parameters.adaptiveFirTapCountIndex);
        serializedState->setProperty(parameter_ids::adaptiveFirMix, parameters.adaptiveFirMix);
        serializedState->setProperty(parameter_ids::adaptiveFirIntensity, parameters.adaptiveFirIntensity);
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            serializedState->setProperty(getChannelAlignmentEnabledId(channel),
                                         session.channelAlignmentEnabled[static_cast<size_t>(channel)]);
            serializedState->setProperty(getChannelNameId(channel), session.channelNames[static_cast<size_t>(channel)]);
        }
        serializedState->setProperty(appearanceModeId, appearanceModeToStorageCode(session.appearanceMode));
        const auto& calibration = session.calibration;
        if(dsp::AdaptiveFirFilter::isValidCalibration(calibration)
           && calibration.taps == processing::adaptiveFirTapsForIndex(parameters.adaptiveFirTapCountIndex)) {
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

    auto parseSessionState(const juce::var& parsedResult, SessionState& session) -> juce::Result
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
        const auto pluginName = readPropertyOrDefault(object, "pluginName", productName).toString();
        if(hasProductId
               ? object->getProperty("productId").toString() != product_identity::id
               : (stateVersion >= 8 || (pluginName != productName && pluginName != product_identity::legacyName))) {
            return juce::Result::fail("State belongs to a different plugin");
        }

        auto& parameters = session.parameters;
        const SessionState::Parameters defaults;
        parameters.compensationEnabled = static_cast<bool>(
            readPropertyOrDefault(object, parameter_ids::compensationEnabled, defaults.compensationEnabled));
        parameters.referenceChannel =
            static_cast<int>(readPropertyOrDefault(object, parameter_ids::referenceChannel, defaults.referenceChannel));
        const auto focusChannel = static_cast<int>(readPropertyOrDefault(object, focusChannelId, 1));
        const auto storedThreshold = static_cast<float>(
            double(readPropertyOrDefault(object, parameter_ids::analysisThreshold, defaults.analysisThreshold)));
        parameters.analysisThreshold = stateVersion >= thresholdStoredAsDbSinceStateVersion
                                           ? storedThreshold
                                           : legacyAnalysisThresholdGainToDb(storedThreshold);
        parameters.minimumConfidence = static_cast<float>(
            double(readPropertyOrDefault(object, parameter_ids::minimumConfidence, defaults.minimumConfidence)));
        parameters.analysisWindowIndex =
            static_cast<int>(readPropertyOrDefault(object, "analysisWindowIndex", defaults.analysisWindowIndex));
        parameters.lookaheadIndex =
            static_cast<int>(readPropertyOrDefault(object, "lookaheadIndex", defaults.lookaheadIndex));
        parameters.trackingResponseIndex =
            static_cast<int>(readPropertyOrDefault(object, "trackingResponseIndex", defaults.trackingResponseIndex));
        parameters.framesPerSecondIndex =
            static_cast<int>(readPropertyOrDefault(object, "framesPerSecondIndex", defaults.framesPerSecondIndex));
        const auto invertMeasuredPolarity =
            static_cast<bool>(readPropertyOrDefault(object, invertMeasuredPolarityId, false));
        auto foundPerChannelInvertState = false;
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            const auto propertyId = juce::Identifier(parameter_ids::invertChannelPolarity(channel));
            if(object->hasProperty(propertyId)) {
                foundPerChannelInvertState = true;
            }

            parameters.invertPolarityByChannel[static_cast<size_t>(channel)] =
                static_cast<bool>(readPropertyOrDefault(object, propertyId, false));
            parameters.postGainDbByChannel[static_cast<size_t>(channel)] = static_cast<float>(
                double(readPropertyOrDefault(object,
                                             parameter_ids::channelPostGain(channel),
                                             defaults.postGainDbByChannel[static_cast<size_t>(channel)])));
        }

        if(! foundPerChannelInvertState && invertMeasuredPolarity) {
            const auto fallbackChannel = juce::jlimit(0, maximumSerializedChannels - 1, focusChannel);
            parameters.invertPolarityByChannel[static_cast<size_t>(fallbackChannel)] = true;
        }
        parameters.phaseAssistModeIndex =
            static_cast<int>(readPropertyOrDefault(object, "phaseAssistModeIndex", defaults.phaseAssistModeIndex));
        const auto legacyAdaptiveFirEnabled =
            static_cast<bool>(readPropertyOrDefault(object, parameter_ids::adaptiveFirEnabled, false));
        parameters.adaptiveFirModeIndex =
            static_cast<int>(readPropertyOrDefault(object, "adaptiveFirModeIndex", defaults.adaptiveFirModeIndex));
        if(stateVersion < adaptiveFirModeStoredAsOffAutoHoldSinceStateVersion) {
            parameters.adaptiveFirModeIndex =
                migrateLegacyAdaptiveFirModeIndex(legacyAdaptiveFirEnabled, parameters.adaptiveFirModeIndex);
        }
        parameters.adaptiveFirEnabled = parameters.adaptiveFirModeIndex != 0;
        parameters.adaptiveFirTapCountIndex = static_cast<int>(
            readPropertyOrDefault(object, "adaptiveFirTapCountIndex", defaults.adaptiveFirTapCountIndex));
        parameters.adaptiveFirMix = static_cast<float>(
            double(readPropertyOrDefault(object, parameter_ids::adaptiveFirMix, defaults.adaptiveFirMix)));
        parameters.adaptiveFirIntensity = static_cast<float>(
            double(readPropertyOrDefault(object, parameter_ids::adaptiveFirIntensity, defaults.adaptiveFirIntensity)));
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            session.channelAlignmentEnabled[static_cast<size_t>(channel)] =
                static_cast<bool>(readPropertyOrDefault(object, getChannelAlignmentEnabledId(channel), true));
            session.channelNames[static_cast<size_t>(channel)] =
                readPropertyOrDefault(object, getChannelNameId(channel), juce::String {}).toString();
        }
        session.hasAppearanceMode = object->hasProperty(appearanceModeId);
        session.appearanceMode =
            parseAppearanceMode(readPropertyOrDefault(object, appearanceModeId, "dark").toString());
        if(object->hasProperty("firCalibration")) {
            const auto value = object->getProperty("firCalibration");
            auto& calibration = session.calibration;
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
            if(calibration.taps != processing::adaptiveFirTapsForIndex(parameters.adaptiveFirTapCountIndex))
                return juce::Result::fail("FIR calibration does not match the selected tap count");
            if(! dsp::AdaptiveFirFilter::isValidCalibration(calibration))
                return juce::Result::fail("Invalid FIR calibration bounds");
        }
        return juce::Result::ok();
    }

    auto defaultParameterValue(const juce::String& parameterId) -> float
    {
        auto defaultValue = 0.0f;
        JsonSerializer::visitParameters(SessionState::Parameters {}, [&](const juce::String& id, float plainValue) {
            if(id == parameterId)
                defaultValue = plainValue;
        });
        return defaultValue;
    }

    // Legacy APVTS XML, decoded as the pre-JSON processor restored it. It migrated the first analysisThreshold
    // child (legacy gain) and the last adaptiveFirMode child (with the last adaptiveFirEnabled flag) in place, then
    // JUCE's setNewState applied every child in document order: a value attribute sets the parameter, a missing
    // one sets its default, and a parameter without a child gets its default. Starts from the current session,
    // clears the calibration and keeps names, enables and appearance.
    auto restoreLegacyXml(const juce::XmlElement& xml, const SessionState& current) -> SessionState
    {
        auto restored = current;
        restored.parameters = SessionState::Parameters {};
        restored.calibration = {};
        restored.hasAppearanceMode = false;

        const auto storedValue = [](const juce::XmlElement& child) {
            return static_cast<float>(child.getDoubleAttribute("value"));
        };
        const juce::XmlElement* legacyThresholdChild = nullptr;
        const juce::XmlElement* legacyFirModeChild = nullptr;
        auto legacyFirEnabled = false;
        for(const auto* child : xml.getChildIterator()) {
            const auto parameterId = child->getStringAttribute("id");
            if(parameterId == parameter_ids::analysisThreshold && legacyThresholdChild == nullptr) {
                legacyThresholdChild = child;
            } else if(parameterId == parameter_ids::adaptiveFirMode) {
                legacyFirModeChild = child;
            } else if(parameterId == parameter_ids::adaptiveFirEnabled) {
                legacyFirEnabled = storedValue(*child) >= 0.5f;
            }
        }

        for(const auto* child : xml.getChildIterator()) {
            const auto parameterId = child->getStringAttribute("id");
            auto value = 0.0f;
            if(child == legacyThresholdChild) {
                value = legacyAnalysisThresholdGainToDb(storedValue(*child));
            } else if(child == legacyFirModeChild) {
                // juce::roundToInt, not the saturating form, as the base did: a huge legacy index then wraps
                // and migrates exactly as it did before (4294967296 wraps to 0, so enabled means Auto).
                value = static_cast<float>(
                    migrateLegacyAdaptiveFirModeIndex(legacyFirEnabled, juce::roundToInt(storedValue(*child))));
            } else if(child->hasAttribute("value")) {
                value = storedValue(*child);
            } else {
                value = defaultParameterValue(parameterId);
            }
            JsonSerializer::setParameter(restored.parameters, parameterId, value); // ignores unknown IDs
        }
        return restored;
    }

    // The restored-session contract in JsonSerializer.h: one clamp to every host parameter's domain, applied by
    // both restore paths after all migrations and derivations. Never snaps to the parameter step.
    void normalizeRestoredParameters(SessionState::Parameters& parameters) noexcept
    {
        const auto clampIndex = [](int& index, int maximumIndex) { index = std::clamp(index, 0, maximumIndex); };
        clampIndex(parameters.referenceChannel, processing::maximumSupportedChannelCount - 1);
        clampIndex(parameters.analysisWindowIndex, processing::maximumAnalysisWindowIndex);
        clampIndex(parameters.lookaheadIndex, processing::maximumLookaheadIndex);
        clampIndex(parameters.trackingResponseIndex, processing::maximumTrackingResponseIndex);
        clampIndex(parameters.framesPerSecondIndex, processing::maximumFramesPerSecondIndex);
        clampIndex(parameters.phaseAssistModeIndex, processing::maximumPhaseAssistModeIndex);
        clampIndex(parameters.adaptiveFirModeIndex, processing::maximumAdaptiveFirModeIndex);
        clampIndex(parameters.adaptiveFirTapCountIndex, processing::maximumAdaptiveFirTapIndex);
        // std::clamp keeps a NaN, which only legacy XML can carry, as NaN: the host parameter stores it too.
        parameters.analysisThreshold = processing::analysisThresholdRangeDb.clamp(parameters.analysisThreshold);
        parameters.minimumConfidence = processing::minimumConfidenceRange.clamp(parameters.minimumConfidence);
        parameters.adaptiveFirMix = processing::adaptiveFirMixRange.clamp(parameters.adaptiveFirMix);
        parameters.adaptiveFirIntensity = processing::adaptiveFirIntensityRange.clamp(parameters.adaptiveFirIntensity);
        for(auto& gainDb : parameters.postGainDbByChannel)
            gainDb = processing::channelPostGainRangeDb.clamp(gainDb);
    }
} // namespace

void JsonSerializer::serialize(const SessionState& session, juce::OutputStream& output)
{
    juce::JSON::writeToStream(
        output,
        createSerializedVar(session),
        juce::JSON::FormatOptions {}.withSpacing(juce::JSON::Spacing::multiLine).withMaxDecimalPlaces(9));
}

auto JsonSerializer::deserialize(const void* data, size_t sizeInBytes, SessionState& session) -> juce::Result
{
    juce::MemoryInputStream input {data, sizeInBytes, false};
    juce::var parsedResult;
    const auto parseResult = juce::JSON::parse(input.readEntireStreamAsString(), parsedResult);
    if(parseResult.failed()) {
        if(const auto xmlState = getXmlFromBinary(data, static_cast<int>(sizeInBytes));
           xmlState != nullptr && xmlState->hasTagName(parameterTreeType)) {
            auto restored = restoreLegacyXml(*xmlState, session);
            normalizeRestoredParameters(restored.parameters);
            session = std::move(restored);
            return juce::Result::ok();
        }
        return parseResult;
    }

    SessionState parsedSession;
    const auto stateResult = parseSessionState(parsedResult, parsedSession);
    if(stateResult.failed()) {
        return stateResult;
    }

    normalizeRestoredParameters(parsedSession.parameters);
    session = std::move(parsedSession);
    return juce::Result::ok();
}

void JsonSerializer::visitParameters(
    const SessionState::Parameters& parameters,
    const std::function<void(const juce::String& parameterId, float plainValue)>& visitor)
{
    visitor(parameter_ids::compensationEnabled, parameters.compensationEnabled ? 1.0f : 0.0f);
    visitor(parameter_ids::referenceChannel, static_cast<float>(parameters.referenceChannel));
    visitor(parameter_ids::analysisThreshold, parameters.analysisThreshold);
    visitor(parameter_ids::minimumConfidence, parameters.minimumConfidence);
    visitor(parameter_ids::analysisWindowSize, static_cast<float>(parameters.analysisWindowIndex));
    visitor(parameter_ids::lookahead, static_cast<float>(parameters.lookaheadIndex));
    visitor(parameter_ids::trackingResponse, static_cast<float>(parameters.trackingResponseIndex));
    visitor(parameter_ids::framesPerSecond, static_cast<float>(parameters.framesPerSecondIndex));
    for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
        visitor(parameter_ids::invertChannelPolarity(channel),
                parameters.invertPolarityByChannel[static_cast<size_t>(channel)] ? 1.0f : 0.0f);
        visitor(parameter_ids::channelPostGain(channel), parameters.postGainDbByChannel[static_cast<size_t>(channel)]);
    }
    visitor(parameter_ids::phaseAssistMode, static_cast<float>(parameters.phaseAssistModeIndex));
    visitor(parameter_ids::adaptiveFirEnabled, parameters.adaptiveFirEnabled ? 1.0f : 0.0f);
    visitor(parameter_ids::adaptiveFirMode, static_cast<float>(parameters.adaptiveFirModeIndex));
    visitor(parameter_ids::adaptiveFirTapCount, static_cast<float>(parameters.adaptiveFirTapCountIndex));
    visitor(parameter_ids::adaptiveFirMix, parameters.adaptiveFirMix);
    visitor(parameter_ids::adaptiveFirIntensity, parameters.adaptiveFirIntensity);
}

auto JsonSerializer::setParameter(SessionState::Parameters& parameters, juce::StringRef parameterId, float plainValue)
    -> bool
{
    const juce::String id {parameterId};
    const auto is = [&id](const char* expected) { return id == expected; };
    const auto asBool = plainValue >= 0.5f;
    const auto asIndex = saturatingRoundToInt(plainValue);

    if(is(parameter_ids::compensationEnabled)) {
        parameters.compensationEnabled = asBool;
    } else if(is(parameter_ids::referenceChannel)) {
        parameters.referenceChannel = asIndex;
    } else if(is(parameter_ids::analysisThreshold)) {
        parameters.analysisThreshold = plainValue;
    } else if(is(parameter_ids::minimumConfidence)) {
        parameters.minimumConfidence = plainValue;
    } else if(is(parameter_ids::analysisWindowSize)) {
        parameters.analysisWindowIndex = asIndex;
    } else if(is(parameter_ids::lookahead)) {
        parameters.lookaheadIndex = asIndex;
    } else if(is(parameter_ids::trackingResponse)) {
        parameters.trackingResponseIndex = asIndex;
    } else if(is(parameter_ids::framesPerSecond)) {
        parameters.framesPerSecondIndex = asIndex;
    } else if(is(parameter_ids::phaseAssistMode)) {
        parameters.phaseAssistModeIndex = asIndex;
    } else if(is(parameter_ids::adaptiveFirEnabled)) {
        parameters.adaptiveFirEnabled = asBool;
    } else if(is(parameter_ids::adaptiveFirMode)) {
        parameters.adaptiveFirModeIndex = asIndex;
    } else if(is(parameter_ids::adaptiveFirTapCount)) {
        parameters.adaptiveFirTapCountIndex = asIndex;
    } else if(is(parameter_ids::adaptiveFirMix)) {
        parameters.adaptiveFirMix = plainValue;
    } else if(is(parameter_ids::adaptiveFirIntensity)) {
        parameters.adaptiveFirIntensity = plainValue;
    } else {
        for(int channel = 0; channel < maximumSerializedChannels; ++channel) {
            if(id == parameter_ids::invertChannelPolarity(channel)) {
                parameters.invertPolarityByChannel[static_cast<size_t>(channel)] = asBool;
                return true;
            }
            if(id == parameter_ids::channelPostGain(channel)) {
                parameters.postGainDbByChannel[static_cast<size_t>(channel)] = plainValue;
                return true;
            }
        }
        return false;
    }
    return true;
}

} // namespace didi_compensator
