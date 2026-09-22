#include "HeapActivity.h"
#include "DidiCompensator/PluginProcessor.h"
#include "DidiCompensator/JsonSerializer.h"
#include "DidiCompensator/core/AnalysisBuffer.h"
#include "DidiCompensator/PluginEditor.h"
#include "DidiCompensator/core/AtomicSnapshot.h"
#include "DidiCompensator/processing/OutputStage.h"

#include <doctest/doctest.h>
#include <array>
#include <cmath>
#include <cstdlib>
#include <vector>
#include <thread>

using Processor = didi_compensator::AudioPluginAudioProcessor;

namespace {
[[maybe_unused]] void* volatile allocationSink = nullptr;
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

#if DIDI_HEAP_MONITOR_ENABLED
TEST_CASE("heap monitor initializes safely on fresh threads and excludes other threads")
{
    for(int attempt = 0; attempt < 8; ++attempt) {
        std::atomic<bool> ready {false};
        std::atomic<bool> begin {false};
        std::atomic<bool> finished {false};
        heap_activity::Counts workerCounts;
        std::thread worker([&] {
            ready.store(true);
            while(! begin.load())
                std::this_thread::yield();
            heap_activity::start();
            for(int i = 0; i < 7; ++i) {
                auto* memory = std::malloc(1234);
                heap_activity::escape(memory);
                std::free(memory);
            }
            workerCounts = heap_activity::stop();
            finished.store(true);
        });
        while(! ready.load())
            std::this_thread::yield();
        heap_activity::start();
        begin.store(true);
        while(! finished.load())
            std::this_thread::yield();
        const auto mainCounts = heap_activity::stop();
        worker.join();
        CHECK(mainCounts.allocations == 0);
        CHECK(mainCounts.deallocations == 0);
        CHECK(workerCounts.allocations == 7);
        CHECK(workerCounts.deallocations == 7);
    }
}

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
                setParameter(processor, "lookahead", static_cast<float>((block / 64) % 10));
                setParameter(processor, "trackingResponse", static_cast<float>((block / 64) % 5));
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
            observedLearning = observedLearning || processor.getUiState().adaptiveFirLearning;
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
            CHECK(state.analysisPrimed);
            CHECK(state.analysisWindowSamples == 4096);
            for(int channel = 1; channel < channels; ++channel) {
                const auto& path = state.channels[static_cast<size_t>(channel)];
                CHECK(path.estimateAccepted);
                CHECK(std::abs(path.trackedLagSamples - 7.0f * static_cast<float>(channel)) < 1.0f);
                CHECK(path.postCorrelation > 0.95f);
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
    const auto previousDelay = state.channels[0].appliedDelaySamples;
    REQUIRE(std::abs(previousDelay - 32.0f) < 1.0f);
    setParameter(processor, "analysisWindowSize", 2.0f);
    writeBlock(160);
    processor.processBlock(buffer, midi);
    const auto refreshed = processor.getUiState();
    CHECK_FALSE(refreshed.analysisPrimed);
    CHECK(refreshed.analysisWindowSamples == 2048);
    CHECK(std::abs(refreshed.channels[0].appliedDelaySamples - previousDelay) < 0.1f);
    CHECK(buffer.getRMSLevel(0, 0, 128) > 0.01f);
}

TEST_CASE("disabled selected reference uses one enabled reference without an editor")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor processor;
    setChannels(processor, 4);
    processor.prepareToPlay(48000.0, 128);
    setParameter(processor, "analysisThreshold", -80.0f);
    processor.setChannelAlignmentEnabled(0, false);
    juce::AudioBuffer<float> buffer(4, 128);
    juce::MidiBuffer midi;
    for(int block = 0; block < 200; ++block) {
        fillSignal(buffer, block * 128);
        processor.processBlock(buffer, midi);
    }
    const auto& state = processor.getUiState();
    CHECK(state.referenceChannel == 1);
    CHECK(state.channels[1].trackedLagSamples == doctest::Approx(0.0f));
    CHECK(state.channels[0].appliedDelaySamples == doctest::Approx(0.0f));
    CHECK_FALSE(state.channels[0].analysisEnabled);
    CHECK(state.channels[2].trackedLagSamples == doctest::Approx(7.0f).epsilon(0.01));
    for(int channel = 0; channel < 4; ++channel)
        processor.setChannelAlignmentEnabled(channel, false);
    for(int block = 200; block < 220; ++block) {
        fillSignal(buffer, block * 128);
        processor.processBlock(buffer, midi);
    }
    for(const auto& channel : processor.getUiState().channels)
        CHECK(channel.appliedDelaySamples == doctest::Approx(0.0f));
}

TEST_CASE("Default is a request and never mutates published audio state on the caller thread")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor processor;
    processor.prepareToPlay(48000.0, 128);
    setParameter(processor, "analysisThreshold", -80.0f);
    juce::AudioBuffer<float> buffer(2, 128);
    juce::MidiBuffer midi;
    for(int block = 0; block < 100; ++block) {
        fillSignal(buffer, block * 128);
        processor.processBlock(buffer, midi);
    }
    REQUIRE(processor.getUiState().analysisPrimed);
    processor.resetToDefaultState();
    CHECK(processor.getUiState().analysisPrimed);
    fillSignal(buffer, 100 * 128);
    processor.processBlock(buffer, midi);
    CHECK_FALSE(processor.getUiState().analysisPrimed);
}

TEST_CASE("FIR Hold restores the learned sound into a fresh processor")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor source;
    source.prepareToPlay(48000.0, 128);
    setParameter(source, "analysisThreshold", -80.0f);
    setParameter(source, "adaptiveFirMode", 1.0f);
    setParameter(source, "adaptiveFirMix", 1.0f);
    setParameter(source, "adaptiveFirIntensity", 1.0f);
    juce::AudioBuffer<float> buffer(2, 128);
    juce::MidiBuffer midi;
    const auto fill = [&](int block) {
        fillSignal(buffer, block * 128);
        for(int sample = 0; sample < 128; ++sample) {
            const auto dry = buffer.getSample(0, sample);
            const auto previous = sample > 0 ? buffer.getSample(1, sample - 1) : 0.0f;
            buffer.setSample(1, sample, dry);
            buffer.setSample(0, sample, dry + 0.2f * previous);
        }
    };
    for(int block = 0; block < 400; ++block) {
        fill(block);
        source.processBlock(buffer, midi);
    }
    setParameter(source, "adaptiveFirMode", 2.0f);
    fill(400);
    source.processBlock(buffer, midi);
    REQUIRE(source.getUiState().adaptiveFirActive);
    juce::MemoryBlock saved;
    source.getStateInformation(saved);
    Processor restored;
    restored.setStateInformation(saved.getData(), static_cast<int>(saved.getSize()));
    restored.prepareToPlay(48000.0, 128);
    for(int block = 401; block < 600; ++block) {
        fill(block);
        restored.processBlock(buffer, midi);
    }
    CHECK(restored.getUiState().adaptiveFirModeIndex == 2);
    CHECK(restored.getUiState().adaptiveFirActive);
    CHECK(restored.getUiState().adaptiveFirAfterCorrelation
          > restored.getUiState().adaptiveFirBeforeCorrelation + 0.005f);
}

TEST_CASE("snapshot readers never receive a partially published frame")
{
    struct Frame {
        uint64_t revision {0};
        std::array<uint64_t, 128> values {};
    };
    didi_compensator::core::AtomicSnapshot<Frame> snapshot;
    std::atomic<bool> finished {false};
    std::thread publisher([&] {
        Frame frame;
        for(uint64_t revision = 1; revision <= 10000; ++revision) {
            frame.revision = revision;
            frame.values.fill(revision);
            snapshot.publish(frame);
        }
        finished.store(true);
    });
    bool consistent = true;
    Frame frame;
    do {
        if(snapshot.tryRead(frame))
            for(const auto value : frame.values)
                consistent = consistent && value == frame.revision;
    } while(! finished.load());
    publisher.join();
    CHECK(consistent);
    REQUIRE(snapshot.tryRead(frame));
    CHECK(frame.revision == 10000);
}

TEST_CASE("preset recall reset and channel metadata can run alongside processing")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor source;
    setParameter(source, "analysisThreshold", -30.0f);
    setParameter(source, "minimumConfidence", 0.3f);
    juce::MemoryBlock first, second;
    source.getStateInformation(first);
    setParameter(source, "analysisThreshold", -60.0f);
    setParameter(source, "minimumConfidence", 0.6f);
    source.getStateInformation(second);
    Processor processor;
    processor.prepareToPlay(48000.0, 128);
    std::atomic<bool> finished {false}, coherent {true};
    std::thread audio([&] {
        juce::AudioBuffer<float> buffer(2, 128);
        juce::MidiBuffer midi;
        int block = 0;
        do {
            fillSignal(buffer, block++ * 128);
            processor.processBlock(buffer, midi);
            const auto state = processor.getUiState();
            const auto matches = [&](float threshold, float confidence) {
                return std::abs(state.analysisThreshold - threshold) < 0.01f
                       && std::abs(state.minimumConfidence - confidence) < 0.001f;
            };
            if(! matches(-34.0f, 0.1f) && ! matches(-30.0f, 0.3f) && ! matches(-60.0f, 0.6f))
                coherent.store(false);
            for(int channel = 0; channel < 2; ++channel)
                for(int sample = 0; sample < 128; ++sample)
                    if(! std::isfinite(buffer.getSample(channel, sample)))
                        coherent.store(false);
        } while(! finished.load());
    });
    std::thread metadata([&] {
        for(int iteration = 0; iteration < 200; ++iteration) {
            processor.setChannelDisplayName(0, "Boom " + juce::String(iteration));
            (void) processor.getChannelDisplayName(0);
            juce::MemoryBlock data;
            processor.getStateInformation(data);
        }
    });
    for(int iteration = 0; iteration < 100; ++iteration) {
        const auto& state = iteration % 2 == 0 ? first : second;
        processor.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        if(iteration % 7 == 0)
            processor.resetToDefaultState();
    }
    metadata.join();
    finished.store(true);
    audio.join();
    CHECK(coherent.load());
}

TEST_CASE("output transitions are sample-timed and bounded")
{
    using namespace didi_compensator::processing;
    for(const int blockSize : {1, 64, 128, 512}) {
        OutputStage output;
        output.prepare(48000.0, 2, blockSize);
        Settings settings;
        juce::AudioBuffer<float> buffer(2, blockSize);
        for(int channel = 0; channel < 2; ++channel)
            for(int sample = 0; sample < blockSize; ++sample)
                buffer.setSample(channel, sample, 0.25f);
        output.capture(buffer, settings);
        output.apply(buffer);
        settings.inverted[0] = true;
        settings.gainDb[1] = -12.0f;
        float previous = 0.25f;
        for(int offset = 0; offset < 1024; offset += blockSize) {
            for(int channel = 0; channel < 2; ++channel)
                for(int sample = 0; sample < blockSize; ++sample)
                    buffer.setSample(channel, sample, 0.25f);
            output.capture(buffer, settings);
            output.apply(buffer);
            for(int sample = 0; sample < blockSize; ++sample) {
                const auto value = buffer.getSample(0, sample);
                CHECK(std::abs(value - previous) <= 0.0021f);
                previous = value;
            }
        }
        CHECK(previous == doctest::Approx(-0.25f));
        CHECK(buffer.getSample(1, blockSize - 1) == doctest::Approx(0.25f * juce::Decibels::decibelsToGain(-12.0f)));
    }
}

TEST_CASE("two editors retain independent appearance on repaint and reopen")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor dark, light;
    dark.setAppearanceMode(didi_compensator::AppearanceMode::dark);
    light.setAppearanceMode(didi_compensator::AppearanceMode::light);
    std::unique_ptr<juce::AudioProcessorEditor> first(dark.createEditor());
    const auto pixel = [](juce::AudioProcessorEditor& editor) {
        return editor.createComponentSnapshot(editor.getLocalBounds()).getPixelAt(2, 2);
    };
    const auto expected = pixel(*first);
    {
        std::unique_ptr<juce::AudioProcessorEditor> second(light.createEditor());
        CHECK(pixel(*second) != expected);
        CHECK(pixel(*first) == expected);
    }
    CHECK(pixel(*first) == expected);
    first.reset(dark.createEditor());
    CHECK(pixel(*first) == expected);
}

TEST_CASE("invalid learned correction rejects the whole preset")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor processor;
    setParameter(processor, "channel1PostGainDb", -3.0f);
    processor.setChannelDisplayName(0, "Do not replace");
    const auto before = savedState(processor);
    auto parsed = juce::JSON::parse(before);
    parsed.getDynamicObject()->setProperty("channel1PostGainDb", 12.0f);
    auto* calibration = new juce::DynamicObject();
    calibration->setProperty("reference", 0);
    calibration->setProperty("target", 1);
    calibration->setProperty("taps", 24);
    calibration->setProperty("sampleRate", 48000.0);
    calibration->setProperty("learned", juce::Array<juce::var> {1.0});
    calibration->setProperty("applied", juce::Array<juce::var> {1.0});
    parsed.getDynamicObject()->setProperty("firCalibration", juce::var(calibration));
    loadJson(processor, juce::JSON::toString(parsed));
    CHECK(savedState(processor) == before);
}
