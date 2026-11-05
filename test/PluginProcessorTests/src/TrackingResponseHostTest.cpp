#include "../../support/ProcessorAccess.h"
#include "DidiCompensator/PluginEditor.h"
#include <doctest/doctest.h>

namespace {
auto findControl(juce::Component& parent, const juce::String& id) -> juce::Component*
{
    if(parent.getComponentID() == id)
        return &parent;
    for(auto* child : parent.getChildren())
        if(auto* result = findControl(*child, id))
            return result;
    return nullptr;
}
} // namespace

TEST_CASE("tracking response is visible bound and saved in every mode")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    didi_compensator::testing::ProcessorAccess processor;
    processor.prepareToPlay(44100, 128);
    std::unique_ptr<juce::AudioProcessorEditor> editor(processor.createEditor());
    auto* box = dynamic_cast<juce::ComboBox*>(findControl(*editor, "tracking-response-selector"));
    auto* warning = dynamic_cast<juce::Label*>(findControl(*editor, "tracking-response-warning"));
    REQUIRE(box != nullptr);
    REQUIRE(warning != nullptr);
    CHECK(box->isVisible());
    CHECK(box->getWidth() > 100);
    CHECK(box->getHeight() > 15);
    CHECK(editor->getLocalBounds().contains(editor->getLocalArea(box, box->getLocalBounds())));
    CHECK(box->getNumItems() == 5);
    CHECK(box->getSelectedId() == 2);
    CHECK(warning->getText().isEmpty());
    juce::MemoryBlock state;
    didi_compensator::AudioPluginAudioProcessor restored;
    for(int mode = 0; mode < 5; ++mode) {
        box->setSelectedId(mode + 1, juce::sendNotificationSync);
        CHECK(processor.getValueTreeState().getRawParameterValue("trackingResponse")->load() == doctest::Approx(mode));
        CHECK(warning->getText().isNotEmpty() == (mode == 0));
        processor.getStateInformation(state);
        const auto json = juce::JSON::parse(state.toString());
        CHECK(json["trackingResponseIndex"] == juce::var(mode));
        CHECK(json["stateVersion"] == juce::var(11));
        restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        CHECK(restored.getValueTreeState().getRawParameterValue("trackingResponse")->load() == doctest::Approx(mode));
        juce::AudioBuffer<float> block(2, 128);
        block.clear();
        juce::MidiBuffer midi;
        processor.processBlock(block, midi);
        // No telemetry reports the tracking response the engine runs with.
        CHECK(processor.trackingResponse() == didi_compensator::dsp::trackingResponseFromIndex(mode));
        CHECK(processor.getLatencySamples() == 0);
    }
    auto oldState = juce::JSON::parse(state.toString());
    oldState.getDynamicObject()->removeProperty("trackingResponseIndex");
    oldState.getDynamicObject()->setProperty("stateVersion", 10);
    const auto json = juce::JSON::toString(oldState);
    restored.setStateInformation(json.toRawUTF8(), static_cast<int>(json.getNumBytesAsUTF8()));
    CHECK(restored.getValueTreeState().getRawParameterValue("trackingResponse")->load() == doctest::Approx(1));
    restored.resetToDefaultState();
    CHECK(restored.getValueTreeState().getRawParameterValue("trackingResponse")->load() == doctest::Approx(1));
}
