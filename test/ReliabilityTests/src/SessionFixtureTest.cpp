#include "DidiCompensator/ParameterIds.h"
#include "DidiCompensator/PluginProcessor.h"

#include <doctest/doctest.h>

using Processor = didi_compensator::AudioPluginAudioProcessor;
using didi_compensator::AppearanceMode;
namespace ids = didi_compensator::parameter_ids;

namespace {
constexpr int channelCount = Processor::maximumSupportedChannelCount;

auto fixtureFile(const char* name) -> juce::File
{
    const auto file = juce::File(RELIABILITY_FIXTURE_DIR).getChildFile(name);
    REQUIRE(file.existsAsFile());
    return file;
}

auto fixtureText(const char* name) -> juce::String
{
    return fixtureFile(name).loadFileAsString();
}

void setParameter(Processor& processor, const juce::String& id, float value)
{
    auto* parameter = processor.getValueTreeState().getParameter(id);
    REQUIRE(parameter != nullptr);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

auto parameterValue(Processor& processor, const juce::String& id) -> float
{
    auto* value = processor.getValueTreeState().getRawParameterValue(id);
    REQUIRE(value != nullptr);
    return value->load();
}

void loadJson(Processor& processor, const juce::String& json)
{
    processor.setStateInformation(json.toRawUTF8(), static_cast<int>(json.getNumBytesAsUTF8()));
}

auto savedText(Processor& processor) -> juce::String
{
    juce::MemoryBlock data;
    processor.getStateInformation(data);
    return data.toString();
}

auto savedJson(Processor& processor) -> juce::var
{
    auto parsed = juce::JSON::parse(savedText(processor));
    REQUIRE(parsed.getDynamicObject() != nullptr);
    return parsed;
}

// Gives every value a non-default setting, so a default outcome differs from a kept one.
void presetSession(Processor& processor)
{
    setParameter(processor, "lookahead", 2.0f);
    setParameter(processor, "trackingResponse", 3.0f);
    for(int channel = 0; channel < channelCount; ++channel) {
        processor.setChannelDisplayName(channel, "Preset " + juce::String(channel + 1));
        processor.setChannelAlignmentEnabled(channel, false);
        setParameter(processor, "invertChannel" + juce::String(channel + 1) + "Polarity", 1.0f);
    }
    processor.setAppearanceMode(AppearanceMode::light);
}

void checkInverted(Processor& processor, int onlyChannel)
{
    for(int channel = 0; channel < channelCount; ++channel) {
        CAPTURE(channel);
        CHECK(parameterValue(processor, "invertChannel" + juce::String(channel + 1) + "Polarity")
              == doctest::Approx(channel == onlyChannel ? 1.0f : 0.0f));
    }
}

void checkDefaultChannelNamesAndEnables(Processor& processor)
{
    for(int channel = 0; channel < channelCount; ++channel) {
        CAPTURE(channel);
        CHECK(processor.getChannelDisplayName(channel) == "Channel " + juce::String(channel + 1));
        CHECK(processor.isChannelAlignmentEnabled(channel));
    }
}

auto legacyXmlBytes() -> juce::MemoryBlock
{
    const auto xml = juce::XmlDocument::parse(fixtureFile("didicompensate-legacy-parameters.xml"));
    REQUIRE(xml != nullptr);
    juce::MemoryBlock bytes;
    juce::AudioProcessor::copyXmlToBinary(*xml, bytes);
    return bytes;
}
} // namespace

TEST_CASE("session fixture: unversioned v1 migrates threshold, polarity fallback and adaptive FIR mode")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor processor;
    presetSession(processor);
    setParameter(processor, "analysisThreshold", -10.0f);
    loadJson(processor, fixtureText("didicompensate-v1-unversioned.json"));

    CHECK(parameterValue(processor, "analysisThreshold")
          == doctest::Approx(-28.0f)); // 0.04 gain = -27.96 dB, 0.5 dB step
    CHECK(parameterValue(processor, "minimumConfidence") == doctest::Approx(0.25f)); // stored as written
    checkInverted(processor, 2); // focusChannel 2 is zero-based, so channel 3 is inverted
    CHECK(parameterValue(processor, "adaptiveFirMode") == doctest::Approx(2.0f)); // enabled + legacy index 1 = Hold
    CHECK(parameterValue(processor, "adaptiveFirTapCount") == doctest::Approx(0.0f)); // key missing: default index
    CHECK(parameterValue(processor, "channel1PostGainDb") == doctest::Approx(-2.0f)); // stored as written
    CHECK(parameterValue(processor, "lookahead") == doctest::Approx(0.0f)); // key missing: default, not kept 2
    CHECK(parameterValue(processor, "trackingResponse") == doctest::Approx(1.0f)); // key missing: default, not kept 3
    checkDefaultChannelNamesAndEnables(processor); // missing names and enables restore defaults
    CHECK(processor.getAppearanceMode() == AppearanceMode::light); // no appearance key: pre-set value is kept
}

TEST_CASE("session fixture: v3 gain threshold, per-channel polarity, adaptive FIR mode and names")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor processor;
    presetSession(processor);
    loadJson(processor, fixtureText("didicompensate-v3.json"));

    CHECK(parameterValue(processor, "analysisThreshold") == doctest::Approx(-20.0f)); // 0.1 gain = -20 dB
    checkInverted(processor, 0); // an invertChannelNPolarity key disables the focusChannel fallback
    CHECK(parameterValue(processor, "adaptiveFirMode") == doctest::Approx(0.0f)); // legacy disabled = Off
    CHECK(parameterValue(processor, "adaptiveFirTapCount") == doctest::Approx(2.0f)); // stored as written
    CHECK(processor.getChannelDisplayName(0) == "Lav"); // "  Lav  " is trimmed
    CHECK(processor.getChannelDisplayName(1) == "Channel 2"); // empty name falls back to the default
    CHECK(processor.getChannelDisplayName(2) == "Channel 3"); // key missing: default
    CHECK(processor.isChannelAlignmentEnabled(0)); // enable keys missing: true, not kept false
    CHECK(processor.isChannelAlignmentEnabled(7));
    CHECK(processor.getAppearanceMode() == AppearanceMode::system); // stored as written
    CHECK(parameterValue(processor, "lookahead") == doctest::Approx(0.0f)); // key missing: default
    CHECK(parameterValue(processor, "trackingResponse") == doctest::Approx(1.0f)); // key missing: default
}

TEST_CASE("session fixture: v4 reads the threshold as dBFS and the adaptive FIR mode as Off/Auto/Hold")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor processor;
    presetSession(processor);
    setParameter(processor, ids::analysisThreshold, -10.0f);
    setParameter(processor, ids::adaptiveFirMode, 2.0f);
    loadJson(processor, fixtureText("didicompensate-v4.json"));

    CHECK(parameterValue(processor, ids::analysisThreshold)
          == doctest::Approx(-40.0f)); // stored in dBFS, not as linear gain (would clamp to -96 dB)
    CHECK(parameterValue(processor, ids::adaptiveFirMode)
          == doctest::Approx(1.0f)); // Auto as written, not remapped by the legacy enable flag (would be Off)
    CHECK(parameterValue(processor, ids::adaptiveFirEnabled)
          == doctest::Approx(1.0f)); // derived from the mode, not from the fixture's synthetic false key
    CHECK(parameterValue(processor, ids::minimumConfidence) == doctest::Approx(0.3f)); // stored as written
    CHECK(parameterValue(processor, ids::adaptiveFirTapCount) == doctest::Approx(1.0f)); // stored as written
    CHECK(parameterValue(processor, ids::lookahead) == doctest::Approx(0.0f)); // key missing: default, not kept 2
}

TEST_CASE("session fixture: v9 calibration restores and resets lookahead and tracking response")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor processor;
    presetSession(processor);
    loadJson(processor, fixtureText("didicompensate-v9.json"));

    CHECK(parameterValue(processor, "lookahead") == doctest::Approx(0.0f)); // key missing: default, not kept 2
    CHECK(parameterValue(processor, "trackingResponse") == doctest::Approx(1.0f)); // key missing: default, not kept 3
    CHECK(parameterValue(processor, "adaptiveFirMode") == doctest::Approx(2.0f)); // stored as written
    CHECK(parameterValue(processor, "adaptiveFirTapCount") == doctest::Approx(0.0f)); // 24 taps

    const auto saved = savedJson(processor);
    const auto calibration = saved["firCalibration"];
    REQUIRE(calibration.getDynamicObject() != nullptr);
    CHECK(int(calibration["taps"]) == 24); // restored calibration is saved again
    CHECK(int(calibration["reference"]) == 0);
    CHECK(int(calibration["target"]) == 1);
    CHECK(double(calibration["sampleRate"]) == doctest::Approx(48000.0));
    CHECK(double(calibration["learned"][0]) == doctest::Approx(1.0)); // leading coefficient of the fixture
}

TEST_CASE("session fixture: v10 restores lookahead and a v8 copy without productId is rejected")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    const auto text = fixtureText("didicompensate-v10.json");

    Processor rejecting;
    presetSession(rejecting);
    const auto before = savedText(rejecting);
    auto copy = juce::JSON::parse(text);
    REQUIRE(copy.getDynamicObject() != nullptr);
    copy.getDynamicObject()->removeProperty("productId");
    copy.getDynamicObject()->setProperty("stateVersion", 8);
    loadJson(rejecting, juce::JSON::toString(copy));
    CHECK(savedText(rejecting) == before); // state from v8 on must carry the productId

    Processor processor;
    presetSession(processor);
    setParameter(processor, "trackingResponse", 3.0f);
    loadJson(processor, text);
    CHECK(parameterValue(processor, "lookahead") == doctest::Approx(2.0f)); // stored as written
    CHECK(parameterValue(processor, "trackingResponse") == doctest::Approx(1.0f)); // key missing: default, not kept 3
    CHECK(parameterValue(processor, "adaptiveFirMode") == doctest::Approx(2.0f)); // stored as written
}

TEST_CASE("session fixture: v11 golden file is a save fixed point")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor processor;
    const auto golden = fixtureText("didicompensate-v11.json");
    loadJson(processor, golden);
    CHECK(savedText(processor).trimEnd() == golden.trimEnd());
}

TEST_CASE("session fixture: legacy parameters XML restores through the legacy path")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor processor;
    loadJson(processor, fixtureText("didicompensate-v9.json"));
    REQUIRE(savedJson(processor)["firCalibration"].getDynamicObject() != nullptr);
    setParameter(processor, "lookahead", 2.0f);
    setParameter(processor, "trackingResponse", 3.0f);
    setParameter(processor, "channel8PostGainDb", 5.0f);
    setParameter(processor, ids::adaptiveFirTapCount, 2.0f);
    processor.setChannelDisplayName(0, "Keep");
    processor.setChannelAlignmentEnabled(2, false);
    processor.setAppearanceMode(AppearanceMode::light);

    const auto bytes = legacyXmlBytes();
    processor.setStateInformation(bytes.getData(), static_cast<int>(bytes.getSize()));

    CHECK(parameterValue(processor, "compensationEnabled") == doctest::Approx(1.0f)); // stored as written
    CHECK(parameterValue(processor, "referenceChannel") == doctest::Approx(1.0f)); // stored as written
    CHECK(parameterValue(processor, "analysisThreshold")
          == doctest::Approx(-26.0f)); // 0.051 gain = -25.85 dB, 0.5 dB step
    CHECK(parameterValue(processor, "minimumConfidence") == doctest::Approx(0.42f)); // stored as written
    CHECK(parameterValue(processor, "analysisWindowSize") == doctest::Approx(1.0f)); // stored as written
    CHECK(parameterValue(processor, "framesPerSecond") == doctest::Approx(4.0f)); // stored as written
    CHECK(parameterValue(processor, "invertChannel2Polarity") == doctest::Approx(1.0f)); // stored as written
    CHECK(parameterValue(processor, "channel1PostGainDb") == doctest::Approx(-3.0f)); // stored as written
    CHECK(parameterValue(processor, "phaseAssistMode") == doctest::Approx(1.0f)); // stored as written
    CHECK(parameterValue(processor, "adaptiveFirEnabled") == doctest::Approx(1.0f)); // stored as written
    CHECK(parameterValue(processor, "adaptiveFirMode") == doctest::Approx(2.0f)); // enabled + legacy index 1 = Hold
    CHECK(parameterValue(processor, "adaptiveFirMix") == doctest::Approx(0.57f)); // stored as written
    CHECK(parameterValue(processor, "adaptiveFirIntensity") == doctest::Approx(0.73f)); // stored as written
    CHECK(parameterValue(processor, "lookahead") == doctest::Approx(0.0f)); // legacy restore: default, not kept 2
    CHECK(parameterValue(processor, "trackingResponse")
          == doctest::Approx(1.0f)); // legacy restore: default, not kept 3
    CHECK(parameterValue(processor, "channel8PostGainDb") == doctest::Approx(0.0f)); // absent from XML: default 0 dB
    CHECK(parameterValue(processor, ids::adaptiveFirTapCount)
          == doctest::Approx(0.0f)); // absent from XML: default index 0, not kept 2
    CHECK(processor.getChannelDisplayName(0) == "Keep"); // names are untouched
    CHECK_FALSE(processor.isChannelAlignmentEnabled(2)); // enables are untouched
    CHECK(processor.getAppearanceMode() == AppearanceMode::light); // appearance is untouched
    CHECK_FALSE(savedJson(processor).hasProperty("firCalibration")); // calibration is cleared
}
