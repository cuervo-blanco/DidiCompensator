// Checks the headless JsonSerializer against the plugin: its parameter map, JUCE's legacy XML container and the
// plugin name. The serializer's own behaviour is tested without a processor in PersistenceTests.
#include "DidiCompensator/JsonSerializer.h"
#include "DidiCompensator/ParameterIds.h"
#include "DidiCompensator/PluginProcessor.h"
#include <doctest/doctest.h>

#include <map>
#include <set>
#include <utility>
#include <vector>

namespace {
using didi_compensator::JsonSerializer;
using State = JsonSerializer::SessionState;
namespace ids = didi_compensator::parameter_ids;

auto serializeToString(const State& state) -> juce::String
{
    juce::MemoryOutputStream output;
    JsonSerializer::serialize(state, output);
    return output.toString();
}

auto visitAll(const State::Parameters& parameters) -> std::vector<std::pair<juce::String, float>>
{
    std::vector<std::pair<juce::String, float>> visited;
    JsonSerializer::visitParameters(
        parameters, [&visited](const juce::String& id, float value) { visited.emplace_back(id, value); });
    return visited;
}

auto withStoredLength(juce::MemoryBlock bytes, juce::uint32 length) -> juce::MemoryBlock
{
    static_cast<juce::uint32*>(bytes.getData())[1] = juce::ByteOrder::swapIfBigEndian(length);
    return bytes;
}
} // namespace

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

TEST_CASE("session serializer: legacy XML containers decode as juce::AudioProcessor::getXmlFromBinary does")
{
    juce::XmlElement parameters {JsonSerializer::parameterTreeType};
    auto* reference = parameters.createNewChildElement("PARAM");
    reference->setAttribute("id", ids::referenceChannel);
    reference->setAttribute("value", 3);
    auto* mix = parameters.createNewChildElement("PARAM");
    mix->setAttribute("id", ids::adaptiveFirMix);
    mix->setAttribute("value", 0.25);

    juce::MemoryBlock valid;
    juce::AudioProcessor::copyXmlToBinary(parameters, valid);
    juce::MemoryBlock otherRoot;
    juce::AudioProcessor::copyXmlToBinary(juce::XmlElement {"Other"}, otherRoot);
    auto wrongMagic = valid;
    static_cast<char*>(wrongMagic.getData())[0] ^= 1;
    auto trailingBytes = valid;
    trailingBytes.append("trailing", 8);
    const auto xmlLength = static_cast<juce::uint32>(valid.getSize() - 9);

    const std::vector<std::pair<const char*, juce::MemoryBlock>> containers {
        {"valid", valid},
        {"other root tag", otherRoot},
        {"header only", juce::MemoryBlock {valid.getData(), 8}},
        {"one byte of XML", juce::MemoryBlock {valid.getData(), 9}},
        {"wrong magic number", wrongMagic},
        {"zero length", withStoredLength(valid, 0)},
        {"negative length", withStoredLength(valid, 0xffffffffu)},
        {"length past the end", withStoredLength(valid, xmlLength * 2)},
        {"length cuts the XML", withStoredLength(valid, xmlLength / 2)},
        {"length includes the nul", withStoredLength(valid, xmlLength + 1)},
        {"trailing bytes", trailingBytes},
    };

    for(const auto& [name, bytes] : containers) {
        CAPTURE(name);
        const auto juceXml = juce::AudioProcessor::getXmlFromBinary(bytes.getData(), static_cast<int>(bytes.getSize()));
        const auto juceAccepts = juceXml != nullptr && juceXml->hasTagName(JsonSerializer::parameterTreeType);
        if(juce::String(name) == "valid")
            REQUIRE(juceAccepts);

        State restored;
        CHECK(JsonSerializer::deserialize(bytes.getData(), bytes.getSize(), restored).wasOk() == juceAccepts);
        if(juceAccepts) {
            juce::MemoryBlock canonical;
            juce::AudioProcessor::copyXmlToBinary(*juceXml, canonical);
            State expected;
            REQUIRE(JsonSerializer::deserialize(canonical.getData(), canonical.getSize(), expected).wasOk());
            CHECK(serializeToString(restored) == serializeToString(expected));
        }
    }
}

TEST_CASE("session serializer: the saved plugin name is the plugin's JucePlugin_Name")
{
    const auto json = juce::JSON::parse(serializeToString(State {}));
    CHECK(json["pluginName"].toString() == juce::String(JucePlugin_Name));
}
