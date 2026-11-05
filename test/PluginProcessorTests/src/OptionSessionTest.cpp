// Pins the host-facing contract of the analysis-window, FIR-tap and channel-limit
// options. Sessions store option indices, so order and values must never change.
#include "../../support/ProcessorAccess.h"
#include "DidiCompensator/JsonSerializer.h"
#include "DidiCompensator/PluginEditor.h"
#include <doctest/doctest.h>

#include <array>
#include <memory>
#include <set>
#include <vector>

namespace {
using Processor = didi_compensator::testing::ProcessorAccess;
using didi_compensator::JsonSerializer;

struct IndexCase {
    int stored;
    int restoredIndex;
};
constexpr std::array windowSamples {512, 1024, 2048, 4096};
constexpr std::array tapCounts {24, 48, 96, 192};
constexpr std::array invalidIndices {IndexCase {-1, 0}, IndexCase {-100, 0}, IndexCase {4, 3}, IndexCase {99, 3}};

void set(Processor& p, const char* name, float value)
{
    auto* parameter = p.getValueTreeState().getParameter(name);
    REQUIRE(parameter != nullptr);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}
auto raw(Processor& p, const char* name) -> float
{
    return p.getValueTreeState().getRawParameterValue(name)->load();
}
auto save(Processor& p) -> juce::var
{
    juce::MemoryBlock state;
    p.getStateInformation(state);
    return juce::JSON::parse(state.toString());
}
void restoreJson(Processor& p, const juce::var& session)
{
    const auto json = juce::JSON::toString(session);
    p.setStateInformation(json.toRawUTF8(), static_cast<int>(json.getNumBytesAsUTF8()));
}
auto choices(Processor& p, const char* name) -> juce::StringArray
{
    auto* parameter = dynamic_cast<juce::AudioParameterChoice*>(p.getValueTreeState().getParameter(name));
    REQUIRE(parameter != nullptr);
    return parameter->choices;
}
void collectBoxes(juce::Component& parent, std::vector<juce::ComboBox*>& boxes)
{
    if(auto* box = dynamic_cast<juce::ComboBox*>(&parent))
        boxes.push_back(box);
    for(auto* child : parent.getChildren())
        collectBoxes(*child, boxes);
}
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
auto serializeWith(Processor& p, const didi_compensator::dsp::AdaptiveFirFilter::Calibration& calibration) -> juce::var
{
    JsonSerializer::SessionState session;
    session.parameters.adaptiveFirTapCountIndex = juce::roundToInt(raw(p, "adaptiveFirTapCount"));
    session.calibration = calibration;
    juce::MemoryOutputStream output;
    JsonSerializer::serialize(session, output);
    return juce::JSON::parse(output.toString());
}
auto deserialize(const juce::var& json, JsonSerializer::SessionState& session) -> juce::Result
{
    const auto text = juce::JSON::toString(json);
    return JsonSerializer::deserialize(text.toRawUTF8(), text.getNumBytesAsUTF8(), session);
}
} // namespace

TEST_CASE("option parameters keep their choice order, labels and defaults")
{
    Processor p;
    CHECK(choices(p, "analysisWindowSize")
          == juce::StringArray {"512 samples", "1024 samples", "2048 samples", "4096 samples"});
    CHECK(choices(p, "adaptiveFirTapCount") == juce::StringArray {"24 taps", "48 taps", "96 taps", "192 taps"});
    CHECK(raw(p, "analysisWindowSize") == doctest::Approx(3));
    CHECK(raw(p, "adaptiveFirTapCount") == doctest::Approx(0));
}

// Literal snapshot of every other host parameter, so a typo in a shared option table cannot pass the tests that
// derive their expectations from it. The window, tap and channel labels are pinned by the cases around this one.
TEST_CASE("every host parameter keeps its literal choices, ranges and defaults")
{
    Processor p;
    auto& tree = p.getValueTreeState();
    std::set<juce::String> pinned {"analysisWindowSize", "adaptiveFirTapCount"};

    const auto choice = [&](const juce::String& id, const juce::StringArray& labels, int defaultIndex) {
        CAPTURE(id);
        auto* parameter = dynamic_cast<juce::AudioParameterChoice*>(tree.getParameter(id));
        REQUIRE(parameter != nullptr);
        if(! labels.isEmpty())
            CHECK(parameter->choices == labels);
        CHECK(parameter->getIndex() == defaultIndex);
        pinned.insert(id);
    };
    const auto range = [&](const juce::String& id, float minimum, float maximum, float interval, float defaultValue) {
        CAPTURE(id);
        auto* parameter = dynamic_cast<juce::AudioParameterFloat*>(tree.getParameter(id));
        REQUIRE(parameter != nullptr);
        CHECK(parameter->range.start == doctest::Approx(minimum));
        CHECK(parameter->range.end == doctest::Approx(maximum));
        CHECK(parameter->range.interval == doctest::Approx(interval));
        CHECK(parameter->get() == doctest::Approx(defaultValue));
        pinned.insert(id);
    };
    const auto toggle = [&](const juce::String& id, bool defaultValue) {
        CAPTURE(id);
        auto* parameter = dynamic_cast<juce::AudioParameterBool*>(tree.getParameter(id));
        REQUIRE(parameter != nullptr);
        CHECK(parameter->get() == defaultValue);
        pinned.insert(id);
    };

    toggle("compensationEnabled", true);
    choice("referenceChannel", {}, 0); // labels pinned by the channel limit case
    range("analysisThreshold", -96.0f, 0.0f, 0.5f, -34.0f);
    range("minimumConfidence", 0.0f, 0.95f, 0.01f, 0.10f);
    choice("lookahead", {"Off", "5 ms", "10 ms", "20 ms", "40 ms", "80 ms", "120 ms", "160 ms", "250 ms", "500 ms"}, 0);
    choice("trackingResponse", {"Ultra Fast", "Fast", "Medium", "Slow", "Ultra Slow"}, 1);
    choice("framesPerSecond", {"23.976 fps", "24 fps", "25 fps", "29.97 fps", "30 fps"}, 1);
    for(int channel = 1; channel <= 8; ++channel) {
        toggle("invertChannel" + juce::String(channel) + "Polarity", false);
        range("channel" + juce::String(channel) + "PostGainDb", -24.0f, 24.0f, 0.1f, 0.0f);
    }
    choice("phaseAssistMode", {"Off", "Broad", "Cascade"}, 0);
    toggle("adaptiveFirEnabled", false);
    choice("adaptiveFirMode", {"Off", "Auto", "Hold"}, 0);
    range("adaptiveFirMix", 0.0f, 1.0f, 0.01f, 0.35f);
    range("adaptiveFirIntensity", 0.0f, 1.0f, 0.01f, 0.35f);

    std::set<juce::String> all;
    for(const auto* parameter : p.getParameters())
        if(const auto* ranged = dynamic_cast<const juce::RangedAudioParameter*>(parameter))
            all.insert(ranged->paramID);
    CHECK(pinned == all);
}

TEST_CASE("channel limit keeps eight channel parameters and session fields")
{
    Processor p;
    CHECK(Processor::maximumSupportedChannelCount == 8);
    CHECK(JsonSerializer::maximumSerializedChannels == 8);
    CHECK(choices(p, "referenceChannel")
          == juce::StringArray {
              "Channel 1", "Channel 2", "Channel 3", "Channel 4", "Channel 5", "Channel 6", "Channel 7", "Channel 8"});
    auto& parameters = p.getValueTreeState();
    const auto session = save(p);
    for(int channel = 1; channel <= 8; ++channel) {
        CAPTURE(channel);
        const auto number = juce::String(channel);
        CHECK(parameters.getParameter("invertChannel" + number + "Polarity") != nullptr);
        CHECK(parameters.getParameter("channel" + number + "PostGainDb") != nullptr);
        CHECK(session.hasProperty("invertChannel" + number + "Polarity"));
        CHECK(session.hasProperty("channel" + number + "PostGainDb"));
        CHECK(session.hasProperty("channelName" + number));
        CHECK(session.hasProperty("channelAlignmentEnabled" + number));
    }
    CHECK(parameters.getParameter("invertChannel9Polarity") == nullptr);
    CHECK(parameters.getParameter("channel9PostGainDb") == nullptr);
    CHECK_FALSE(session.hasProperty("invertChannel9Polarity"));
    CHECK_FALSE(session.hasProperty("channelName9"));
}

TEST_CASE("every analysis window option survives a session round trip as its index")
{
    for(int index = 0; index < static_cast<int>(windowSamples.size()); ++index) {
        CAPTURE(index);
        Processor source;
        set(source, "analysisWindowSize", static_cast<float>(index));
        const auto session = save(source);
        CHECK(session["analysisWindowIndex"].isInt());
        CHECK(int(session["analysisWindowIndex"]) == index);

        Processor restored;
        restoreJson(restored, session);
        CHECK(raw(restored, "analysisWindowSize") == doctest::Approx(index));
        CHECK(int(save(restored)["analysisWindowIndex"]) == index);
        restored.prepareToPlay(48000.0, 256);
        CHECK(restored.getUiState().analysisWindowSamples == windowSamples[static_cast<size_t>(index)]);
    }
}

TEST_CASE("every FIR tap option survives a session round trip as its index")
{
    for(int index = 0; index < static_cast<int>(tapCounts.size()); ++index) {
        CAPTURE(index);
        Processor source;
        set(source, "adaptiveFirTapCount", static_cast<float>(index));
        const auto session = save(source);
        CHECK(session["adaptiveFirTapCountIndex"].isInt());
        CHECK(int(session["adaptiveFirTapCountIndex"]) == index);

        Processor restored;
        restoreJson(restored, session);
        CHECK(raw(restored, "adaptiveFirTapCount") == doctest::Approx(index));
        CHECK(int(save(restored)["adaptiveFirTapCountIndex"]) == index);
        restored.prepareToPlay(48000.0, 256);
        CHECK(restored.firTapCount() == tapCounts[static_cast<size_t>(index)]);
    }
}

TEST_CASE("invalid and missing option indices in a session restore to the current limits and defaults")
{
    for(const auto& testCase : invalidIndices) {
        CAPTURE(testCase.stored);
        Processor p;
        auto session = save(p);
        session.getDynamicObject()->setProperty("analysisWindowIndex", testCase.stored);
        session.getDynamicObject()->setProperty("adaptiveFirTapCountIndex", testCase.stored);
        restoreJson(p, session);
        CHECK(raw(p, "analysisWindowSize") == doctest::Approx(testCase.restoredIndex));
        CHECK(raw(p, "adaptiveFirTapCount") == doctest::Approx(testCase.restoredIndex));
        const auto saved = save(p);
        CHECK(int(saved["analysisWindowIndex"]) == testCase.restoredIndex);
        CHECK(int(saved["adaptiveFirTapCountIndex"]) == testCase.restoredIndex);
    }

    Processor p;
    set(p, "analysisWindowSize", 1.0f);
    set(p, "adaptiveFirTapCount", 2.0f);
    auto session = save(p);
    session.getDynamicObject()->removeProperty("analysisWindowIndex");
    session.getDynamicObject()->removeProperty("adaptiveFirTapCountIndex");
    restoreJson(p, session);
    CHECK(raw(p, "analysisWindowSize") == doctest::Approx(3));
    CHECK(raw(p, "adaptiveFirTapCount") == doctest::Approx(0));
}

TEST_CASE("sessions save FIR calibration only when its taps match the selected option")
{
    for(int index = 0; index < static_cast<int>(tapCounts.size()); ++index) {
        Processor p;
        set(p, "adaptiveFirTapCount", static_cast<float>(index));
        for(const auto taps : tapCounts) {
            CAPTURE(index);
            CAPTURE(taps);
            const auto session = serializeWith(p, calibrationFor(taps));
            const auto matches = taps == tapCounts[static_cast<size_t>(index)];
            CHECK(session.hasProperty("firCalibration") == matches);
            if(matches)
                CHECK(int(session["firCalibration"]["taps"]) == taps);
        }
        CHECK_FALSE(serializeWith(p, calibrationFor(100)).hasProperty("firCalibration"));
    }
}

TEST_CASE("session calibration must match the tap option, clamping an invalid stored index")
{
    Processor source;
    set(source, "adaptiveFirTapCount", 3.0f);
    const auto template192 = serializeWith(source, calibrationFor(192));
    REQUIRE(template192.hasProperty("firCalibration"));
    set(source, "adaptiveFirTapCount", 0.0f);
    const auto template24 = serializeWith(source, calibrationFor(24));
    REQUIRE(template24.hasProperty("firCalibration"));

    const auto attempt = [](const juce::var& base, int storedIndex, juce::String& error) {
        auto session = juce::JSON::parse(juce::JSON::toString(base));
        session.getDynamicObject()->setProperty("adaptiveFirTapCountIndex", storedIndex);
        JsonSerializer::SessionState additional;
        const auto result = deserialize(session, additional);
        error = result.getErrorMessage();
        return result.wasOk() && additional.calibration.valid;
    };

    juce::String error;
    const juce::String mismatch = "FIR calibration does not match the selected tap count";
    for(const auto index : {3, 4, 99}) {
        CAPTURE(index);
        CHECK(attempt(template192, index, error));
        CHECK_FALSE(attempt(template24, index, error));
        CHECK(error == mismatch);
    }
    for(const auto index : {0, -1, -100}) {
        CAPTURE(index);
        CHECK(attempt(template24, index, error));
        CHECK_FALSE(attempt(template192, index, error));
        CHECK(error == mismatch);
    }
    CHECK_FALSE(attempt(template24, 1, error));
    CHECK(error == mismatch);
    CHECK_FALSE(attempt(template192, 2, error));
    CHECK(error == mismatch);
}

TEST_CASE("session calibration outside the tap range or channel limit is rejected")
{
    Processor source;
    const auto base = serializeWith(source, calibrationFor(24));
    REQUIRE(base.hasProperty("firCalibration"));
    const auto rejected = [&base](const char* field, int value, const char* message) {
        auto session = juce::JSON::parse(juce::JSON::toString(base));
        session["firCalibration"].getDynamicObject()->setProperty(field, value);
        JsonSerializer::SessionState additional;
        const auto result = deserialize(session, additional);
        CHECK(result.failed());
        CHECK(result.getErrorMessage() == message);
    };
    rejected("taps", 23, "Invalid FIR coefficient count");
    rejected("taps", 193, "Invalid FIR coefficient count");
    rejected("target", 8, "Invalid FIR calibration bounds");
    rejected("reference", 8, "Invalid FIR calibration bounds");
}

TEST_CASE("editor selectors list the same options in parameter order, under the same item IDs")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor p;
    p.prepareToPlay(48000, 128);
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    std::vector<juce::ComboBox*> boxes;
    collectBoxes(*editor, boxes);

    const auto findBox = [&boxes](const juce::String& firstItem) -> juce::ComboBox* {
        for(auto* box : boxes)
            if(box->getNumItems() > 0 && box->getItemText(0) == firstItem)
                return box;
        return nullptr;
    };
    for(const auto* name : {"analysisWindowSize", "adaptiveFirTapCount", "referenceChannel"}) {
        CAPTURE(juce::String(name));
        const auto expected = choices(p, name);
        auto* box = findBox(expected[0]);
        REQUIRE(box != nullptr);
        REQUIRE(box->getNumItems() == expected.size());
        for(int item = 0; item < expected.size(); ++item) {
            CHECK(box->getItemText(item) == expected[item]);
            CHECK(box->getItemId(item) == item + 1);
        }
    }

    auto* windowBox = findBox("512 samples");
    REQUIRE(windowBox != nullptr);
    windowBox->setSelectedId(2, juce::sendNotificationSync);
    CHECK(raw(p, "analysisWindowSize") == doctest::Approx(1));
    auto* tapBox = findBox("24 taps");
    REQUIRE(tapBox != nullptr);
    tapBox->setSelectedId(4, juce::sendNotificationSync);
    CHECK(raw(p, "adaptiveFirTapCount") == doctest::Approx(3));
}

TEST_CASE("refreshing translated text relabels option selectors without moving their items")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::editor::components::AnalysisPanel panel;
    const auto check = [&panel](const juce::String& samples, const juce::String& taps) {
        juce::ComboBox& window = panel.analysisWindowControl();
        juce::ComboBox& firTaps = panel.adaptiveFirTapsControl();
        REQUIRE(window.getNumItems() == 4);
        REQUIRE(firTaps.getNumItems() == 4);
        for(int item = 0; item < 4; ++item) {
            CAPTURE(item);
            CHECK(window.getItemId(item) == item + 1);
            CHECK(firTaps.getItemId(item) == item + 1);
            CHECK(window.getItemText(item) == juce::String(windowSamples[static_cast<size_t>(item)]) + " " + samples);
            CHECK(firTaps.getItemText(item) == juce::String(tapCounts[static_cast<size_t>(item)]) + " " + taps);
        }
    };
    check("samples", "taps");
    juce::LocalisedStrings::setCurrentMappings(
        new juce::LocalisedStrings("language: Test\n\"samples\" = \"muestras\"\n\"taps\" = \"coeficientes\"\n", false));
    panel.refreshStaticText();
    check("muestras", "coeficientes");
    juce::LocalisedStrings::setCurrentMappings(nullptr);
    panel.refreshStaticText();
    check("samples", "taps");
}

TEST_CASE("the reported tail covers lookahead, half the largest window and the longest FIR")
{
    Processor p;
    p.prepareToPlay(48000.0, 256);
    CHECK(p.getTailLengthSeconds() == doctest::Approx(0.2 + 0.5 + (2048.0 + 192.0) / 48000.0));
}
