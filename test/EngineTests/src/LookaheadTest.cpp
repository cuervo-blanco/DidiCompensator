#include "DidiCompensator/processing/AlignmentEngine.h"
#include <doctest/doctest.h>
#include <bit>

using namespace didi_compensator::processing;
namespace {
auto sampleAt(int sample, int channel = 0) -> float
{
    if(sample < 0)
        return 0.0f;
    auto x = static_cast<uint32_t>(sample + 17 * channel);
    x = (x ^ (x >> 16)) * 0x45d9f3bu;
    x = (x ^ (x >> 16)) * 0x45d9f3bu;
    return (static_cast<float>((x ^ (x >> 16)) >> 8) / 16777216.0f - 0.5f) * 0.5f;
}
} // namespace

TEST_CASE("lookahead delays every channel by its selected latency, including dry paths")
{
    for(const auto rate : {44100.0, 48000.0, 96000.0, 192000.0})
        for(int channels = 2; channels <= 8; ++channels)
            for(int choice = 0; choice <= maximumLookaheadIndex; ++choice) {
                CAPTURE(rate);
                CAPTURE(channels);
                CAPTURE(choice);
                Settings settings;
                settings.lookaheadIndex = choice;
                settings.compensationEnabled = channels % 2 == 0;
                settings.enabled.fill(false);
                AlignmentEngine engine;
                engine.prepare(rate, 128, channels, settings);
                const auto latency = lookaheadSamples(choice, rate);
                bool exact = true;
                int offset = 0;
                for(int i = 0; offset < latency + 2048; ++i) {
                    const auto size = std::array {16, 32, 64, 127, 256, 513}[static_cast<size_t>(i % 6)];
                    juce::AudioBuffer<float> block(channels, size);
                    for(int ch = 0; ch < channels; ++ch)
                        for(int n = 0; n < size; ++n)
                            block.setSample(ch, n, sampleAt(offset + n, ch));
                    engine.process(block, settings);
                    for(int ch = 0; ch < channels; ++ch)
                        for(int n = 0; n < size; ++n)
                            exact = exact
                                    && std::bit_cast<uint32_t>(block.getSample(ch, n))
                                           == std::bit_cast<uint32_t>(sampleAt(offset + n - latency, ch));
                    offset += size;
                }
                CHECK(exact);
                CHECK(engine.telemetry().lookaheadSamples == latency);
                CHECK(engine.telemetry().maximumAppliedDelaySamples == doctest::Approx(0.0f));
                CHECK(engine.telemetry().alignmentErrorSamples == doctest::Approx(0.0f));
            }
}

TEST_CASE("lookahead transitions stay bounded and settle after rapid selector changes")
{
    LookaheadBuffer preview;
    preview.prepare(48000, 2, 32, 0);
    juce::AudioBuffer<float> audio(2, 32);
    bool finite = true;
    for(int i = 0; i < 400; ++i) {
        for(int ch = 0; ch < 2; ++ch)
            for(int n = 0; n < 32; ++n)
                audio.setSample(ch, n, sampleAt(i * 32 + n));
        const auto delay = i < 100 ? (i % 2 == 0 ? lookaheadSamples(maximumLookaheadIndex, 48000) : 0) : 480;
        preview.process(audio, delay);
        for(int n = 0; n < 32; ++n) {
            finite = finite && std::isfinite(audio.getSample(0, n)) && std::abs(audio.getSample(0, n)) <= 0.25f;
            CHECK(std::bit_cast<uint32_t>(audio.getSample(0, n)) == std::bit_cast<uint32_t>(audio.getSample(1, n)));
            // A pending tap change waits for the current 5 ms crossfade, then
            // takes another 5 ms. Do not expect a discontinuous mid-fade retarget.
            if(i >= 116)
                CHECK(audio.getSample(0, n) == doctest::Approx(sampleAt(i * 32 + n - 480)));
        }
    }
    CHECK(finite);
}

TEST_CASE("lookahead gives the first shared transient time to align, not merely a later output")
{
    for(const auto rate : {44100.0, 48000.0, 96000.0, 192000.0})
        for(const auto size : {16, 64, 128, 256}) {
            CAPTURE(rate);
            CAPTURE(size);
            const auto onset = juce::roundToInt(rate * 0.12) + 11;
            const auto lag = juce::roundToInt(rate * 0.003);
            const auto duration = juce::roundToInt(rate * 0.004);
            const auto end = juce::roundToInt(rate * 0.28);
            std::array<double, 2> error {}, energy {};
            for(int mode = 0; mode < 2; ++mode) {
                Settings settings;
                settings.lookaheadIndex = mode == 0 ? 0 : 4;
                settings.analysisWindowIndex = 2;
                settings.analysisThreshold = -70;
                AlignmentEngine engine;
                engine.prepare(rate, size, 2, settings);
                juce::AudioBuffer<float> block(2, size);
                const auto transient = [=](int position) {
                    const auto n = position - onset;
                    return n >= 0 && n < duration ? sampleAt(n) * std::exp(-3.0f * n / duration) : 0.0f;
                };
                for(int offset = 0; offset < end; offset += size) {
                    for(int n = 0; n < size; ++n) {
                        block.setSample(0, n, transient(offset + n));
                        block.setSample(1, n, 0.6f * transient(offset + n - lag));
                    }
                    engine.process(block, settings);
                    for(int n = 0; n < size; ++n) {
                        const auto a = block.getSample(0, n);
                        const auto b = block.getSample(1, n) / 0.6f;
                        error[static_cast<size_t>(mode)] += (a - b) * (a - b);
                        energy[static_cast<size_t>(mode)] += a * a + b * b;
                    }
                }
            }
            CAPTURE(error[0]);
            CAPTURE(error[1]);
            CAPTURE(energy[0]);
            CAPTURE(energy[1]);
            REQUIRE(energy[1] > 0.01);
            double inputEnergy = 0;
            for(int n = 0; n < duration; ++n) {
                const auto value = sampleAt(n) * std::exp(-3.0f * n / duration);
                inputEnergy += 2.0 * value * value;
            }
            CHECK(energy[1] > inputEnergy * 0.95);
            CHECK(energy[1] < inputEnergy * 1.05);
            CHECK(error[1] / energy[1] < 0.03);
            CHECK(error[1] < error[0] * 0.1);
        }
}

TEST_CASE("a plosive on only one microphone is delayed, not removed or falsely aligned")
{
    Settings settings;
    settings.lookaheadIndex = 3;
    settings.analysisThreshold = -80;
    AlignmentEngine engine;
    engine.prepare(48000, 64, 2, settings);
    juce::AudioBuffer<float> block(2, 64);
    const auto plosive = [](int n) {
        return n >= 5000 && n < 7000 ? 0.8f * std::sin((n - 5000) * 0.013f) * std::exp(-(n - 5000) / 300.0f) : 0.0f;
    };
    bool preserved = true;
    for(int offset = 0; offset < 10000; offset += 64) {
        block.clear();
        for(int n = 0; n < 64; ++n)
            block.setSample(0, n, plosive(offset + n));
        engine.process(block, settings);
        for(int n = 0; n < 64; ++n)
            preserved = preserved && std::abs(block.getSample(0, n) - plosive(offset + n - 960)) < 1.0e-6f
                        && std::abs(block.getSample(1, n)) < 1.0e-6f;
        CHECK_FALSE(engine.telemetry().channels[1].estimateAccepted);
    }
    CHECK(preserved);
}

TEST_CASE("lookahead aligns separated percussion bursts across eight differently delayed paths")
{
    for(const auto rate : {44100.0, 48000.0, 96000.0, 192000.0})
        for(const auto size : {32, 128, 256}) {
            CAPTURE(rate);
            CAPTURE(size);
            Settings settings;
            settings.lookaheadIndex = 5;
            settings.analysisThreshold = -70;
            AlignmentEngine engine;
            engine.prepare(rate, size, 8, settings);
            juce::AudioBuffer<float> block(8, size);
            const auto onset = juce::roundToInt(rate * 0.15) + 7;
            const auto spacing = juce::roundToInt(rate * 0.23);
            const auto duration = juce::roundToInt(rate * 0.006);
            double mismatch = 0, energy = 0;
            const auto burst = [=](int position, int event) {
                const auto n = position - onset - event * spacing;
                return n >= 0 && n < duration ? sampleAt(n + 119 * event) * std::exp(-4.0f * n / duration) : 0.0f;
            };
            for(int offset = 0; offset < onset + 3 * spacing; offset += size) {
                for(int ch = 0; ch < 8; ++ch)
                    for(int n = 0; n < size; ++n) {
                        float value = 0;
                        for(int event = 0; event < 3; ++event) {
                            const auto lag = juce::roundToInt(rate * 0.0007 * (event % 2 == 0 ? ch : 7 - ch));
                            value += burst(offset + n - lag, event);
                        }
                        block.setSample(ch, n, value * (0.3f + 0.1f * ch));
                    }
                engine.process(block, settings);
                for(int ch = 0; ch < 7; ++ch)
                    for(int n = 0; n < size; ++n) {
                        const auto a = block.getSample(ch, n) / (0.3f + 0.1f * ch);
                        const auto b = block.getSample(7, n);
                        mismatch += (a - b) * (a - b);
                        energy += a * a + b * b;
                    }
            }
            REQUIRE(energy > 0.1);
            CAPTURE(mismatch / energy);
            CHECK(mismatch / energy < 0.04);
        }
}
