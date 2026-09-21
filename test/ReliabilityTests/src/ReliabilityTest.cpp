#include "HeapActivity.h"
#include "DidiCompensator/PluginProcessor.h"
#include "DidiCompensator/JsonSerializer.h"
#include "DidiCompensator/core/AnalysisBuffer.h"

#include <doctest/doctest.h>
#include <array>
#include <cmath>
#include <cstdlib>
#include <vector>

using Processor = didi_compensator::AudioPluginAudioProcessor;

namespace {
void* volatile allocationSink = nullptr;
void setParameter(Processor& processor, const char* id, float value)
{
    auto* parameter = processor.getValueTreeState().getParameter(id);
    REQUIRE(parameter != nullptr);
    parameter->setValueNotifyingHost(parameter->convertTo0to1(value));
}

auto parameterValue(Processor& processor, const char* id) -> float
{
    return processor.getValueTreeState().getRawParameterValue(id)->load();
}

void loadJson(Processor& processor, const juce::String& json)
{
    processor.setStateInformation(json.toRawUTF8(), static_cast<int>(json.getNumBytesAsUTF8()));
}

auto savedState(Processor& processor) -> juce::String
{
    juce::MemoryBlock data;
    processor.getStateInformation(data);
    return data.toString();
}

void setChannels(Processor& processor, int channels)
{
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add(juce::AudioChannelSet::discreteChannels(channels));
    layout.outputBuses.add(juce::AudioChannelSet::discreteChannels(channels));
    REQUIRE(processor.setBusesLayout(layout));
}

void fillSignal(juce::AudioBuffer<float>& buffer, int offset)
{
    for(int channel = 0; channel < buffer.getNumChannels(); ++channel) {
        for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
            auto key = static_cast<uint32_t>(offset + sample - channel * 7);
            key = (key ^ (key >> 16)) * 0x45d9f3bu;
            key = (key ^ (key >> 16)) * 0x45d9f3bu;
            key ^= key >> 16;
            const auto value = static_cast<float>(key >> 8) / 16777216.0f - 0.5f;
            buffer.setSample(channel, sample, value * 0.5f);
        }
    }
}
} // namespace

TEST_CASE("old product-name JSON restores channel settings and parameters")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor processor;
    const auto fixture = juce::File(RELIABILITY_FIXTURE_DIR).getChildFile("didicompensate-v7.json");
    REQUIRE(fixture.existsAsFile());
    loadJson(processor, fixture.loadFileAsString());
    CHECK(parameterValue(processor, "referenceChannel") == doctest::Approx(1.0f));
    CHECK(parameterValue(processor, "analysisThreshold") == doctest::Approx(-48.0f));
    CHECK(parameterValue(processor, "minimumConfidence") == doctest::Approx(0.65f));
    CHECK(parameterValue(processor, "channel1PostGainDb") == doctest::Approx(-6.0f));
    CHECK(parameterValue(processor, "channel2PostGainDb") == doctest::Approx(3.0f));
    CHECK(parameterValue(processor, "invertChannel1Polarity") == doctest::Approx(1.0f));
    CHECK(parameterValue(processor, "adaptiveFirTapCount") == doctest::Approx(3.0f));
    CHECK(processor.getChannelDisplayName(0) == "Boom");
    CHECK(processor.getChannelDisplayName(1) == "Lav");
    CHECK_FALSE(processor.isChannelAlignmentEnabled(1));
    CHECK(processor.getAppearanceMode() == didi_compensator::AppearanceMode::light);
}

TEST_CASE("saved state has a stable identity independent of the display name")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor source;
    setParameter(source, "channel1PostGainDb", -9.0f);
    auto state = juce::JSON::parse(savedState(source));
    REQUIRE(state.getDynamicObject() != nullptr);
    CHECK(state["productId"].toString() == "com.didisounds.didicompensate");
    state.getDynamicObject()->setProperty("pluginName", "Future display name");
    Processor restored;
    loadJson(restored, juce::JSON::toString(state));
    CHECK(parameterValue(restored, "channel1PostGainDb") == doctest::Approx(-9.0f));
}

TEST_CASE("invalid foreign and future states leave the current session untouched")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor processor;
    setParameter(processor, "channel1PostGainDb", -3.0f);
    processor.setChannelDisplayName(0, "Keep this name");
    const auto before = savedState(processor);
    for(const auto* json : {"{",
                            "[]",
                            R"({"pluginName":"Another plugin","channel1PostGainDb":12})",
                            R"({"pluginName":"DidiCompensator","productId":"other.product","channel1PostGainDb":12})",
                            R"({"pluginName":"DidiCompensator","stateVersion":999,"channel1PostGainDb":12})",
                            R"({"pluginName":"DidiCompensator","stateVersion":7,"minimumConfidence":"invalid"})",
                            R"({"pluginName":"DidiCompensator","stateVersion":7,"channel1PostGainDb":1e309})"}) {
        loadJson(processor, json);
        CHECK(savedState(processor) == before);
    }
    processor.setStateInformation(nullptr, 0);
    CHECK(savedState(processor) == before);
}

#if defined(__APPLE__)
TEST_CASE("heap monitor detects C and C++ and JUCE allocations")
{
    heap_activity::start();
    auto* allocation = std::malloc(1234);
    allocationSink = allocation;
    std::free(allocation);
    auto counts = heap_activity::stop();
    CHECK(counts.allocations > 0);
    CHECK(counts.deallocations > 0);

    heap_activity::start();
    {
        std::vector<float> values(1024, 1.0f);
        juce::AudioBuffer<float> buffer(8, 2048);
        buffer.setSample(0, 0, values[0]);
        heap_activity::escape(values.data());
        heap_activity::escape(buffer.getReadPointer(0));
    }
    counts = heap_activity::stop();
    CHECK(counts.allocations >= 2);
    CHECK(counts.deallocations >= 2);
}

TEST_CASE("playback and parameter changes do not allocate or free heap memory")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    for(const int channels : {2, 8}) {
        CAPTURE(channels);
        Processor processor;
        setChannels(processor, channels);
        processor.prepareToPlay(48000.0, 128);
        juce::AudioBuffer<float> buffer(channels, 128);
        juce::MidiBuffer midi;
        setParameter(processor, "analysisThreshold", -80.0f);
        bool observedLearning = false;
        for(int block = 0; block < 512; ++block) {
            if(block % 64 == 0) {
                setParameter(processor, "analysisWindowSize", static_cast<float>((block / 64) % 4));
                setParameter(processor, "adaptiveFirTapCount", static_cast<float>((block / 64) % 4));
                setParameter(processor, "phaseAssistMode", static_cast<float>((block / 64) % 3));
                setParameter(processor, "adaptiveFirMode", static_cast<float>((block / 64) % 3));
                setParameter(processor, "referenceChannel", static_cast<float>((block / 64) % channels));
                setParameter(processor, "channel1PostGainDb", block % 128 == 0 ? 3.0f : -3.0f);
                setParameter(processor, "minimumConfidence", block % 128 == 0 ? 0.1f : 0.2f);
            }
            fillSignal(buffer, block * 128);
            heap_activity::start();
            processor.processBlock(buffer, midi);
            const auto counts = heap_activity::stop();
            observedLearning = observedLearning || processor.getUiState().adaptiveFirLearning.load();
            CAPTURE(block);
            CHECK(counts.allocations == 0);
            CHECK(counts.deallocations == 0);
        }
        CHECK(observedLearning);

        // Exercise bypass, disabled paths, reset requests and a host oversize callback.
        juce::AudioBuffer<float> largeBuffer(channels, 1537);
        for(int pass = 0; pass < 4; ++pass) {
            setParameter(processor, "compensationEnabled", pass % 2 == 0 ? 0.0f : 1.0f);
            processor.setChannelAlignmentEnabled(channels - 1, pass >= 2);
            fillSignal(largeBuffer, pass * 1537);
            heap_activity::start();
            processor.processBlock(largeBuffer, midi);
            const auto counts = heap_activity::stop();
            CHECK(counts.allocations == 0);
            CHECK(counts.deallocations == 0);
        }
    }
}
#endif

TEST_CASE("analysis history retains contiguous samples across arbitrary callback lengths")
{
    didi_compensator::core::AnalysisBuffer history;
    history.prepare(2, 512);
    history.setWindowSize(32);
    std::array<float, 32> linear {};
    int written = 0;
    for(const int count : {1, 0, 3, 17, 7, 9, 65, 2}) {
        juce::AudioBuffer<float> buffer(2, count);
        for(int sample = 0; sample < count; ++sample) {
            buffer.setSample(0, sample, static_cast<float>(written + sample + 1));
            buffer.setSample(1, sample, -static_cast<float>(written + sample + 1));
        }
        history.pushBuffer(&buffer);
        written += count;
        CHECK(history.isPrimed() == (written >= 32));
        for(int channel = 0; channel < 2; ++channel) {
            history.copyLinearBuffer(channel, linear.data());
            for(int sample = 0; sample < 32; ++sample) {
                const auto expected =
                    static_cast<float>(std::max(0, written - 31 + sample)) * (channel == 0 ? 1.0f : -1.0f);
                CHECK(linear[static_cast<size_t>(sample)] == doctest::Approx(expected));
            }
        }
    }
    history.setWindowSize(16);
    CHECK_FALSE(history.isPrimed());
}

TEST_CASE("state saving replaces an existing destination instead of appending JSON")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor processor;
    juce::MemoryBlock data;
    processor.getStateInformation(data);
    setParameter(processor, "channel1PostGainDb", -12.0f);
    processor.getStateInformation(data);
    juce::var parsed;
    REQUIRE(juce::JSON::parse(data.toString(), parsed).wasOk());
    CHECK(static_cast<float>(double(parsed["channel1PostGainDb"])) == doctest::Approx(-12.0f));
}

TEST_CASE("two through eight channels align with variable and oversized host callbacks")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    constexpr int totalSamples = 24576;
    std::vector<float> signal(totalSamples + 64);
    juce::Random random(9241);
    for(auto& value : signal)
        value = (random.nextFloat() - 0.5f) * 0.5f;

    for(const auto sampleRate : {44100.0, 96000.0}) {
        for(const int channels : {2, 3, 4, 5, 6, 7, 8}) {
            CAPTURE(sampleRate);
            CAPTURE(channels);
            Processor processor;
            setChannels(processor, channels);
            setParameter(processor, "analysisThreshold", -80.0f);
            processor.prepareToPlay(sampleRate, 128);
            juce::MidiBuffer midi;
            int offset = 0, iteration = 0;
            constexpr std::array<int, 7> sizes {0, 1, 63, 127, 251, 512, 1537};
            while(offset < totalSamples) {
                const auto count = std::min(sizes[static_cast<size_t>(iteration++ % 7)], totalSamples - offset);
                juce::AudioBuffer<float> buffer(channels, count);
                for(int channel = 0; channel < channels; ++channel) {
                    for(int sample = 0; sample < count; ++sample) {
                        buffer.setSample(
                            channel, sample, signal[static_cast<size_t>(offset + sample + 64 - 7 * channel)]);
                    }
                }
                processor.processBlock(buffer, midi);
                offset += count;
            }
            const auto& state = processor.getUiState();
            CHECK(state.analysisPrimed.load());
            CHECK(state.analysisWindowSamples.load() == 4096);
            for(int channel = 1; channel < channels; ++channel) {
                const auto& path = state.channels[static_cast<size_t>(channel)];
                CHECK(path.estimateAccepted.load());
                CHECK(std::abs(path.trackedLagSamples.load() - 7.0f * static_cast<float>(channel)) < 1.0f);
                CHECK(path.postCorrelation.load() > 0.95f);
            }
        }
    }
}

TEST_CASE("window changes retain the current compensation while the new analysis fills")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor processor;
    processor.prepareToPlay(48000.0, 128);
    setParameter(processor, "analysisThreshold", -80.0f);
    juce::AudioBuffer<float> buffer(2, 128);
    juce::MidiBuffer midi;
    std::vector<float> signal(161 * 128 + 64);
    juce::Random random(713);
    for(auto& value : signal) {
        value = (random.nextFloat() - 0.5f) * 0.5f;
    }
    const auto writeBlock = [&](int block) {
        for(int channel = 0; channel < 2; ++channel) {
            buffer.copyFrom(channel, 0, signal.data() + 64 + block * 128 - channel * 32, 128);
        }
    };
    for(int block = 0; block < 160; ++block) {
        writeBlock(block);
        processor.processBlock(buffer, midi);
    }
    const auto& state = processor.getUiState();
    const auto previousDelay = state.channels[0].appliedDelaySamples.load();
    REQUIRE(std::abs(previousDelay - 32.0f) < 1.0f);
    setParameter(processor, "analysisWindowSize", 2.0f);
    writeBlock(160);
    processor.processBlock(buffer, midi);
    CHECK_FALSE(state.analysisPrimed.load());
    CHECK(state.analysisWindowSamples.load() == 2048);
    CHECK(std::abs(state.channels[0].appliedDelaySamples.load() - previousDelay) < 0.1f);
    CHECK(buffer.getRMSLevel(0, 0, 128) > 0.01f);
}
