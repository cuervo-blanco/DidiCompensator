#include "DidiCompensator/processing/AlignmentEngine.h"
#include "DidiCompensator/processing/DelayPlanner.h"
#include "DidiCompensator/core/AtomicSnapshot.h"
#include "../../support/EngineAccess.h"
#include <doctest/doctest.h>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <thread>
#include <tuple>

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
void fillRamp(juce::AudioBuffer<float>& buffer)
{
    for(int channel = 0; channel < buffer.getNumChannels(); ++channel)
        for(int i = 0; i < buffer.getNumSamples(); ++i)
            buffer.setSample(channel, i, static_cast<float>(i));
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

TEST_CASE("silence withdraws the lock indication without retiming the audio")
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
            const auto delay = engine.telemetry().channels[0].targetDelaySamples;
            for(int silentSamples = 0; silentSamples < rate; silentSamples += size) {
                block.clear();
                engine.process(block, settings);
            }
            CHECK(std::abs(engine.telemetry().channels[0].targetDelaySamples - delay) < 0.01f);
            CHECK_FALSE(engine.telemetry().channels[1].signalPresent);
            CHECK_FALSE(engine.telemetry().channels[1].estimateAccepted);
            CHECK(engine.telemetry().channels[1].confidence == doctest::Approx(0.0f));
        }
}

TEST_CASE("telemetry reports a silent measured path's correlation as unavailable, not as 0")
{
    for(const int channels : {2, 3}) {
        CAPTURE(channels);
        processing::AlignmentEngine engine;
        processing::Settings settings;
        settings.analysisThreshold = -80.0f;
        engine.prepare(48000.0, 128, channels, settings);
        juce::AudioBuffer<float> block(channels, 128);
        const auto silentPath = channels - 1;
        for(int offset = 0; offset < 8192; offset += block.getNumSamples()) {
            fill(block, offset);
            block.clear(silentPath, 0, block.getNumSamples());
            engine.process(block, settings);
        }

        const auto& state = engine.telemetry();
        CHECK_FALSE(state.channels[static_cast<size_t>(silentPath)].postCorrelationAvailable);
        CHECK(state.channels[static_cast<size_t>(silentPath)].postCorrelation == 0.0f);
        // Other measured paths still report, and the overall figure leaves the silent path out.
        for(int channel = 1; channel < silentPath; ++channel)
            CHECK(state.channels[static_cast<size_t>(channel)].postCorrelationAvailable);
        CHECK(state.postCorrelationAvailable == (channels > 2));
    }
}

TEST_CASE("telemetry treats a path as silent at its own threshold (1e-9)")
{
    // A constant level on both channels keeps every sum exact: the denominator is
    // 128 * 2^-36 = 2^-29 (~1.9e-9) at 2^-18 and 128 * 2^-38 = 2^-31 (~4.7e-10) at 2^-19.
    juce::AudioBuffer<float> buffer(2, 128);
    for(const auto& [exponent, expectedValue, expectedValid] :
        {std::tuple {-18, 1.0f, true}, std::tuple {-19, 0.0f, false}}) {
        CAPTURE(exponent);
        for(int channel = 0; channel < buffer.getNumChannels(); ++channel)
            for(int i = 0; i < buffer.getNumSamples(); ++i)
                buffer.setSample(channel, i, std::ldexp(1.0f, exponent));
        bool valid = ! expectedValid;
        CHECK(processing::TelemetryCollector::correlation(buffer, 0, 1, &valid) == expectedValue);
        CHECK(valid == expectedValid);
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
    for(double rate : {48000.0, 96000.0, 192000.0})
        for(int size : {32, 64, 128, 512}) {
            processing::AlignmentEngine engine;
            processing::Settings settings;
            settings.phaseAssistMode = 2;
            settings.adaptiveFirMode = 1;
            settings.adaptiveFirTapIndex = 3;
            settings.analysisThreshold = -80;
            settings.adaptiveFirMix = 1;
            settings.adaptiveFirIntensity = 1;
            engine.prepare(rate, size, 8, settings);
            juce::AudioBuffer<float> block(8, size);
            std::vector<double> times;
            times.reserve(1000);
            const auto warmupBlocks = static_cast<int>(std::ceil(rate * 0.25 / size));
            for(int iteration = 0; iteration < warmupBlocks + 1000; ++iteration) {
                fill(block, iteration * size);
                const auto start = Clock::now();
                engine.process(block, settings);
                const auto ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
                if(iteration >= warmupBlocks)
                    times.push_back(ms);
            }
            std::sort(times.begin(), times.end());
            const auto budget = size * 1000.0 / rate;
            const auto overruns =
                std::count_if(times.begin(), times.end(), [budget](double ms) { return ms > budget; });
            std::cout << rate << " Hz / 8ch / Cascade / 192 taps / block " << size << ": p99=" << times[990]
                      << " ms max=" << times.back() << " ms budget=" << budget << " ms overruns=" << overruns
                      << "/1000\n";
            CHECK(engine.telemetry().analysisPrimed);
        }
}

TEST_CASE("analysis work is bounded per callback and every measured path gets a turn")
{
    for(double rate : {48000.0, 96000.0})
        for(int size : {16, 32, 64, 128}) {
            CAPTURE(rate);
            CAPTURE(size);
            testing::CorrelatorAccess estimator;
            estimator.initialize(rate);
            estimator.prepare(4096, 8);
            estimator.setMaximumDelay(2048);
            estimator.setAnalysisSize(size, 4096, 8);
            estimator.setConfiguration(0, -80, 0.1f);
            for(int channel = 0; channel < 8; ++channel)
                estimator.enableAnalysisForChannel(channel);
            juce::AudioBuffer<float> block(8, size);
            const auto quantum = juce::roundToInt(rate * 32.0 / 48000.0);
            int maximumJobs = 0;
            for(int offset = 0; offset < 4096 + 7 * std::max(quantum, size); offset += size) {
                fill(block, offset);
                estimator.pushBuffer(&block);
                estimator.analyze();
                maximumJobs = std::max(maximumJobs, estimator.estimatesLastAnalysis);
                CHECK(estimator.estimatesLastAnalysis <= std::max(1, size / quantum));
            }
            CHECK(maximumJobs > 0);
            for(int channel = 1; channel < 8; ++channel) {
                const auto state = estimator.getChannelAnalysisState(channel);
                CHECK(state.estimateAccepted);
                CHECK(state.trackedLagSamples == doctest::Approx(channel * 7).epsilon(0.01));
            }
            // Level gates apply to every path, not just the next scheduled FFT.
            estimator.setConfiguration(0, 0, 0.1f);
            for(int offset = 0; offset < std::max(quantum, size); offset += size) {
                fill(block, offset);
                estimator.pushBuffer(&block);
                estimator.analyze();
            }
            for(int channel = 1; channel < 8; ++channel) {
                CHECK_FALSE(estimator.getChannelAnalysisState(channel).estimateAccepted);
                CHECK_FALSE(estimator.getChannelAnalysisState(channel).signalPresent);
            }
        }
}

TEST_CASE("phase search has a bounded budget and keeps a fixed snapshot until completion")
{
    for(double rate : {48000.0, 96000.0, 192000.0})
        for(int size : {32, 64, 128}) {
            CAPTURE(rate);
            CAPTURE(size);
            testing::PhaseAssistAccess assist;
            assist.prepare(rate, size);
            juce::AudioBuffer<float> block(2, size);
            int evaluations = 0;
            bool completed = false;
            for(int offset = 0; offset < rate * 0.05; offset += size) {
                fill(block, offset);
                const auto candidate = assist.nextCandidate;
                const auto snapshot = assist.searchReferenceSamples;
                assist.processBlock(block, 0, 1, dsp::PhaseAssist::Mode::cascade, true);
                evaluations += assist.candidateEvaluationsLastBlock;
                CHECK(assist.candidateEvaluationsLastBlock <= std::ceil(25.0 * size * 48000.0 / (rate * 512.0)));
                if(candidate > 0 && assist.nextCandidate >= candidate)
                    CHECK(assist.searchReferenceSamples == snapshot);
                completed = completed || (candidate > 0 && assist.nextCandidate < candidate);
            }
            CHECK(evaluations >= 25);
            CHECK(completed);
            assist.processBlock(block, 0, 1, dsp::PhaseAssist::Mode::cascade, false);
            CHECK(assist.candidateEvaluationsLastBlock == 0);
            CHECK(assist.nextCandidate == 0);
            CHECK_FALSE(assist.cachedSearch.valid);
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

// Moved from PluginProcessorTest with their names kept. They drive AlignmentEngine directly
// with default Settings, which default host parameters produce, and inspect or seed delay
// state that no telemetry or host control exposes. The first holds the internal sizing
// checks split out of the PluginProcessorTest case of the same name.
TEST_CASE("prepareToPlay initializes GCC-PHAT analysis and delay line state")
{
    using testing::EngineAccess;
    for(const auto& [samplesPerBlock, channels] : {std::pair {512, 2}, std::pair {256, 4}}) {
        CAPTURE(samplesPerBlock);
        CAPTURE(channels);
        processing::AlignmentEngine engine;
        engine.prepare(48000.0, samplesPerBlock, channels, processing::Settings {});

        CHECK(EngineAccess::expectedBlockSize(engine) == samplesPerBlock);
        CHECK(EngineAccess::interpolationSamples(engine) == 96);
        CHECK(EngineAccess::delayHistory(engine).targetDelaySamples.size() == channels);
        CHECK(EngineAccess::delayHistory(engine).appliedDelaySamples.size() == channels);
        const auto expectedDelay = juce::nextPowerOfTwo(engine.telemetry().maxDelaySamples + (2 * samplesPerBlock)
                                                        + EngineAccess::interpolationSamples(engine));
        CHECK(testing::RingAccess::bufferSize(EngineAccess::delayLine(engine)) == expectedDelay);
        CHECK(testing::RingAccess::channels(EngineAccess::delayLine(engine)) == channels);
    }
}

TEST_CASE("processBlock applies fractional delay without rounding to a full sample")
{
    const processing::Settings settings;
    processing::AlignmentEngine engine;
    engine.prepare(48000.0, 32, 2, settings);

    auto& delayHistory = testing::EngineAccess::delayHistory(engine);
    delayHistory.targetDelaySamples.set(0, 4.5f);
    delayHistory.appliedDelaySamples.set(0, 4.5f);
    delayHistory.targetDelaySamples.set(1, 0.0f);
    delayHistory.appliedDelaySamples.set(1, 0.0f);

    juce::AudioBuffer<float> buffer(2, 32);
    fillRamp(buffer);
    engine.process(buffer, settings);

    CHECK(buffer.getSample(0, 10) == doctest::Approx(5.5f).epsilon(0.01f));
    CHECK(buffer.getSample(1, 10) == doctest::Approx(10.0f).epsilon(0.01f));
}

TEST_CASE("processor slews large delay changes across multiple blocks instead of snapping")
{
    const processing::Settings settings;
    REQUIRE(settings.compensationEnabled);
    processing::AlignmentEngine engine;
    engine.prepare(48000.0, 128, 2, settings);

    juce::AudioBuffer<float> buffer(2, 128);
    fillRamp(buffer);

    auto& delayHistory = testing::EngineAccess::delayHistory(engine);
    delayHistory.targetDelaySamples.set(0, 0.0f);
    delayHistory.appliedDelaySamples.set(0, 700.0f);
    delayHistory.targetDelaySamples.set(1, 0.0f);
    delayHistory.appliedDelaySamples.set(1, 0.0f);

    engine.process(buffer, settings);
    const auto firstStep = engine.telemetry().channels[0].appliedDelaySamples;

    fillRamp(buffer);
    engine.process(buffer, settings);
    const auto secondStep = engine.telemetry().channels[0].appliedDelaySamples;

    CHECK(firstStep == doctest::Approx(657.76f).epsilon(0.001f));
    CHECK(secondStep == doctest::Approx(615.52f).epsilon(0.001f));
    CHECK(firstStep > 0.0f);
    CHECK(secondStep < firstStep);
}
