// Tests the pure JsonSerializer directly on SessionState values and on the JSON fixture files.
#include "DidiCompensator/JsonSerializer.h"
#include "DidiCompensator/ParameterIds.h"
#include "DidiCompensator/PluginProcessor.h"
#include "DidiCompensator/processing/Options.h"
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <initializer_list>
#include <limits>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace {
using didi_compensator::AppearanceMode;
using didi_compensator::JsonSerializer;
using State = JsonSerializer::SessionState;
namespace ids = didi_compensator::parameter_ids;

constexpr auto productJson = R"({"stateVersion":11,"productId":"com.didisounds.didicompensate"})";

auto calibrationFor(int taps) -> didi_compensator::dsp::AdaptiveFirFilter::Calibration
{
    didi_compensator::dsp::AdaptiveFirFilter::Calibration calibration;
    calibration.learned[0] = calibration.applied[0] = 1.0f;
    calibration.sampleRate = 48000.0;
    calibration.reference = 0;
    calibration.target = 1;
    calibration.taps = taps;
    calibration.valid = true;
    return calibration;
}

auto nonDefaultState() -> State
{
    State state;
    auto& p = state.parameters;
    p.compensationEnabled = false;
    p.referenceChannel = 2;
    p.analysisThreshold = -50.5f;
    p.minimumConfidence = 0.55f;
    p.analysisWindowIndex = 1;
    p.lookaheadIndex = 4;
    p.trackingResponseIndex = 3;
    p.framesPerSecondIndex = 3;
    for(size_t i = 0; i < p.invertPolarityByChannel.size(); ++i) {
        p.invertPolarityByChannel[i] = true;
        p.postGainDbByChannel[i] = (i % 2 == 0 ? -1.5f : 2.5f) - static_cast<float>(i) * 0.25f;
        state.channelNames[i] = "Name " + juce::String(static_cast<int>(i) + 1);
        state.channelAlignmentEnabled[i] = false;
    }
    p.phaseAssistModeIndex = 2;
    p.adaptiveFirEnabled = true;
    p.adaptiveFirModeIndex = 1;
    p.adaptiveFirTapCountIndex = 1;
    p.adaptiveFirMix = 0.6f;
    p.adaptiveFirIntensity = 0.8f;
    state.appearanceMode = AppearanceMode::system;
    state.calibration = calibrationFor(48);
    return state;
}

void expectSameParameters(const State::Parameters& a, const State::Parameters& b)
{
    CHECK(a.compensationEnabled == b.compensationEnabled);
    CHECK(a.referenceChannel == b.referenceChannel);
    CHECK(a.analysisThreshold == doctest::Approx(b.analysisThreshold));
    CHECK(a.minimumConfidence == doctest::Approx(b.minimumConfidence));
    CHECK(a.analysisWindowIndex == b.analysisWindowIndex);
    CHECK(a.lookaheadIndex == b.lookaheadIndex);
    CHECK(a.trackingResponseIndex == b.trackingResponseIndex);
    CHECK(a.framesPerSecondIndex == b.framesPerSecondIndex);
    CHECK(a.phaseAssistModeIndex == b.phaseAssistModeIndex);
    CHECK(a.adaptiveFirEnabled == b.adaptiveFirEnabled);
    CHECK(a.adaptiveFirModeIndex == b.adaptiveFirModeIndex);
    CHECK(a.adaptiveFirTapCountIndex == b.adaptiveFirTapCountIndex);
    CHECK(a.adaptiveFirMix == doctest::Approx(b.adaptiveFirMix));
    CHECK(a.adaptiveFirIntensity == doctest::Approx(b.adaptiveFirIntensity));
    for(size_t i = 0; i < a.invertPolarityByChannel.size(); ++i) {
        CAPTURE(i);
        CHECK(a.invertPolarityByChannel[i] == b.invertPolarityByChannel[i]);
        CHECK(a.postGainDbByChannel[i] == doctest::Approx(b.postGainDbByChannel[i]));
    }
}

// Compares every field except hasAppearanceMode, which callers assert on their own.
void expectSameSession(const State& a, const State& b)
{
    expectSameParameters(a.parameters, b.parameters);
    for(size_t i = 0; i < a.channelNames.size(); ++i) {
        CAPTURE(i);
        CHECK(a.channelNames[i] == b.channelNames[i]);
        CHECK(a.channelAlignmentEnabled[i] == b.channelAlignmentEnabled[i]);
    }
    CHECK(a.appearanceMode == b.appearanceMode);
    CHECK(a.calibration.valid == b.calibration.valid);
    CHECK(a.calibration.taps == b.calibration.taps);
    CHECK(a.calibration.reference == b.calibration.reference);
    CHECK(a.calibration.target == b.calibration.target);
    CHECK(a.calibration.sampleRate == doctest::Approx(b.calibration.sampleRate));
    for(size_t i = 0; i < a.calibration.learned.size(); ++i) {
        CAPTURE(i);
        CHECK(a.calibration.learned[i] == doctest::Approx(b.calibration.learned[i]));
        CHECK(a.calibration.applied[i] == doctest::Approx(b.calibration.applied[i]));
    }
}

auto serializeToString(const State& state) -> juce::String
{
    juce::MemoryOutputStream output;
    JsonSerializer::serialize(state, output);
    return output.toString();
}

auto parse(const juce::String& text, State& state) -> juce::Result
{
    const auto utf8 = text.toUTF8();
    return JsonSerializer::deserialize(utf8.getAddress(), utf8.sizeInBytes() - 1, state);
}

auto fixture(const char* name) -> juce::File
{
    return juce::File(SESSION_FIXTURE_DIR).getChildFile(name);
}

auto parseFixture(const char* name, State& state) -> juce::Result
{
    const auto file = fixture(name);
    REQUIRE(file.existsAsFile());
    juce::MemoryBlock bytes;
    REQUIRE(file.loadFileAsData(bytes));
    return JsonSerializer::deserialize(bytes.getData(), bytes.getSize(), state);
}

// Serializes `state`, lets `edit` modify the top-level or calibration object, and returns the JSON text.
template <typename Edit>
auto editedJson(const State& state, Edit&& edit) -> juce::String
{
    auto json = juce::JSON::parse(serializeToString(state));
    REQUIRE(json.isObject());
    edit(json);
    return juce::JSON::toString(json);
}

auto visitAll(const State::Parameters& parameters) -> std::vector<std::pair<juce::String, float>>
{
    std::vector<std::pair<juce::String, float>> visited;
    JsonSerializer::visitParameters(
        parameters, [&visited](const juce::String& id, float value) { visited.emplace_back(id, value); });
    return visited;
}

auto visitedValue(const State::Parameters& parameters, const char* parameterId) -> float
{
    for(const auto& [id, value] : visitAll(parameters)) {
        if(id == parameterId)
            return value;
    }
    FAIL("parameter not visited: " << parameterId);
    return 0.0f;
}

// Builds legacy APVTS XML; a null value leaves out the value attribute.
auto legacyXml(std::initializer_list<std::pair<const char*, const char*>> children) -> juce::MemoryBlock
{
    juce::XmlElement root {"Parameters"};
    for(const auto& [id, value] : children) {
        auto* child = root.createNewChildElement("PARAM");
        child->setAttribute("id", id);
        if(value != nullptr)
            child->setAttribute("value", value);
    }
    juce::MemoryBlock bytes;
    juce::AudioProcessor::copyXmlToBinary(root, bytes);
    return bytes;
}

auto restoreLegacyXml(std::initializer_list<std::pair<const char*, const char*>> children) -> State
{
    const auto bytes = legacyXml(children);
    auto session = nonDefaultState();
    REQUIRE(JsonSerializer::deserialize(bytes.getData(), bytes.getSize(), session).wasOk());
    return session;
}
} // namespace

TEST_CASE("session serializer: round trip of a fully non-default session")
{
    const auto source = nonDefaultState();
    State restored;
    REQUIRE(parse(serializeToString(source), restored).wasOk());
    expectSameSession(source, restored);
    CHECK(restored.hasAppearanceMode);
}

TEST_CASE("session serializer: golden v11 fixture is reproduced byte for byte")
{
    const auto file = fixture("didicompensate-v11.json");
    REQUIRE(file.existsAsFile());
    State state;
    REQUIRE(parseFixture("didicompensate-v11.json", state).wasOk());
    CHECK(serializeToString(state).trimEnd() == file.loadFileAsString().trimEnd());
}

TEST_CASE("session serializer: legacy JSON fixtures parse to the migrated values")
{
    SUBCASE("v1 unversioned")
    {
        State state;
        REQUIRE(parseFixture("didicompensate-v1-unversioned.json", state).wasOk());
        CHECK(state.parameters.analysisThreshold == doctest::Approx(-27.96f).epsilon(0.001));
        for(size_t i = 0; i < state.parameters.invertPolarityByChannel.size(); ++i) {
            CAPTURE(i);
            CHECK(state.parameters.invertPolarityByChannel[i] == (i == 2));
            CHECK(state.channelAlignmentEnabled[i]);
            CHECK(state.channelNames[i].isEmpty());
        }
        CHECK(state.parameters.adaptiveFirModeIndex == 2);
        CHECK_FALSE(state.hasAppearanceMode);
        CHECK(state.parameters.lookaheadIndex == 0);
        CHECK(state.parameters.trackingResponseIndex == 1);
    }
    SUBCASE("v3")
    {
        State state;
        REQUIRE(parseFixture("didicompensate-v3.json", state).wasOk());
        CHECK(state.parameters.analysisThreshold == doctest::Approx(-20.0f));
        for(size_t i = 0; i < state.parameters.invertPolarityByChannel.size(); ++i) {
            CAPTURE(i);
            CHECK(state.parameters.invertPolarityByChannel[i] == (i == 0));
        }
        CHECK(state.parameters.adaptiveFirModeIndex == 0);
        CHECK(state.parameters.adaptiveFirTapCountIndex == 2);
        CHECK(state.channelNames[0] == "  Lav  ");
        CHECK(state.appearanceMode == AppearanceMode::system);
    }
    SUBCASE("v7")
    {
        State state;
        REQUIRE(parseFixture("didicompensate-v7.json", state).wasOk());
        CHECK(state.parameters.lookaheadIndex == 0);
        CHECK(state.parameters.trackingResponseIndex == 1);
        CHECK(state.appearanceMode == AppearanceMode::light);
        CHECK(state.hasAppearanceMode);
        CHECK_FALSE(state.channelAlignmentEnabled[1]);
        CHECK(state.parameters.adaptiveFirTapCountIndex == 3);
    }
    SUBCASE("v9")
    {
        State state;
        REQUIRE(parseFixture("didicompensate-v9.json", state).wasOk());
        CHECK(state.parameters.lookaheadIndex == 0);
        CHECK(state.parameters.trackingResponseIndex == 1);
        CHECK(state.calibration.valid);
        CHECK(state.calibration.taps == 24);
    }
    SUBCASE("v10")
    {
        State state;
        REQUIRE(parseFixture("didicompensate-v10.json", state).wasOk());
        CHECK(state.parameters.lookaheadIndex == 2);
        CHECK(state.parameters.trackingResponseIndex == 1);
        CHECK_FALSE(state.calibration.valid);
    }
}

TEST_CASE("session serializer: legacy XML child without a value attribute restores the default")
{
    juce::XmlElement root {"Parameters"};
    for(const auto* id : {ids::compensationEnabled,
                          ids::minimumConfidence,
                          ids::analysisWindowSize,
                          ids::framesPerSecond,
                          ids::trackingResponse,
                          ids::adaptiveFirMix,
                          ids::analysisThreshold,
                          ids::adaptiveFirMode}) {
        root.createNewChildElement("PARAM")->setAttribute("id", id);
    }
    auto* enabled = root.createNewChildElement("PARAM");
    enabled->setAttribute("id", ids::adaptiveFirEnabled);
    enabled->setAttribute("value", 1.0);

    juce::MemoryBlock bytes;
    juce::AudioProcessor::copyXmlToBinary(root, bytes);

    auto session = nonDefaultState();
    REQUIRE(JsonSerializer::deserialize(bytes.getData(), bytes.getSize(), session).wasOk());

    const State::Parameters defaults;
    CHECK(session.parameters.compensationEnabled == defaults.compensationEnabled);
    CHECK(session.parameters.minimumConfidence == doctest::Approx(defaults.minimumConfidence));
    CHECK(session.parameters.analysisWindowIndex == defaults.analysisWindowIndex);
    CHECK(session.parameters.framesPerSecondIndex == defaults.framesPerSecondIndex);
    CHECK(session.parameters.trackingResponseIndex == defaults.trackingResponseIndex);
    CHECK(session.parameters.adaptiveFirMix == doctest::Approx(defaults.adaptiveFirMix));
    CHECK(session.parameters.analysisThreshold
          == doctest::Approx(didi_compensator::processing::minimumAnalysisThresholdDb));
    CHECK(session.parameters.adaptiveFirModeIndex == 1);
}

TEST_CASE("session serializer: legacy XML adaptiveFirEnabled without a mode child keeps the host flag")
{
    const auto session = restoreLegacyXml({{ids::adaptiveFirEnabled, "1"}});
    CHECK(visitedValue(session.parameters, ids::adaptiveFirEnabled) == doctest::Approx(1.0f)); // as written
    CHECK(session.parameters.adaptiveFirModeIndex == 0); // no mode child: default Off, nothing to migrate

    const auto savedText = serializeToString(session);
    CHECK_FALSE(static_cast<bool>(juce::JSON::parse(savedText)[ids::adaptiveFirEnabled])); // saved from the mode
    State reloaded;
    REQUIRE(parse(savedText, reloaded).wasOk());
    CHECK_FALSE(reloaded.parameters.adaptiveFirEnabled); // JSON derives the flag from the mode, as before
}

TEST_CASE("session serializer: legacy XML children apply in document order")
{
    const State::Parameters defaults;
    SUBCASE("a value-less child resets a parameter set by an earlier child")
    {
        const auto session = restoreLegacyXml({{ids::minimumConfidence, "0.42"},
                                               {ids::minimumConfidence, nullptr},
                                               {ids::referenceChannel, "3"},
                                               {ids::referenceChannel, nullptr},
                                               {ids::adaptiveFirTapCount, "2"},
                                               {ids::adaptiveFirTapCount, nullptr}});
        CHECK(session.parameters.minimumConfidence == doctest::Approx(defaults.minimumConfidence));
        CHECK(session.parameters.referenceChannel == defaults.referenceChannel);
        CHECK(session.parameters.adaptiveFirTapCountIndex == defaults.adaptiveFirTapCountIndex);
    }
    SUBCASE("a later child with a value overrides an earlier value-less one")
    {
        const auto session = restoreLegacyXml({{ids::adaptiveFirMix, nullptr}, {ids::adaptiveFirMix, "0.6"}});
        CHECK(session.parameters.adaptiveFirMix == doctest::Approx(0.6f));
    }
    SUBCASE("only the first threshold child holds a legacy gain")
    {
        const auto valueless = restoreLegacyXml({{ids::analysisThreshold, "0.1"}, {ids::analysisThreshold, nullptr}});
        CHECK(valueless.parameters.analysisThreshold == doctest::Approx(defaults.analysisThreshold));
        const auto repeated = restoreLegacyXml({{ids::analysisThreshold, "0.1"}, {ids::analysisThreshold, "-50"}});
        CHECK(repeated.parameters.analysisThreshold == doctest::Approx(-50.0f));
    }
    SUBCASE("only the last mode child is migrated, with the last enable flag")
    {
        const auto session = restoreLegacyXml({{ids::adaptiveFirMode, "0"},
                                               {ids::adaptiveFirEnabled, "0"},
                                               {ids::adaptiveFirMode, "1"},
                                               {ids::adaptiveFirEnabled, "1"}});
        CHECK(session.parameters.adaptiveFirModeIndex == 2); // enabled + legacy index 1 = Hold
        CHECK(visitedValue(session.parameters, ids::adaptiveFirEnabled) == doctest::Approx(1.0f));
    }
}

TEST_CASE("session serializer: huge legacy XML choice values convert as the pre-JSON restore did")
{
    const auto session = restoreLegacyXml({{ids::referenceChannel, "4294967297"},
                                           {ids::lookahead, "1e12"},
                                           {ids::framesPerSecond, "1e300"},
                                           {ids::trackingResponse, "-4294967297"},
                                           {ids::adaptiveFirTapCount, "-1e300"},
                                           {ids::adaptiveFirEnabled, "1"},
                                           {ids::adaptiveFirMode, "4294967296"}});
    // The host parameters clamp to their ranges; the serializer must keep the sign so they reach the right end.
    CHECK(session.parameters.referenceChannel == std::numeric_limits<int>::max());
    CHECK(session.parameters.lookaheadIndex == std::numeric_limits<int>::max());
    CHECK(session.parameters.framesPerSecondIndex == std::numeric_limits<int>::max());
    CHECK(session.parameters.trackingResponseIndex == std::numeric_limits<int>::min());
    CHECK(session.parameters.adaptiveFirTapCountIndex == std::numeric_limits<int>::min());
    // The legacy FIR mode migration keeps the base's juce::roundToInt: 4294967296 wraps to index 0, and an enabled
    // legacy index 0 migrates to Auto.
    CHECK(session.parameters.adaptiveFirModeIndex == 1);
}

TEST_CASE("session serializer: rejected input leaves the session untouched")
{
    const auto original = nonDefaultState();

    const auto expectRejected = [&original](const juce::String& text, const char* message) {
        CAPTURE(text);
        auto session = original;
        session.hasAppearanceMode = true;
        const auto result = parse(text, session);
        CHECK(result.failed());
        if(message != nullptr)
            CHECK(result.getErrorMessage() == message);
        expectSameSession(session, original);
        CHECK(session.hasAppearanceMode);
    };

    SUBCASE("invalid, foreign and future JSON")
    {
        for(const auto* json :
            {"{",
             "[]",
             R"({"pluginName":"Another plugin","channel1PostGainDb":12})",
             R"({"pluginName":"DidiCompensator","productId":"other.product","channel1PostGainDb":12})",
             R"({"pluginName":"DidiCompensator","stateVersion":999,"channel1PostGainDb":12})",
             R"({"pluginName":"DidiCompensator","stateVersion":7,"minimumConfidence":"invalid"})",
             R"({"pluginName":"DidiCompensator","stateVersion":7,"channel1PostGainDb":1e309})"})
            expectRejected(json, nullptr);
    }
    SUBCASE("v8 state without productId")
    {
        expectRejected(R"({"stateVersion":8,"pluginName":"DidiCompensator"})", "State belongs to a different plugin");
    }
    SUBCASE("calibration failures")
    {
        auto base = nonDefaultState();
        base.parameters.adaptiveFirTapCountIndex = 0;
        base.calibration = calibrationFor(24);

        const auto withCalibrationField = [&base](const char* field, int value) {
            return editedJson(base, [field, value](juce::var& json) {
                REQUIRE(json.hasProperty("firCalibration"));
                json["firCalibration"].getDynamicObject()->setProperty(field, value);
            });
        };
        expectRejected(withCalibrationField("taps", 23), "Invalid FIR coefficient count");
        expectRejected(withCalibrationField("taps", 193), "Invalid FIR coefficient count");
        expectRejected(withCalibrationField("target", 8), "Invalid FIR calibration bounds");
        expectRejected(withCalibrationField("reference", 8), "Invalid FIR calibration bounds");
        for(const auto index : {1, 2, 3}) {
            CAPTURE(index);
            expectRejected(editedJson(base,
                                      [index](juce::var& json) {
                                          json.getDynamicObject()->setProperty("adaptiveFirTapCountIndex", index);
                                      }),
                           "FIR calibration does not match the selected tap count");
        }
    }
}

TEST_CASE("session serializer: a JSON restore does not inherit the incoming session")
{
    auto session = nonDefaultState();
    session.hasAppearanceMode = false;
    REQUIRE(parse(productJson, session).wasOk());
    expectSameSession(session, State {});
    CHECK_FALSE(session.hasAppearanceMode);
}

TEST_CASE("session serializer: the parameter map covers the plugin exactly")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::AudioPluginAudioProcessor processor;

    std::map<juce::String, const juce::RangedAudioParameter*> plugin;
    for(auto* parameter : processor.getParameters()) {
        const auto* ranged = dynamic_cast<const juce::RangedAudioParameter*>(parameter);
        REQUIRE(ranged != nullptr);
        CHECK(plugin.emplace(ranged->paramID, ranged).second);
    }

    State::Parameters parameters;
    std::set<juce::String> visitedIds;
    for(const auto& [id, value] : visitAll(parameters)) {
        CAPTURE(id);
        CHECK(visitedIds.insert(id).second);
        const auto found = plugin.find(id);
        REQUIRE(found != plugin.end());
        CHECK(value == doctest::Approx(found->second->convertFrom0to1(found->second->getDefaultValue())));
        CHECK(JsonSerializer::setParameter(parameters, id, value));
    }
    std::set<juce::String> pluginIds;
    for(const auto& entry : plugin)
        pluginIds.insert(entry.first);
    CHECK(visitedIds == pluginIds);

    for(const auto* unknown : {"channel9PostGainDb", "analysisthreshold", ""}) {
        CAPTURE(unknown);
        CHECK_FALSE(JsonSerializer::setParameter(parameters, unknown, 0.0f));
    }
}

TEST_CASE("session serializer: the parameter visitor and setter are inverses")
{
    const auto source = nonDefaultState().parameters;
    State::Parameters rebuilt;
    for(const auto& [id, value] : visitAll(source)) {
        CAPTURE(id);
        CHECK(JsonSerializer::setParameter(rebuilt, id, value));
    }
    expectSameParameters(rebuilt, source);
}
