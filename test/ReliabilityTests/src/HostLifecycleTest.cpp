#include "DidiCompensator/PluginProcessor.h"
#include "HeapActivity.h"
#include <doctest/doctest.h>
#include <array>
#include <barrier>
#include <bit>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <vector>

namespace {
using Processor = didi_compensator::AudioPluginAudioProcessor;

void parameter(Processor& p, const char* id, float value)
{
    auto* control = p.getValueTreeState().getParameter(id);
    REQUIRE(control != nullptr);
    control->setValueNotifyingHost(control->convertTo0to1(value));
}

void layout(Processor& p, int channels)
{
    juce::AudioProcessor::BusesLayout buses;
    buses.inputBuses.add(juce::AudioChannelSet::discreteChannels(channels));
    buses.outputBuses = buses.inputBuses;
    REQUIRE(p.setBusesLayout(buses));
}

auto signal(int position) -> float
{
    auto x = static_cast<uint32_t>(position);
    x = (x ^ (x >> 16)) * 0x45d9f3bu;
    x = (x ^ (x >> 16)) * 0x45d9f3bu;
    return (static_cast<float>((x ^ (x >> 16)) >> 8) / 16777216.0f - 0.5f) * 0.4f;
}

void fill(juce::AudioBuffer<float>& buffer, int offset, int seed = 0)
{
    for(int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for(int sample = 0; sample < buffer.getNumSamples(); ++sample)
            buffer.setSample(channel, sample, signal(offset + sample - channel * 11 + seed * 100003));
}

void configure(Processor& p, int channels, double rate, int block, bool offline, int seed = 0)
{
    layout(p, channels);
    parameter(p, "analysisThreshold", -80);
    parameter(p, "phaseAssistMode", 2);
    parameter(p, "adaptiveFirMode", 1);
    parameter(p, "adaptiveFirTapCount", 3);
    parameter(p, "channel1PostGainDb", -static_cast<float>(seed));
    p.setNonRealtime(offline);
    p.prepareToPlay(rate, block);
}

// Kept outside the measured callback: host buffer allocation is not DSP work.
auto render(Processor& p, int channels, int blockSize, int samples, int seed = 0) -> std::vector<float>
{
    std::vector<float> output;
    output.reserve(static_cast<size_t>(samples * channels));
    juce::AudioBuffer<float> block(channels, blockSize);
    juce::MidiBuffer midi;
    for(int offset = 0; offset < samples; offset += blockSize) {
        fill(block, offset, seed);
        p.processBlock(block, midi);
        for(int sample = 0; sample < blockSize; ++sample)
            for(int channel = 0; channel < channels; ++channel)
                output.push_back(block.getSample(channel, sample));
    }
    return output;
}

void checkFinite(const std::vector<float>& samples)
{
    CHECK(std::all_of(samples.begin(), samples.end(), [](float x) { return std::isfinite(x) && std::abs(x) < 4; }));
}
} // namespace

TEST_CASE("host: simultaneous instances match isolated renders with independent settings")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    constexpr size_t count = 7;
    std::array<std::unique_ptr<Processor>, count> processors;
    std::array<std::vector<float>, count> isolated, concurrent;
    for(size_t i = 0; i < count; ++i) {
        const auto channels = static_cast<int>(i) + 2;
        Processor reference;
        configure(reference, channels, 48000, 128, false, channels);
        isolated[i] = render(reference, channels, 128, 16384, channels);
        processors[i] = std::make_unique<Processor>();
        configure(*processors[i], channels, 48000, 128, false, channels);
    }
    std::barrier start(static_cast<std::ptrdiff_t>(count));
    std::array<std::thread, count> workers;
    for(size_t i = 0; i < count; ++i)
        workers[i] = std::thread([&, i] {
            const auto channels = static_cast<int>(i) + 2;
            start.arrive_and_wait();
            concurrent[i] = render(*processors[i], channels, 128, 16384, channels);
        });
    for(auto& worker : workers)
        worker.join();
    for(size_t i = 0; i < count; ++i) {
        CAPTURE(i);
        CHECK(concurrent[i] == isolated[i]);
        checkFinite(concurrent[i]);
        CHECK(processors[i]->getUiState().alignmentErrorSamples < 0.5f);
        processors[i]->releaseResources();
    }
}

TEST_CASE("host: offline rendering matches live processing and does not depend on wall time")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    for(int channels : {2, 4, 8}) {
        CAPTURE(channels);
        Processor live, offline;
        configure(live, channels, 96000, 64, false);
        configure(offline, channels, 96000, 64, true);
        const auto expected = render(live, channels, 64, 16384);
        const auto actual = render(offline, channels, 64, 16384);
        CHECK(actual == expected);
        checkFinite(actual);
        CHECK(offline.getUiState().alignmentErrorSamples < 0.5f);
        offline.setNonRealtime(false);
        CHECK(render(offline, channels, 64, 4096) == render(live, channels, 64, 4096));
    }
}

TEST_CASE("host: device changes and repeated prepare discard old audio but preserve session settings")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor reused;
    reused.setChannelDisplayName(0, "Boom");
    constexpr std::array rates {44100.0, 48000.0, 88200.0, 96000.0, 192000.0};
    constexpr std::array sizes {16, 64, 127, 256, 1024};
    for(int cycle = 0; cycle < 15; ++cycle) {
        CAPTURE(cycle);
        const auto channels = 2 + cycle % 7;
        const auto rate = rates[static_cast<size_t>(cycle % 5)];
        const auto size = sizes[static_cast<size_t>(cycle % 5)];
        // Some hosts prepare again without a preceding release; others release twice.
        if(cycle % 2 == 0) {
            reused.releaseResources();
            reused.releaseResources();
        }
        configure(reused, channels, rate, size, cycle % 2 == 0, cycle);
        parameter(reused, "adaptiveFirMode", 0);
        Processor fresh;
        configure(fresh, channels, rate, size, cycle % 2 == 0, cycle);
        parameter(fresh, "adaptiveFirMode", 0);
        const auto actual = render(reused, channels, size, 8192);
        CHECK(actual == render(fresh, channels, size, 8192));
        checkFinite(actual);
        const auto state = reused.getUiState();
        CHECK(state.sampleRateHz == doctest::Approx(rate));
        CHECK(state.inputChannelCount == channels);
        CHECK(state.alignmentErrorSamples < 0.5f);
        CHECK(reused.getChannelDisplayName(0) == "Boom");
    }
}

TEST_CASE("host: oversized offline callbacks match bounded live callbacks sample for sample")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor live, offline;
    configure(live, 8, 48000, 128, false);
    configure(offline, 8, 48000, 128, true);
    CHECK(render(live, 8, 128, 16384) == render(offline, 8, 2048, 16384));
}

TEST_CASE("host: zero-length callbacks do not advance gain ramps or audio history")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor continuous, interrupted;
    configure(continuous, 2, 48000, 64, false);
    configure(interrupted, 2, 48000, 64, false);
    CHECK(render(continuous, 2, 64, 8192) == render(interrupted, 2, 64, 8192));
    parameter(continuous, "channel1PostGainDb", -12);
    parameter(interrupted, "channel1PostGainDb", -12);
    juce::AudioBuffer<float> empty(2, 0);
    juce::MidiBuffer midi;
    for(int i = 0; i < 100; ++i)
        interrupted.processBlock(empty, midi);
    CHECK(interrupted.getUiState().processedSamples == 8192);
    CHECK(render(continuous, 2, 64, 4096) == render(interrupted, 2, 64, 4096));
}

TEST_CASE("host: empty variable and oversized callbacks preserve buffer guards without heap activity")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    constexpr int capacity = 1537;
    constexpr float guard = 12345.0f;
    for(int channels = 2; channels <= 8; ++channels) {
        CAPTURE(channels);
        Processor p;
        configure(p, channels, 48000, 64, false);
        std::array<std::array<float, capacity + 2>, 8> storage;
        std::array<float*, 8> pointers {};
        for(int channel = 0; channel < channels; ++channel)
            pointers[static_cast<size_t>(channel)] = storage[static_cast<size_t>(channel)].data() + 1;
        juce::MidiBuffer midi;
        uint64_t elapsed = 0;
        for(int cycle = 0; cycle < 12; ++cycle)
            for(int size : {0, 1, 3, 31, 64, 257, capacity}) {
                for(auto& row : storage)
                    row.fill(guard);
                juce::AudioBuffer<float> block(pointers.data(), channels, size);
                fill(block, static_cast<int>(elapsed));
                heap_activity::start();
                p.processBlock(block, midi);
                const auto activity = heap_activity::stop();
                elapsed += static_cast<uint64_t>(size);
#if DIDI_HEAP_MONITOR_ENABLED
                CHECK(activity.allocations == 0);
                CHECK(activity.deallocations == 0);
#else
                juce::ignoreUnused(activity);
#endif
                for(int channel = 0; channel < channels; ++channel) {
                    const auto& row = storage[static_cast<size_t>(channel)];
                    CHECK(std::bit_cast<uint32_t>(row.front()) == std::bit_cast<uint32_t>(guard));
                    CHECK(std::all_of(row.begin() + size + 1, row.end(), [guard](float x) {
                        return std::bit_cast<uint32_t>(x) == std::bit_cast<uint32_t>(guard);
                    }));
                    CHECK(
                        std::all_of(row.begin() + 1, row.begin() + size + 1, [](float x) { return std::isfinite(x); }));
                }
                CHECK(p.getUiState().processedSamples == elapsed);
            }
    }
}

TEST_CASE("host: session recall survives repeated construction and release")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    Processor source;
    configure(source, 8, 48000, 128, true);
    source.setChannelDisplayName(7, "Room");
    source.setChannelAlignmentEnabled(6, false);
    parameter(source, "channel8PostGainDb", -6);
    parameter(source, "invertChannel8Polarity", 1);
    render(source, 8, 128, 16384);
    parameter(source, "adaptiveFirMode", 2);
    juce::MemoryBlock state;
    source.getStateInformation(state);
    for(int cycle = 0; cycle < 12; ++cycle) {
        Processor restored;
        layout(restored, 8);
        // Both host orderings: restore before or after prepare.
        if(cycle % 2 == 0)
            restored.prepareToPlay(48000, 128);
        restored.setStateInformation(state.getData(), static_cast<int>(state.getSize()));
        if(cycle % 2 != 0)
            restored.prepareToPlay(48000, 128);
        checkFinite(render(restored, 8, 128, 8192));
        CHECK(restored.getChannelDisplayName(7) == "Room");
        CHECK_FALSE(restored.isChannelAlignmentEnabled(6));
        CHECK(restored.getValueTreeState().getRawParameterValue("channel8PostGainDb")->load() == doctest::Approx(-6));
        CHECK(restored.getUiState().alignmentErrorSamples < 0.5f);
        restored.releaseResources();
    }
}

TEST_CASE("host: declared render tail drains delayed audio and filter history")
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    for(double rate : {44100.0, 96000.0, 192000.0}) {
        CAPTURE(rate);
        Processor p;
        configure(p, 8, rate, 128, true);
        render(p, 8, 128, 16384);
        const auto tailSeconds = p.getTailLengthSeconds();
        REQUIRE(std::isfinite(tailSeconds));
        REQUIRE(tailSeconds > 0);
        REQUIRE(tailSeconds < 1);
        juce::AudioBuffer<float> block(8, 128);
        juce::MidiBuffer midi;
        const auto tailSamples = static_cast<int>(std::ceil(tailSeconds * rate));
        for(int offset = 0; offset < tailSamples + 128; offset += 128) {
            block.clear();
            p.processBlock(block, midi);
        }
        CHECK(block.getMagnitude(0, 128) < 1.0e-6f);
        CHECK_FALSE(p.getUiState().adaptiveFirLearning);
    }
}

TEST_CASE("host callback deadline measurement" * doctest::skip(std::getenv("DIDI_BENCHMARK") == nullptr))
{
    juce::ScopedJuceInitialiser_GUI juceSystem;
    using Clock = std::chrono::steady_clock;
    for(double rate : {48000.0, 96000.0, 192000.0})
        for(int size : {32, 64, 128}) {
            Processor p;
            configure(p, 8, rate, size, false);
            parameter(p, "adaptiveFirMix", 1);
            parameter(p, "adaptiveFirIntensity", 1);
            juce::AudioBuffer<float> block(8, size);
            juce::MidiBuffer midi;
            std::vector<double> times;
            times.reserve(1000);
            const auto warmup = static_cast<int>(std::ceil(rate * 0.25 / size));
            for(int iteration = 0; iteration < warmup + 1000; ++iteration) {
                fill(block, iteration * size);
                const auto start = Clock::now();
                p.processBlock(block, midi);
                const auto ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
                if(iteration >= warmup)
                    times.push_back(ms);
            }
            std::sort(times.begin(), times.end());
            const auto budget = size * 1000.0 / rate;
            const auto overruns =
                std::count_if(times.begin(), times.end(), [budget](double ms) { return ms > budget; });
            std::cout << "Host " << rate << " Hz / 8ch / Cascade / 192 taps / " << size
                      << " samples: p99=" << times[990] << " ms max=" << times.back() << " ms budget=" << budget
                      << " ms overruns=" << overruns << "/1000\n";
            CHECK(p.getUiState().analysisPrimed);
            CHECK(p.getUiState().alignmentErrorSamples < 0.5f);
        }
}
