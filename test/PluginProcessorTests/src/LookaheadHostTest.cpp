#include "../../support/HostParameters.h"
#include "DidiCompensator/PluginEditor.h"
#include <doctest/doctest.h>

namespace {
using Processor = didi_compensator::AudioPluginAudioProcessor;
using didi_compensator::testing::set;
// Services due timers on this thread, the message thread, as its event loop would.
void runTimersUntilLatency(Processor& p, int latency)
{
    const auto deadline = juce::Time::getMillisecondCounter() + 2000;
    while(p.getLatencySamples() != latency && juce::Time::getMillisecondCounter() < deadline) {
        juce::Thread::sleep(5);
        juce::Timer::callPendingTimersSynchronously();
    }
}
auto find(juce::Component& parent, const juce::String& id) -> juce::Component*
{
    if(parent.getComponentID() == id)
        return &parent;
    for(auto* child : parent.getChildren())
        if(auto* result = find(*child, id))
            return result;
    return nullptr;
}
} // namespace

TEST_CASE("lookahead selector binds all choices and is saved with sessions")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor p;
    p.prepareToPlay(48000, 128);
    std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
    auto* selector = dynamic_cast<juce::ComboBox*>(find(*editor, "lookahead-selector"));
    REQUIRE(selector != nullptr);
    CHECK(selector->getNumItems() == 10);
    CHECK(selector->getSelectedId() == 1);
    CHECK_FALSE(p.getValueTreeState().getParameter("lookahead")->isAutomatable());
    selector->setSelectedId(4, juce::sendNotificationSync);
    CHECK(p.getValueTreeState().getRawParameterValue("lookahead")->load() == doctest::Approx(3));
    juce::MemoryBlock state;
    p.getStateInformation(state);
    CHECK(juce::JSON::parse(state.toString())["lookaheadIndex"] == juce::var(3));
    Processor restored;
    restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
    restored.prepareToPlay(96000, 64);
    CHECK(restored.getLatencySamples() == 1920);
    CHECK(restored.getUiState().lookaheadSamples == 1920);
    auto oldState = juce::JSON::parse(state.toString());
    oldState.getDynamicObject()->removeProperty("lookaheadIndex");
    oldState.getDynamicObject()->setProperty("stateVersion", 9);
    const auto json = juce::JSON::toString(oldState);
    restored.setStateInformation(json.toRawUTF8(), static_cast<int>(json.getNumBytesAsUTF8()));
    CHECK(restored.getValueTreeState().getRawParameterValue("lookahead")->load() == doctest::Approx(0));
    for(int index = 1; index <= didi_compensator::processing::maximumLookaheadIndex; ++index) {
        set(p, "lookahead", static_cast<float>(index));
        p.getStateInformation(state);
        restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        restored.prepareToPlay(96000, 64);
        const auto expected = didi_compensator::processing::lookaheadSamples(index, 96000);
        CHECK(restored.getLatencySamples() == expected);
        CHECK(restored.getUiState().lookaheadSamples == expected);
        CHECK(restored.getTailLengthSeconds() >= expected / 96000.0);
    }
    restored.resetToDefaultState();
    CHECK(restored.getValueTreeState().getRawParameterValue("lookahead")->load() == doctest::Approx(0));
}

TEST_CASE("lookahead updates audio immediately but notifies host latency off the callback")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor p;
    p.prepareToPlay(44100, 16);
    CHECK(p.getLatencySamples() == 0);
    set(p, "lookahead", 1);
    juce::AudioBuffer<float> block(2, 16);
    block.clear();
    juce::MidiBuffer midi;
    p.processBlock(block, midi);
    CHECK(p.getUiState().lookaheadSamples == 221);
    CHECK(p.getLatencySamples() == 0);
    runTimersUntilLatency(p, 221);
    CHECK(p.getLatencySamples() == 221);
    p.prepareToPlay(192000, 128);
    CHECK(p.getLatencySamples() == 960);
    CHECK(p.getTailLengthSeconds() > 0.5);
}

TEST_CASE("host bypass keeps common lookahead but removes manual gain and polarity")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor p;
    set(p, "lookahead", 2);
    set(p, "channel1PostGainDb", 12);
    set(p, "invertChannel1Polarity", 1);
    p.prepareToPlay(48000, 64);
    juce::AudioBuffer<float> block(2, 64);
    juce::MidiBuffer midi;
    for(int offset = 0; offset < 1024; offset += 64) {
        block.clear();
        if(offset == 0) {
            block.setSample(0, 0, 0.25f);
            block.setSample(1, 0, 0.5f);
        }
        p.processBlockBypassed(block, midi);
        for(int n = 0; n < 64; ++n) {
            CHECK(block.getSample(0, n) == doctest::Approx(offset + n == 480 ? 0.25f : 0.0f));
            CHECK(block.getSample(1, n) == doctest::Approx(offset + n == 480 ? 0.5f : 0.0f));
        }
    }
    CHECK(p.getLatencySamples() == 480);
}
