#include "DidiCompensator/processing/AlignmentEngine.h"
#include "DidiCompensator/processing/DelayPlanner.h"
#include "DidiCompensator/core/AtomicSnapshot.h"
#include <doctest/doctest.h>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>

using namespace didi_compensator;
namespace {
auto noise(int position) -> float
{
    auto key = static_cast<uint32_t>(position);
    key = (key ^ (key >> 16)) * 0x45d9f3bu;
    key = (key ^ (key >> 16)) * 0x45d9f3bu;
    return (static_cast<float>((key ^ (key >> 16)) >> 8) / 16777216.0f - 0.5f) * 0.5f;
}
void fill(juce::AudioBuffer<float>& buffer, int offset)
{
    for(int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for(int i = 0; i < buffer.getNumSamples(); ++i)
            buffer.setSample(channel, i, noise(offset + i - channel * 7));
}
} // namespace

TEST_CASE("engine aligns discrete layouts without an AudioProcessor or editor")
{
    for(double rate : {44100.0, 48000.0, 96000.0})
        for(int channels : {2, 3, 4, 8})
            for(int blockSize : {1, 64, 127, 512, 1024}) {
                CAPTURE(rate);
                CAPTURE(channels);
                CAPTURE(blockSize);
                processing::AlignmentEngine engine;
                processing::Settings settings;
                settings.analysisWindowIndex = 1;
                settings.analysisThreshold = -80.0f;
                engine.prepare(rate, 128, channels, settings);
                juce::AudioBuffer<float> buffer(channels, blockSize);
                for(int offset = 0; offset < 8192; offset += blockSize) {
                    fill(buffer, offset);
                    engine.process(buffer, settings);
                }
                const auto state = engine.telemetry();
                CHECK(state.inputChannelCount == channels);
                CHECK(state.sampleRateHz == doctest::Approx(rate));
                CHECK(state.alignmentErrorSamples < 0.3f);
                for(int channel = 1; channel < channels; ++channel) {
                    CHECK(state.channels[static_cast<size_t>(channel)].estimateAccepted);
                    CHECK(state.channels[static_cast<size_t>(channel)].trackedLagSamples
                          == doctest::Approx(channel * 7).epsilon(0.01));
                }
            }
}

TEST_CASE("FIR readiness uses elapsed audio time and freezes on an unsafe gate")
{
    for(double rate : {44100.0, 48000.0, 96000.0})
        for(int size : {1, 64, 128, 512}) {
            CAPTURE(rate);
            CAPTURE(size);
            dsp::AdaptiveFirFilter fir;
            fir.prepare(rate, size);
            dsp::AdaptiveFirFilter::GateState gate {true, true, true, true, true, true, true, false};
            juce::AudioBuffer<float> buffer(2, size);
            int elapsed = 0;
            do {
                fill(buffer, elapsed);
                fir.processBlock(buffer, 0, 1, true, dsp::AdaptiveFirFilter::Mode::automatic, 0.5f, 1.0f, gate);
                elapsed += size;
            } while(! fir.isLearning() && elapsed < static_cast<int>(rate));
            const auto required = juce::roundToInt(rate * 6.0 * 128.0 / 48000.0);
            CHECK(elapsed >= required);
            CHECK(elapsed < required + size);
            const auto learned = fir.calibration().learned;
            gate.confidenceStable = false;
            fir.processBlock(buffer, 0, 1, true, dsp::AdaptiveFirFilter::Mode::automatic, 0.5f, 1.0f, gate);
            CHECK_FALSE(fir.isLearning());
            CHECK(fir.calibration().learned == learned);
        }
}

TEST_CASE("silence releases delay targets after the window plus a time-based hold")
{
    for(double rate : {44100.0, 48000.0, 96000.0})
        for(int size : {64, 128, 512}) {
            CAPTURE(rate);
            CAPTURE(size);
            processing::AlignmentEngine engine;
            processing::Settings settings;
            settings.analysisWindowIndex = 0;
            settings.analysisThreshold = -80.0f;
            engine.prepare(rate, size, 2, settings);
            juce::AudioBuffer<float> block(2, size);
            for(int offset = 0; offset < 8192; offset += size) {
                fill(block, offset);
                engine.process(block, settings);
            }
            REQUIRE(engine.telemetry().channels[0].targetDelaySamples > 6.0f);
            int silentSamples = 0;
            do {
                block.clear();
                engine.process(block, settings);
                silentSamples += size;
            } while(engine.telemetry().channels[0].targetDelaySamples > 0.1f && silentSamples < rate);
            const auto expected = 512.0 + rate * 16.0 * 128.0 / 48000.0;
            CHECK(std::abs(silentSamples - expected)
                  <= std::max(2 * size, 2 * juce::roundToInt(rate * 128.0 / 48000.0)));
        }
}

TEST_CASE("delay planner excludes disabled paths and never changes applied audio state")
{
    std::array<dsp::CrossCorrelator::ChannelAnalysisState, 4> paths {};
    for(size_t i = 0; i < paths.size(); ++i) {
        paths[i].analysisEnabled = true;
        paths[i].trackedLagSamples = static_cast<float>(i) * 7.0f;
    }
    paths[3].analysisEnabled = false;
    const auto targets = processing::DelayPlanner::targets(paths, 2048);
    CHECK(targets[0] == doctest::Approx(14.0f));
    CHECK(targets[1] == doctest::Approx(7.0f));
    CHECK(targets[2] == doctest::Approx(0.0f));
    CHECK(targets[3] == doctest::Approx(0.0f));
    for(auto& path : paths)
        path.analysisEnabled = false;
    const auto disabled = processing::DelayPlanner::targets(paths, 2048);
    CHECK(std::all_of(disabled.begin(), disabled.end(), [](float value) { return std::abs(value) < 1.0e-6f; }));
}

TEST_CASE("FIR calibration validation rejects incompatible or non-finite corrections")
{
    dsp::AdaptiveFirFilter fir;
    fir.prepare(48000, 128);
    juce::AudioBuffer<float> silence(2, 128);
    silence.clear();
    fir.processBlock(silence, 0, 1, false, dsp::AdaptiveFirFilter::Mode::off, 0.5f, 0.5f, {});
    CHECK_FALSE(fir.calibration().valid);
    dsp::AdaptiveFirFilter::Calibration state;
    state.valid = true;
    state.reference = 0;
    state.target = 1;
    state.sampleRate = 48000;
    state.learned[0] = state.applied[0] = 1.0f;
    CHECK(fir.restoreCalibration(state));
    state.sampleRate = 96000;
    CHECK_FALSE(fir.restoreCalibration(state));
    state.sampleRate = 48000;
    state.target = 0;
    CHECK_FALSE(fir.restoreCalibration(state));
    state.target = 1;
    state.learned[0] = std::numeric_limits<float>::infinity();
    CHECK_FALSE(fir.restoreCalibration(state));
    state.learned[0] = 9.0f;
    CHECK_FALSE(fir.restoreCalibration(state));
}

TEST_CASE("atomic frames stay coherent with a concurrent publisher")
{
    struct Frame {
        uint64_t generation {};
        std::array<uint64_t, 128> values {};
    };
    core::AtomicSnapshot<Frame> exchange;
    std::atomic<bool> done {false};
    std::thread writer([&] {
        for(uint64_t i = 1; i <= 20000; ++i) {
            Frame f;
            f.generation = i;
            f.values.fill(i);
            exchange.publish(f);
        }
        done.store(true);
    });
    bool coherent = true;
    do {
        Frame f;
        if(exchange.tryRead(f))
            for(auto value : f.values)
                coherent = coherent && value == f.generation;
    } while(! done.load());
    writer.join();
    CHECK(coherent);
}

TEST_CASE("eight-channel processing deadline measurement" * doctest::skip(std::getenv("DIDI_BENCHMARK") == nullptr))
{
    using Clock = std::chrono::steady_clock;
    for(int size : {64, 128, 512}) {
        processing::AlignmentEngine engine;
        processing::Settings settings;
        settings.phaseAssistMode = 2;
        settings.adaptiveFirMode = 1;
        settings.adaptiveFirTapIndex = 3;
        settings.analysisThreshold = -80;
        settings.adaptiveFirMix = 1;
        settings.adaptiveFirIntensity = 1;
        engine.prepare(48000, size, 8, settings);
        juce::AudioBuffer<float> block(8, size);
        std::vector<double> times;
        times.reserve(1000);
        for(int iteration = 0; iteration < 1100; ++iteration) {
            fill(block, iteration * size);
            const auto start = Clock::now();
            engine.process(block, settings);
            const auto ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
            if(iteration >= 100)
                times.push_back(ms);
        }
        std::sort(times.begin(), times.end());
        std::cout << "8ch / Cascade / 192 taps / block " << size << ": p99=" << times[990] << " ms max=" << times.back()
                  << " ms budget=" << size / 48.0 << " ms\n";
        CHECK(engine.telemetry().analysisPrimed);
    }
}

TEST_CASE("Hold keeps its pair through bypass reference changes and device sample-rate changes")
{
    processing::AlignmentEngine engine;
    processing::Settings settings;
    settings.adaptiveFirMode = 2;
    engine.prepare(48000, 128, 4, settings);
    processing::CalibrationTransfer request;
    request.generation = 1;
    auto& correction = request.calibration;
    correction.valid = true;
    correction.reference = 0;
    correction.target = 2;
    correction.sampleRate = 48000;
    correction.learned[0] = correction.applied[0] = 0.8f;
    correction.learned[1] = correction.applied[1] = 0.1f;
    juce::AudioBuffer<float> block(4, 128);
    for(int i = 0; i < 20; ++i) {
        fill(block, i * 128);
        engine.process(block, settings, request);
    }
    REQUIRE(engine.calibration().calibration.valid);
    CHECK(engine.calibration().calibration.target == 2);
    settings.referenceChannel = 1;
    fill(block, 0);
    engine.process(block, settings, request);
    CHECK_FALSE(engine.telemetry().adaptiveFirActive);
    CHECK(engine.calibration().calibration.learned == correction.learned);
    settings.referenceChannel = 0;
    settings.compensationEnabled = false;
    for(int i = 0; i < 20; ++i) {
        fill(block, i * 128);
        engine.process(block, settings, request);
    }
    CHECK(engine.calibration().calibration.learned == correction.learned);
    engine.releaseResources();
    engine.prepare(96000, 128, 4, settings);
    settings.compensationEnabled = true;
    fill(block, 0);
    engine.process(block, settings, request);
    CHECK_FALSE(engine.telemetry().adaptiveFirActive);
    CHECK(engine.calibration().calibration.sampleRate == doctest::Approx(48000));
    engine.releaseResources();
    engine.prepare(48000, 128, 4, settings);
    for(int i = 0; i < 20; ++i) {
        fill(block, i * 128);
        engine.process(block, settings, request);
    }
    CHECK(engine.telemetry().adaptiveFirActive);
    CHECK(engine.calibration().calibration.learned == correction.learned);
}

TEST_CASE("bypass crossfade is bounded across callback partitions")
{
    for(int size : {1, 64, 128, 512}) {
        processing::OutputStage stage;
        processing::Settings settings;
        stage.prepare(48000, 2, size);
        juce::AudioBuffer<float> buffer(2, size);
        auto run = [&] {
            for(int channel = 0; channel < 2; ++channel)
                juce::FloatVectorOperations::fill(buffer.getWritePointer(channel), 0.25f, size);
            stage.capture(buffer, settings);
            for(int channel = 0; channel < 2; ++channel)
                juce::FloatVectorOperations::fill(buffer.getWritePointer(channel), -0.25f, size);
            stage.apply(buffer);
        };
        run();
        settings.compensationEnabled = false;
        float previous = -0.25f, maximumStep = 0.0f;
        for(int offset = 0; offset < 512; offset += size) {
            run();
            for(int i = 0; i < size; ++i) {
                maximumStep = std::max(maximumStep, std::abs(buffer.getSample(0, i) - previous));
                previous = buffer.getSample(0, i);
            }
        }
        CHECK(maximumStep < 0.0021f);
        CHECK(previous == doctest::Approx(0.25f));
    }
}

TEST_CASE("stale calibration requests cannot overwrite a newer correction")
{
    processing::AlignmentEngine engine;
    processing::Settings settings;
    settings.adaptiveFirMode = 2;
    engine.prepare(48000, 128, 2, settings);
    processing::CalibrationTransfer request;
    request.generation = 2;
    auto& cal = request.calibration;
    cal.valid = true;
    cal.reference = 0;
    cal.target = 1;
    cal.sampleRate = 48000;
    cal.learned[0] = cal.applied[0] = 0.8f;
    juce::AudioBuffer<float> block(2, 128);
    fill(block, 0);
    engine.process(block, settings, request);
    fill(block, 128);
    engine.process(block, settings);
    CHECK(engine.calibration().generation == 2);
    CHECK(engine.calibration().calibration.learned == cal.learned);
    request.generation = 1;
    request.calibration = {};
    fill(block, 256);
    engine.process(block, settings, request);
    CHECK(engine.calibration().generation == 2);
    CHECK(engine.calibration().calibration.valid);
}
