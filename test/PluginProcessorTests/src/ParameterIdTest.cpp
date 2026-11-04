// Pins the identifiers hosts and saved sessions depend on. Every expectation is
// spelled out literally, so renaming an ID in ParameterIds.h fails these tests.
#include "../../support/ProcessorAccess.h"
#include "DidiCompensator/ParameterIds.h"
#include "DidiCompensator/editor/ParameterBindings.h"
#include <doctest/doctest.h>

#include <array>
#include <functional>
#include <vector>

namespace {
using Processor = didi_compensator::testing::ProcessorAccess;

constexpr auto channelCount = 8;
constexpr std::array malformedChannelIds {"channel0PostGainDb",
                                          "channel9PostGainDb",
                                          "channel-1PostGainDb",
                                          "channel01PostGainDb",
                                          "channel1.0PostGainDb",
                                          "channel 1PostGainDb",
                                          "channelPostGainDb",
                                          "channel1PostGain",
                                          "channel1postgaindb",
                                          "Channel1PostGainDb",
                                          "channel1PostGainDb ",
                                          "invertChannel0Polarity",
                                          "invertChannel9Polarity",
                                          "invertChannel-1Polarity",
                                          "invertChannel01Polarity",
                                          "invertChannelPolarity",
                                          "invertChannel1polarity",
                                          "InvertChannel1Polarity"};

auto gainId(int number) -> juce::String
{
    return "channel" + juce::String(number) + "PostGainDb";
}
auto polarityId(int number) -> juce::String
{
    return "invertChannel" + juce::String(number) + "Polarity";
}
void set(Processor& p, juce::StringRef id, float plainValue)
{
    auto* parameter = p.getValueTreeState().getParameter(id);
    REQUIRE(parameter != nullptr);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(plainValue));
}
auto raw(Processor& p, juce::StringRef id) -> float
{
    auto* value = p.getValueTreeState().getRawParameterValue(id);
    REQUIRE(value != nullptr);
    return value->load();
}
auto save(Processor& p) -> juce::var
{
    juce::MemoryBlock state;
    p.getStateInformation(state);
    return juce::JSON::parse(state.toString());
}
void restoreJson(Processor& p, const juce::String& json)
{
    p.setStateInformation(json.toRawUTF8(), static_cast<int>(json.getNumBytesAsUTF8()));
}
void restoreXml(Processor& p, const juce::ValueTree& state)
{
    const auto xml = state.createXml();
    REQUIRE(xml != nullptr);
    juce::MemoryBlock data;
    juce::AudioProcessor::copyXmlToBinary(*xml, data);
    p.setStateInformation(data.getData(), static_cast<int>(data.getSize()));
}
void setChild(juce::ValueTree& state, const juce::String& id, float value)
{
    const auto child = state.getChildWithProperty("id", id);
    REQUIRE(child.isValid());
    juce::ValueTree(child).setProperty("value", value, nullptr);
}
void addChild(juce::ValueTree& state, const juce::String& id, float value)
{
    juce::ValueTree child(state.getChild(0).getType());
    child.setProperty("id", id, nullptr);
    child.setProperty("value", value, nullptr);
    // Ahead of the real entries, because the threshold migration stops at its first match.
    state.addChild(child, 0, nullptr);
}
void checkChannelsAtDefault(Processor& p)
{
    for(int number = 1; number <= channelCount; ++number) {
        CAPTURE(number);
        CHECK(raw(p, gainId(number)) == doctest::Approx(0.0f));
        CHECK(raw(p, polarityId(number)) == doctest::Approx(0.0f));
    }
}
} // namespace

TEST_CASE("ParameterIds.h spells every fixed ID exactly")
{
    namespace ids = didi_compensator::parameter_ids;
    CHECK(juce::String(ids::compensationEnabled) == "compensationEnabled");
    CHECK(juce::String(ids::referenceChannel) == "referenceChannel");
    CHECK(juce::String(ids::analysisThreshold) == "analysisThreshold");
    CHECK(juce::String(ids::minimumConfidence) == "minimumConfidence");
    CHECK(juce::String(ids::analysisWindowSize) == "analysisWindowSize");
    CHECK(juce::String(ids::framesPerSecond) == "framesPerSecond");
    CHECK(juce::String(ids::phaseAssistMode) == "phaseAssistMode");
    CHECK(juce::String(ids::adaptiveFirEnabled) == "adaptiveFirEnabled");
    CHECK(juce::String(ids::adaptiveFirMode) == "adaptiveFirMode");
    CHECK(juce::String(ids::adaptiveFirTapCount) == "adaptiveFirTapCount");
    CHECK(juce::String(ids::adaptiveFirMix) == "adaptiveFirMix");
    CHECK(juce::String(ids::adaptiveFirIntensity) == "adaptiveFirIntensity");
    CHECK(juce::String(ids::lookahead) == "lookahead");
    CHECK(juce::String(ids::trackingResponse) == "trackingResponse");
}

TEST_CASE("channel ID helpers convert zero-based channels to one-based IDs")
{
    namespace ids = didi_compensator::parameter_ids;
    CHECK(ids::channelPostGain(0) == "channel1PostGainDb");
    CHECK(ids::channelPostGain(7) == "channel8PostGainDb");
    CHECK(ids::invertChannelPolarity(0) == "invertChannel1Polarity");
    CHECK(ids::invertChannelPolarity(7) == "invertChannel8Polarity");

    // Channels outside the range format to IDs no parameter uses.
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor p;
    auto& state = p.getValueTreeState();
    for(const auto channel : {-1, channelCount}) {
        CAPTURE(channel);
        CHECK(state.getParameter(ids::channelPostGain(channel)) == nullptr);
        CHECK(state.getParameter(ids::invertChannelPolarity(channel)) == nullptr);
    }
}

TEST_CASE("host parameter IDs, order and version hints stay fixed")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor p;

    struct Expected {
        juce::String id;
        int versionHint;
    };
    std::vector<Expected> expected {{"compensationEnabled", 1},
                                    {"referenceChannel", 2},
                                    {"analysisThreshold", 3},
                                    {"minimumConfidence", 4},
                                    {"analysisWindowSize", 5},
                                    {"framesPerSecond", 6}};
    for(int number = 1; number <= channelCount; ++number) {
        expected.push_back({polarityId(number), 13 + number});
        expected.push_back({gainId(number), 29 + number});
    }
    expected.insert(expected.end(),
                    {{"phaseAssistMode", 9},
                     {"adaptiveFirEnabled", 10},
                     {"adaptiveFirMode", 11},
                     {"adaptiveFirTapCount", 18},
                     {"adaptiveFirMix", 12},
                     {"adaptiveFirIntensity", 13},
                     {"lookahead", 38},
                     {"trackingResponse", 39}});

    const auto& parameters = p.getParameters();
    REQUIRE(parameters.size() == static_cast<int>(expected.size()));
    for(int index = 0; index < parameters.size(); ++index) {
        CAPTURE(index);
        const auto* parameter = dynamic_cast<juce::AudioProcessorParameterWithID*>(parameters[index]);
        REQUIRE(parameter != nullptr);
        CHECK(parameter->paramID == expected[static_cast<size_t>(index)].id);
        CHECK(parameter->getVersionHint() == expected[static_cast<size_t>(index)].versionHint);
    }
}

TEST_CASE("the processor reads each host parameter through its own ID")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor p;
    auto& state = p.getValueTreeState();

    CHECK(p.compensationEnabledParameter == state.getRawParameterValue("compensationEnabled"));
    CHECK(p.referenceChannelParameter == state.getRawParameterValue("referenceChannel"));
    CHECK(p.analysisThresholdParameter == state.getRawParameterValue("analysisThreshold"));
    CHECK(p.minimumConfidenceParameter == state.getRawParameterValue("minimumConfidence"));
    CHECK(p.analysisWindowParameter == state.getRawParameterValue("analysisWindowSize"));
    CHECK(p.lookaheadParameter == state.getRawParameterValue("lookahead"));
    CHECK(p.trackingResponseParameter == state.getRawParameterValue("trackingResponse"));
    CHECK(p.framesPerSecondParameter == state.getRawParameterValue("framesPerSecond"));
    CHECK(p.phaseAssistModeParameter == state.getRawParameterValue("phaseAssistMode"));
    CHECK(p.adaptiveFirEnabledParameter == state.getRawParameterValue("adaptiveFirEnabled"));
    CHECK(p.adaptiveFirModeParameter == state.getRawParameterValue("adaptiveFirMode"));
    CHECK(p.adaptiveFirTapCountParameter == state.getRawParameterValue("adaptiveFirTapCount"));
    CHECK(p.adaptiveFirMixParameter == state.getRawParameterValue("adaptiveFirMix"));
    CHECK(p.adaptiveFirIntensityParameter == state.getRawParameterValue("adaptiveFirIntensity"));
    for(int channel = 0; channel < channelCount; ++channel) {
        CAPTURE(channel);
        const auto index = static_cast<size_t>(channel);
        CHECK(p.invertChannelPolarityParameters[index] == state.getRawParameterValue(polarityId(channel + 1)));
        CHECK(p.channelPostGainParameters[index] == state.getRawParameterValue(gainId(channel + 1)));
    }
}

TEST_CASE("channel IDs resolve from 1 to 8 and nothing outside that range does")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor p;
    auto& state = p.getValueTreeState();

    for(int number = 1; number <= channelCount; ++number) {
        CAPTURE(number);
        CHECK(state.getParameter(gainId(number)) != nullptr);
        CHECK(state.getParameter(polarityId(number)) != nullptr);
    }
    for(const auto* id : malformedChannelIds) {
        CAPTURE(id);
        CHECK(state.getParameter(id) == nullptr);
        CHECK(state.getRawParameterValue(id) == nullptr);
    }
    for(const auto* id : {"", "channel", "invertChannel", "compensationenabled", "lookahead ", "adaptiveFirTaps"}) {
        CAPTURE(id);
        CHECK(state.getParameter(id) == nullptr);
    }
}

TEST_CASE("editor controls attach to the parameter they display")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor p;
    didi_compensator::editor::components::AnalysisPanel panel;
    didi_compensator::editor::components::ChannelTable table;
    didi_compensator::editor::ParameterBindings bindings;
    bindings.bind(p.getValueTreeState(), panel, table);

    struct Binding {
        juce::String id;
        float plainValue;
        std::function<double()> control;
    };
    const auto box = [](juce::ComboBox& control) {
        return [&control] { return static_cast<double>(control.getSelectedItemIndex()); };
    };
    const auto slider = [](juce::Slider& control) { return [&control] { return control.getValue(); }; };
    const auto button = [](juce::Button& control) {
        return [&control] { return control.getToggleState() ? 1.0 : 0.0; };
    };
    std::vector<Binding> bound {{"compensationEnabled", 0.0f, button(panel.compensationToggleControl())},
                                {"referenceChannel", 1.0f, box(panel.referenceChannelControl())},
                                {"phaseAssistMode", 1.0f, box(panel.phaseAssistControl())},
                                {"adaptiveFirMode", 1.0f, box(panel.adaptiveFirModeControl())},
                                {"analysisWindowSize", 1.0f, box(panel.analysisWindowControl())},
                                {"lookahead", 1.0f, box(panel.lookaheadControl())},
                                {"trackingResponse", 2.0f, box(panel.trackingResponseControl())},
                                {"adaptiveFirTapCount", 1.0f, box(panel.adaptiveFirTapsControl())},
                                {"framesPerSecond", 2.0f, box(panel.framesPerSecondControl())},
                                {"analysisThreshold", -50.0f, slider(panel.analysisThresholdControl())},
                                {"minimumConfidence", 0.5f, slider(panel.minimumConfidenceControl())},
                                {"adaptiveFirMix", 0.5f, slider(panel.adaptiveFirMixControl())},
                                {"adaptiveFirIntensity", 0.5f, slider(panel.adaptiveFirIntensityControl())}};
    for(int channel = 0; channel < channelCount; ++channel) {
        auto& row = table.rowAt(channel);
        bound.push_back({gainId(channel + 1), -6.0f, slider(row.gainSlider())});
        bound.push_back({polarityId(channel + 1), 1.0f, button(row.polarityButton())});
    }

    // Moving one parameter must move exactly its own control.
    for(size_t moved = 0; moved < bound.size(); ++moved) {
        CAPTURE(bound[moved].id);
        std::vector<double> before;
        for(const auto& binding : bound)
            before.push_back(binding.control());
        set(p, bound[moved].id, bound[moved].plainValue);
        for(size_t other = 0; other < bound.size(); ++other) {
            CAPTURE(bound[other].id);
            const auto expected = other == moved ? static_cast<double>(bound[moved].plainValue) : before[other];
            CHECK(bound[other].control() == doctest::Approx(expected));
        }
    }

    // Controls write back to the same parameter at both channel boundaries.
    for(const auto channel : {0, channelCount - 1}) {
        CAPTURE(channel);
        auto& row = table.rowAt(channel);
        row.gainSlider().setValue(3.0, juce::sendNotificationSync);
        CHECK(raw(p, gainId(channel + 1)) == doctest::Approx(3.0f));
        row.polarityButton().setToggleState(false, juce::sendNotificationSync);
        CHECK(raw(p, polarityId(channel + 1)) == doctest::Approx(0.0f));
    }
}

TEST_CASE("saved sessions keep every property name in order")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor p;
    const auto session = save(p);
    const auto* object = session.getDynamicObject();
    REQUIRE(object != nullptr);

    std::vector<juce::String> expected {"stateVersion",
                                        "productId",
                                        "pluginName",
                                        "compensationEnabled",
                                        "referenceChannel",
                                        "analysisThreshold",
                                        "minimumConfidence",
                                        "analysisWindowIndex",
                                        "lookaheadIndex",
                                        "trackingResponseIndex",
                                        "framesPerSecondIndex"};
    for(int number = 1; number <= channelCount; ++number) {
        expected.push_back(polarityId(number));
        expected.push_back(gainId(number));
    }
    expected.insert(expected.end(),
                    {"phaseAssistModeIndex",
                     "adaptiveFirEnabled",
                     "adaptiveFirModeIndex",
                     "adaptiveFirTapCountIndex",
                     "adaptiveFirMix",
                     "adaptiveFirIntensity"});
    for(int number = 1; number <= channelCount; ++number) {
        expected.push_back("channelAlignmentEnabled" + juce::String(number));
        expected.push_back("channelName" + juce::String(number));
    }
    expected.push_back("appearanceMode");

    const auto& properties = object->getProperties();
    REQUIRE(properties.size() == static_cast<int>(expected.size()));
    for(int index = 0; index < properties.size(); ++index) {
        CAPTURE(index);
        CHECK(properties.getName(index).toString() == expected[static_cast<size_t>(index)]);
    }
}

TEST_CASE("session round trips keep channel values on the boundary channels")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor source;
    set(source, gainId(1), -3.0f);
    set(source, polarityId(1), 1.0f);
    set(source, gainId(8), -6.0f);
    set(source, polarityId(8), 1.0f);
    source.setChannelAlignmentEnabled(0, false);
    source.setChannelAlignmentEnabled(7, false);
    source.setChannelDisplayName(0, "First");
    source.setChannelDisplayName(7, "Last");

    juce::MemoryBlock state;
    source.getStateInformation(state);
    Processor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));

    for(int number = 1; number <= channelCount; ++number) {
        CAPTURE(number);
        const auto boundary = number == 1 || number == channelCount;
        const auto gain = number == 1 ? -3.0f : (number == channelCount ? -6.0f : 0.0f);
        CHECK(raw(restored, gainId(number)) == doctest::Approx(gain));
        CHECK(raw(restored, polarityId(number)) == doctest::Approx(boundary ? 1.0f : 0.0f));
        CHECK(restored.isChannelAlignmentEnabled(number - 1) == ! boundary);
    }
    CHECK(restored.getChannelDisplayName(0) == "First");
    CHECK(restored.getChannelDisplayName(7) == "Last");
}

TEST_CASE("older sessions without a product ID still restore channel IDs")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor p;
    restoreJson(p,
                R"({"pluginName":"DidiCompensate","stateVersion":3,"channel8PostGainDb":-6,)"
                R"("invertChannel8Polarity":true,"channel1PostGainDb":-3})");

    CHECK(raw(p, "channel1PostGainDb") == doctest::Approx(-3.0f));
    CHECK(raw(p, "channel8PostGainDb") == doctest::Approx(-6.0f));
    CHECK(raw(p, "invertChannel8Polarity") == doctest::Approx(1.0f));
    CHECK(raw(p, "invertChannel1Polarity") == doctest::Approx(0.0f));
}

TEST_CASE("malformed session property names are ignored")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor source;
    auto session = save(source);
    for(const auto* id : malformedChannelIds)
        session.getDynamicObject()->setProperty(id, 12);
    session.getDynamicObject()->setProperty("channelAlignmentEnabled9", false);
    session.getDynamicObject()->setProperty("channelName9", "Extra");

    Processor restored;
    restoreJson(restored, juce::JSON::toString(session));

    checkChannelsAtDefault(restored);
    CHECK_FALSE(save(restored).hasProperty("channel9PostGainDb"));
    CHECK_FALSE(save(restored).hasProperty("channelName9"));
}

TEST_CASE("session gain validation stops at the last channel")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor source;
    set(source, "channel8PostGainDb", -6.0f);

    SUBCASE("a non-numeric value on an unknown channel does not reject the session")
    {
        auto session = save(source);
        session.getDynamicObject()->setProperty("channel9PostGainDb", "not a number");
        Processor restored;
        restoreJson(restored, juce::JSON::toString(session));
        CHECK(raw(restored, "channel8PostGainDb") == doctest::Approx(-6.0f));
    }
    SUBCASE("a non-numeric value on channel 8 rejects the session and keeps current state")
    {
        auto session = save(source);
        session.getDynamicObject()->setProperty("channel8PostGainDb", "not a number");
        session.getDynamicObject()->setProperty("channel1PostGainDb", -9);
        Processor restored;
        set(restored, "channel1PostGainDb", 3.0f);
        restoreJson(restored, juce::JSON::toString(session));
        CHECK(raw(restored, "channel1PostGainDb") == doctest::Approx(3.0f));
        CHECK(raw(restored, "channel8PostGainDb") == doctest::Approx(0.0f));
    }
}

TEST_CASE("legacy XML state restores channel IDs and ignores malformed ones")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor source;
    auto state = source.getValueTreeState().copyState();
    setChild(state, "channel1PostGainDb", -3.0f);
    setChild(state, "channel8PostGainDb", -6.0f);
    setChild(state, "invertChannel8Polarity", 1.0f);
    for(const auto* id : malformedChannelIds)
        addChild(state, id, 12.0f);
    state.appendChild(juce::ValueTree(state.getChild(0).getType()), nullptr);

    Processor restored;
    restoreXml(restored, state);

    for(int number = 1; number <= channelCount; ++number) {
        CAPTURE(number);
        const auto gain = number == 1 ? -3.0f : (number == channelCount ? -6.0f : 0.0f);
        CHECK(raw(restored, gainId(number)) == doctest::Approx(gain));
        CHECK(raw(restored, polarityId(number)) == doctest::Approx(number == channelCount ? 1.0f : 0.0f));
    }
}

TEST_CASE("legacy XML migrations only match exact parameter IDs")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor source;

    SUBCASE("the threshold is converted through its exact ID")
    {
        auto state = source.getValueTreeState().copyState();
        setChild(state, "analysisThreshold", 0.051f);
        addChild(state, "analysisthreshold", 1.0f);
        addChild(state, "analysisThreshold ", 1.0f);
        Processor restored;
        restoreXml(restored, state);
        // A gain of 0.051 is -25.85 dB, and the parameter snaps to 0.5 dB steps.
        CHECK(raw(restored, "analysisThreshold") == doctest::Approx(-26.0f));
    }
    SUBCASE("a malformed enable flag does not turn the legacy FIR mode on")
    {
        auto state = source.getValueTreeState().copyState();
        setChild(state, "adaptiveFirEnabled", 0.0f);
        setChild(state, "adaptiveFirMode", 1.0f);
        addChild(state, "adaptiveFirenabled", 1.0f);
        Processor restored;
        restoreXml(restored, state);
        CHECK(raw(restored, "adaptiveFirMode") == doctest::Approx(0.0f));
    }
    SUBCASE("a malformed mode entry does not replace the real one")
    {
        auto state = source.getValueTreeState().copyState();
        setChild(state, "adaptiveFirEnabled", 1.0f);
        setChild(state, "adaptiveFirMode", 1.0f);
        addChild(state, "adaptiveFirmode", 0.0f);
        Processor restored;
        restoreXml(restored, state);
        CHECK(raw(restored, "adaptiveFirMode") == doctest::Approx(2.0f));
    }
}
