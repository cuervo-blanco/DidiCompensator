#include "../../support/DspAccess.h"
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN

#include <doctest/doctest.h>

#include "DidiCompensator/core/DelayHistory.h"
#include "DidiCompensator/dsp/AdaptiveFirFilter.h"
#include "DidiCompensator/dsp/NormalizedCorrelation.h"
#include "DidiCompensator/dsp/PhaseAssist.h"

#include <cmath>
#include <initializer_list>
#include <limits>
#include <tuple>
#include <utility>
#include <vector>

namespace {
constexpr float eps = 0.01f;

auto createDeterministicNoise(int totalSamples) -> std::vector<float>
{
    std::vector<float> signal(static_cast<size_t>(totalSamples), 0.0f);
    uint32_t state = 0x2468ace1u;

    for(auto& sample : signal) {
        state = (state * 1664525u) + 1013904223u;
        const auto normalized = (static_cast<float>((state >> 8) & 0x00ffffffu) / 8388607.5f) - 1.0f;
        sample = 0.30f * normalized;
    }

    return signal;
}

auto createSineSignal(int totalSamples, double sampleRate, double frequencyHz, float amplitude = 0.7f)
    -> std::vector<float>
{
    std::vector<float> signal(static_cast<size_t>(totalSamples), 0.0f);
    constexpr auto twoPi = juce::MathConstants<double>::twoPi;

    for(int sample = 0; sample < totalSamples; ++sample) {
        signal[static_cast<size_t>(sample)] =
            amplitude * static_cast<float>(std::sin(twoPi * frequencyHz * static_cast<double>(sample) / sampleRate));
    }

    return signal;
}

auto applyFir(const std::vector<float>& sourceSignal, std::initializer_list<float> coefficients) -> std::vector<float>
{
    const std::vector<float> taps(coefficients);
    std::vector<float> filteredSignal(sourceSignal.size(), 0.0f);

    for(size_t sample = 0; sample < sourceSignal.size(); ++sample) {
        auto outputSample = 0.0f;
        for(size_t tap = 0; tap < taps.size(); ++tap) {
            if(sample < tap) {
                continue;
            }

            outputSample += taps[tap] * sourceSignal[sample - tap];
        }

        filteredSignal[sample] = outputSample;
    }

    return filteredSignal;
}

auto applyFir(const std::vector<float>& sourceSignal, const std::vector<float>& taps) -> std::vector<float>
{
    std::vector<float> filteredSignal(sourceSignal.size(), 0.0f);

    for(size_t sample = 0; sample < sourceSignal.size(); ++sample) {
        auto outputSample = 0.0f;
        for(size_t tap = 0; tap < taps.size(); ++tap) {
            if(sample < tap) {
                continue;
            }

            outputSample += taps[tap] * sourceSignal[sample - tap];
        }

        filteredSignal[sample] = outputSample;
    }

    return filteredSignal;
}

auto makeAllPassCoefficient(float phaseLagRadians, float centerFrequencyHz, double sampleRate) -> float
{
    if(phaseLagRadians < 0.01f || centerFrequencyHz <= 10.0f || sampleRate <= 0.0) {
        return 1.0f;
    }

    const auto omega = juce::MathConstants<float>::twoPi * centerFrequencyHz / static_cast<float>(sampleRate);
    const auto tanHalfOmega = std::tan(omega * 0.5f);
    if(std::abs(tanHalfOmega) <= 1.0e-6f) {
        return 1.0f;
    }

    const auto k = std::tan(phaseLagRadians * 0.5f) / tanHalfOmega;
    return juce::jlimit(-0.995f, 0.995f, (1.0f - k) / (1.0f + k));
}

auto applyAllPassSections(const std::vector<float>& sourceSignal,
                          std::initializer_list<std::pair<float, float>> sections,
                          double sampleRate) -> std::vector<float>
{
    auto outputSignal = sourceSignal;

    for(const auto& [phaseLagRadians, centerFrequencyHz] : sections) {
        const auto coefficient = makeAllPassCoefficient(phaseLagRadians, centerFrequencyHz, sampleRate);
        auto previousInput = 0.0f;
        auto previousOutput = 0.0f;

        for(auto& sample : outputSignal) {
            const auto output = (coefficient * sample) + previousInput - (coefficient * previousOutput);
            previousInput = sample;
            previousOutput = output;
            sample = output;
        }
    }

    return outputSignal;
}

void writeSignalBlock(juce::AudioBuffer<float>& buffer,
                      const std::vector<float>& referenceSignal,
                      const std::vector<float>& measuredSignal,
                      int blockStartSample)
{
    buffer.clear();

    for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        const auto globalSample = blockStartSample + sample;
        if(globalSample < 0 || globalSample >= static_cast<int>(referenceSignal.size())
           || globalSample >= static_cast<int>(measuredSignal.size())) {
            continue;
        }

        buffer.setSample(0, sample, referenceSignal[static_cast<size_t>(globalSample)]);
        buffer.setSample(1, sample, measuredSignal[static_cast<size_t>(globalSample)]);
    }
}

auto calculateCorrelation(const juce::AudioBuffer<float>& buffer, int firstChannel, int secondChannel) -> float
{
    double crossSum = 0.0;
    double firstPower = 0.0;
    double secondPower = 0.0;

    for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        const auto firstValue = buffer.getSample(firstChannel, sample);
        const auto secondValue = buffer.getSample(secondChannel, sample);
        crossSum += static_cast<double>(firstValue) * static_cast<double>(secondValue);
        firstPower += static_cast<double>(firstValue) * static_cast<double>(firstValue);
        secondPower += static_cast<double>(secondValue) * static_cast<double>(secondValue);
    }

    const auto denominator = std::sqrt(firstPower * secondPower);
    if(denominator <= 1.0e-9) {
        return 0.0f;
    }

    return juce::jlimit(-1.0f, 1.0f, static_cast<float>(crossSum / denominator));
}

auto calculateRmsDifference(const juce::AudioBuffer<float>& buffer, int firstChannel, int secondChannel) -> float
{
    double sumSquares = 0.0;
    for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        const auto diff = buffer.getSample(firstChannel, sample) - buffer.getSample(secondChannel, sample);
        sumSquares += static_cast<double>(diff) * static_cast<double>(diff);
    }

    return static_cast<float>(std::sqrt(sumSquares / static_cast<double>(buffer.getNumSamples())));
}

auto makeStableGate() -> didi_compensator::testing::FirAccess::GateState
{
    didi_compensator::testing::FirAccess::GateState gate;
    gate.analysisPrimed = true;
    gate.signalPresent = true;
    gate.levelStable = true;
    gate.lagLocked = true;
    gate.confidenceStable = true;
    gate.correlationStable = true;
    gate.coherenceStable = true;
    gate.reverbHeavy = false;
    return gate;
}

auto correlationOf(const std::vector<float>& reference,
                   const std::vector<float>& measured,
                   double silenceThreshold = 0.0) -> didi_compensator::dsp::NormalizedCorrelation::Result
{
    REQUIRE(reference.size() == measured.size());
    return didi_compensator::dsp::normalizedCorrelation(
        reference.data(), measured.data(), static_cast<int>(reference.size()), silenceThreshold);
}

auto scaledSignal(std::vector<float> signal, float gain) -> std::vector<float>
{
    for(auto& sample : signal) {
        sample *= gain;
    }

    return signal;
}

// A constant level on both channels keeps every sum exact: a block's correlation
// denominator is exactly numSamples * level^2.
void fillLevel(juce::AudioBuffer<float>& buffer, float level)
{
    for(int channel = 0; channel < buffer.getNumChannels(); ++channel) {
        for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
            buffer.setSample(channel, sample, level);
        }
    }
}
} // namespace

TEST_CASE("DelayHistory resize creates zeroed delay slots per channel")
{
    didi_compensator::core::DelayHistory history;
    history.resize(4);

    REQUIRE(history.targetDelaySamples.size() == 4);
    REQUIRE(history.appliedDelaySamples.size() == 4);
    for(int channel = 0; channel < 4; ++channel) {
        CHECK(history.targetDelaySamples[channel] == doctest::Approx(0.0f).epsilon(eps));
        CHECK(history.appliedDelaySamples[channel] == doctest::Approx(0.0f).epsilon(eps));
    }

    history.targetDelaySamples.set(0, 12.0f);
    history.appliedDelaySamples.set(2, 9.5f);
    history.resize(2);

    REQUIRE(history.targetDelaySamples.size() == 2);
    REQUIRE(history.appliedDelaySamples.size() == 2);
    for(int channel = 0; channel < 2; ++channel) {
        CHECK(history.targetDelaySamples[channel] == doctest::Approx(0.0f).epsilon(eps));
        CHECK(history.appliedDelaySamples[channel] == doctest::Approx(0.0f).epsilon(eps));
    }
}

TEST_CASE("NormalizedCorrelation does not measure null, empty or silent windows")
{
    using didi_compensator::dsp::normalizedCorrelation;
    const auto signal = createDeterministicNoise(256);
    const std::vector<float> silence(256, 0.0f);

    CHECK_FALSE(normalizedCorrelation(nullptr, signal.data(), 256, 0.0).measured);
    CHECK_FALSE(normalizedCorrelation(signal.data(), nullptr, 256, 0.0).measured);
    CHECK_FALSE(normalizedCorrelation(signal.data(), signal.data(), 0, 0.0).measured);
    CHECK_FALSE(normalizedCorrelation(signal.data(), signal.data(), -1, 0.0).measured);
    CHECK_FALSE(didi_compensator::dsp::NormalizedCorrelation {}.result(0.0).measured);
    CHECK_FALSE(correlationOf(silence, silence).measured);
    // One silent side leaves the ratio undefined, however loud the other side is.
    CHECK_FALSE(correlationOf(signal, silence).measured);
    CHECK_FALSE(correlationOf(silence, signal).measured);

    // What an unmeasured window reports is the caller's choice.
    CHECK(correlationOf(silence, silence).valueOr(-1.0f) == -1.0f);
    CHECK(correlationOf(silence, silence).valueOr(0.0f) == 0.0f);
    CHECK(correlationOf(signal, signal).valueOr(-1.0f) == 1.0f);
}

TEST_CASE("NormalizedCorrelation silence threshold is inclusive and applies to energy, not agreement")
{
    // 64 samples of +-2^-10 on both sides: every sum is exact, so the
    // denominator is exactly 64 * 2^-20 = 2^-14.
    constexpr int length = 64;
    const auto level = std::ldexp(1.0f, -10);
    const auto denominator = std::ldexp(1.0, -14);
    std::vector<float> steady(length, level), slow(length), fast(length);
    for(int sample = 0; sample < length; ++sample) {
        slow[static_cast<size_t>(sample)] = (sample / 2) % 2 == 0 ? level : -level;
        fast[static_cast<size_t>(sample)] = sample % 2 == 0 ? level : -level;
    }

    for(const auto& [reference, measured, expected] :
        {std::tuple {steady, steady, 1.0f}, std::tuple {slow, fast, 0.0f}, std::tuple {steady, slow, 0.0f}}) {
        CAPTURE(expected);
        CHECK_FALSE(correlationOf(reference, measured, denominator).measured);
        CHECK_FALSE(correlationOf(reference, measured, std::nextafter(denominator, 1.0)).measured);
        const auto aboveThreshold = correlationOf(reference, measured, std::nextafter(denominator, 0.0));
        CHECK(aboveThreshold.measured);
        CHECK(aboveThreshold.value == expected);
    }
}

TEST_CASE("NormalizedCorrelation is level invariant and not mean-removed")
{
    constexpr int length = 1024;
    const auto signal = createDeterministicNoise(length);
    const auto tone = createSineSignal(length, 48000.0, 997.0, 0.3f);
    std::vector<float> mixture(length);
    for(size_t sample = 0; sample < mixture.size(); ++sample) {
        mixture[sample] = (0.6f * signal[sample]) + tone[sample];
    }

    CHECK(correlationOf(signal, signal).value == 1.0f);
    CHECK(correlationOf(signal, scaledSignal(signal, -1.0f)).value == -1.0f);

    const auto partial = correlationOf(signal, mixture);
    REQUIRE(partial.measured);
    CHECK(partial.value > 0.2f);
    CHECK(partial.value < 0.95f);
    for(const auto gain : {1.0e-3f, 0.25f, 4.0f, 1.0e3f}) {
        CAPTURE(gain);
        CHECK(correlationOf(scaledSignal(signal, gain), mixture).value
              == doctest::Approx(partial.value).epsilon(1.0e-6));
        CHECK(correlationOf(signal, scaledSignal(mixture, gain)).value
              == doctest::Approx(partial.value).epsilon(1.0e-6));
        CHECK(correlationOf(signal, scaledSignal(mixture, -gain)).value
              == doctest::Approx(-partial.value).epsilon(1.0e-6));
    }

    // Orthogonal +-1 sequences: the cross sum is exactly zero, and that is a measurement.
    std::vector<float> slow(length), fast(length), sine(length), cosine(length);
    for(int sample = 0; sample < length; ++sample) {
        const auto index = static_cast<size_t>(sample);
        slow[index] = (sample / 2) % 2 == 0 ? 1.0f : -1.0f;
        fast[index] = sample % 2 == 0 ? 1.0f : -1.0f;
        const auto phase = juce::MathConstants<double>::twoPi * 8.0 * sample / length;
        sine[index] = static_cast<float>(std::sin(phase));
        cosine[index] = static_cast<float>(std::cos(phase));
    }
    const auto orthogonal = correlationOf(slow, fast);
    CHECK(orthogonal.measured);
    CHECK(orthogonal.value == 0.0f);
    CHECK(std::abs(correlationOf(sine, cosine).value) < 1.0e-6f);

    // No mean removal: a shared DC offset reads as agreement, where a Pearson
    // coefficient would stay 0. Offset by 2 the sequences give 16/20.
    const auto offset = [](std::vector<float> samples) {
        for(auto& sample : samples) {
            sample += 2.0f;
        }
        return samples;
    };
    CHECK(correlationOf(offset(slow), offset(fast)).value == doctest::Approx(0.8f));
}

TEST_CASE("NormalizedCorrelation reports exactly +-1 for scaled copies, never beyond")
{
    // Rounding can leave the double ratio a few ulps past +-1; the reported
    // value is still exactly +-1.
    for(const int length : {1, 3, 64, 127, 1024, 4096}) {
        for(const auto gain : {1.0e-4f, 0.37f, 0.5f, 3.0f, 1.0e4f}) {
            CAPTURE(length);
            CAPTURE(gain);
            const auto signal = createDeterministicNoise(length);
            const auto same = correlationOf(signal, scaledSignal(signal, gain));
            const auto opposite = correlationOf(signal, scaledSignal(signal, -gain));
            CHECK(same.measured);
            CHECK(same.value == 1.0f);
            CHECK(opposite.measured);
            CHECK(opposite.value == -1.0f);
        }
    }
}

TEST_CASE("NormalizedCorrelation passes non-finite input through as a measured NaN")
{
    const auto signal = createDeterministicNoise(128);
    const std::vector<float> silence(128, 0.0f);
    for(const auto special : {std::numeric_limits<float>::quiet_NaN(),
                              std::numeric_limits<float>::infinity(),
                              -std::numeric_limits<float>::infinity()}) {
        CAPTURE(special);
        auto poisoned = signal;
        poisoned[64] = special;
        // No threshold rejects NaN, even against a silent partner (Inf * 0 is NaN).
        for(const auto& result :
            {correlationOf(signal, poisoned), correlationOf(poisoned, signal), correlationOf(poisoned, silence, 1.0)}) {
            CHECK(result.measured);
            CHECK(std::isnan(result.value));
        }
    }
}

TEST_CASE("NormalizedCorrelation accumulates samples fed one at a time")
{
    const auto reference = createDeterministicNoise(333);
    const auto measured = applyFir(reference, {0.7f, -0.2f, 0.1f});
    didi_compensator::dsp::NormalizedCorrelation correlation;
    for(size_t sample = 0; sample < reference.size(); ++sample) {
        correlation.add(reference[sample], measured[sample]);
    }

    const auto whole = correlationOf(reference, measured, 1.0e-9);
    const auto streamed = correlation.result(1.0e-9);
    REQUIRE(whole.measured);
    CHECK(streamed.measured);
    CHECK(streamed.value == doctest::Approx(whole.value).epsilon(1.0e-6));
    // Reading a result leaves the sums alone; each read applies its own threshold.
    CHECK_FALSE(correlation.result(1.0e6).measured);
    CHECK(correlation.result(1.0e-9).value == streamed.value);
}

TEST_CASE("PhaseAssist stays transparent when turned off")
{
    didi_compensator::dsp::PhaseAssist assist;
    const auto sampleRate = 48000.0;
    constexpr int blockSize = 128;

    assist.prepare(sampleRate, blockSize);

    juce::AudioBuffer<float> buffer(2, blockSize);
    auto referenceSignal = createDeterministicNoise(blockSize);
    auto measuredSignal = applyAllPassSections(referenceSignal, {{0.20f, 1500.0f}}, sampleRate);
    writeSignalBlock(buffer, referenceSignal, measuredSignal, 0);

    const auto before = buffer;
    assist.processBlock(buffer, 0, 1, didi_compensator::dsp::PhaseAssist::Mode::off, false);

    CHECK_FALSE(assist.isActive());
    for(int sample = 0; sample < blockSize; ++sample) {
        CHECK(buffer.getSample(1, sample) == doctest::Approx(before.getSample(1, sample)).epsilon(1.0e-6f));
    }
}

TEST_CASE("PhaseAssist broad mode improves a simple residual phase skew")
{
    didi_compensator::dsp::PhaseAssist assist;
    const auto sampleRate = 48000.0;
    constexpr int blockSize = 128;
    constexpr int totalBlocks = 128;
    constexpr int evaluationBlocks = 24;

    assist.prepare(sampleRate, blockSize);

    const auto measuredSignal = createSineSignal(totalBlocks * blockSize, sampleRate, 1500.0);
    const auto referenceSignal = applyAllPassSections(measuredSignal, {{0.20f, 1500.0f}}, sampleRate);

    juce::AudioBuffer<float> buffer(2, blockSize);
    auto correlationBefore = 0.0f;
    auto correlationAfter = 0.0f;

    for(int block = 0; block < totalBlocks; ++block) {
        writeSignalBlock(buffer, referenceSignal, measuredSignal, block * blockSize);

        if(block >= (totalBlocks - evaluationBlocks)) {
            correlationBefore += calculateCorrelation(buffer, 0, 1);
        }

        assist.processBlock(buffer, 0, 1, didi_compensator::dsp::PhaseAssist::Mode::broad, true);

        if(block >= (totalBlocks - evaluationBlocks)) {
            correlationAfter += calculateCorrelation(buffer, 0, 1);
        }
    }

    CHECK(assist.isActive());
    CHECK(assist.getAfterCorrelation() > assist.getBeforeCorrelation() + 0.01f);
    CHECK(assist.getImprovement() > 0.0f);
    CHECK((correlationAfter / static_cast<float>(evaluationBlocks))
          > (correlationBefore / static_cast<float>(evaluationBlocks)) + 0.01f);
}

TEST_CASE("PhaseAssist broad mode stays neutral when updates are disallowed")
{
    didi_compensator::dsp::PhaseAssist assist;
    const auto sampleRate = 48000.0;
    constexpr int blockSize = 128;
    constexpr int totalBlocks = 96;

    assist.prepare(sampleRate, blockSize);

    const auto measuredSignal = createSineSignal(totalBlocks * blockSize, sampleRate, 1500.0);
    const auto referenceSignal = applyAllPassSections(measuredSignal, {{0.20f, 1500.0f}}, sampleRate);

    juce::AudioBuffer<float> buffer(2, blockSize);
    auto correlationBefore = 0.0f;
    auto correlationAfter = 0.0f;

    for(int block = 0; block < totalBlocks; ++block) {
        writeSignalBlock(buffer, referenceSignal, measuredSignal, block * blockSize);
        correlationBefore += calculateCorrelation(buffer, 0, 1);
        assist.processBlock(buffer, 0, 1, didi_compensator::dsp::PhaseAssist::Mode::broad, false);
        correlationAfter += calculateCorrelation(buffer, 0, 1);
    }

    CHECK_FALSE(assist.isActive());
    CHECK((correlationAfter / static_cast<float>(totalBlocks))
          == doctest::Approx(correlationBefore / static_cast<float>(totalBlocks)).epsilon(0.001f));
}

TEST_CASE("PhaseAssist scores an unmeasurable window as the worst correlation")
{
    using Mode = didi_compensator::dsp::PhaseAssist::Mode;
    const auto sampleRate = 48000.0;
    constexpr int blockSize = 128;
    constexpr int totalBlocks = 256;
    const auto noise = createDeterministicNoise(blockSize);

    // Both sides silent, or one side silent under a loud other side.
    for(const auto mode : {Mode::broad, Mode::cascade}) {
        for(const auto& [referenceGain, measuredGain] :
            {std::pair {0.0f, 0.0f}, std::pair {1.0f, 0.0f}, std::pair {0.0f, 1.0f}}) {
            CAPTURE(static_cast<int>(mode));
            CAPTURE(referenceGain);
            CAPTURE(measuredGain);
            didi_compensator::testing::PhaseAssistAccess assist;
            assist.prepare(sampleRate, blockSize);
            juce::AudioBuffer<float> buffer(2, blockSize);
            auto evaluations = 0;
            for(int block = 0; block < totalBlocks; ++block) {
                for(int sample = 0; sample < blockSize; ++sample) {
                    buffer.setSample(0, sample, referenceGain * noise[static_cast<size_t>(sample)]);
                    buffer.setSample(1, sample, measuredGain * noise[static_cast<size_t>(sample)]);
                }
                assist.processBlock(buffer, 0, 1, mode, true);
                evaluations += assist.candidateEvaluationsLastBlock;
            }

            // Complete searches ran, but no candidate beats an unmeasured base score.
            CHECK(evaluations > 50);
            CHECK_FALSE(assist.cachedSearch.valid);
            CHECK(assist.cachedSearch.improvement == 0.0f);
            CHECK(assist.getImprovement() == 0.0f);
            CHECK_FALSE(assist.isActive());
            // The readouts settle on the worst score, full anticorrelation (-1), not on a neutral 0.
            CHECK(assist.getBeforeCorrelation() < -0.99f);
            CHECK(assist.getAfterCorrelation() < -0.99f);
        }
    }
}

TEST_CASE("PhaseAssist withdraws a found improvement once its search window falls silent")
{
    didi_compensator::testing::PhaseAssistAccess assist;
    const auto sampleRate = 48000.0;
    constexpr int blockSize = 128;
    constexpr int signalBlocks = 128;
    constexpr int silentBlocks = 256;

    assist.prepare(sampleRate, blockSize);

    const auto measuredSignal = createSineSignal(signalBlocks * blockSize, sampleRate, 1500.0);
    const auto referenceSignal = applyAllPassSections(measuredSignal, {{0.20f, 1500.0f}}, sampleRate);
    juce::AudioBuffer<float> buffer(2, blockSize);
    for(int block = 0; block < signalBlocks; ++block) {
        writeSignalBlock(buffer, referenceSignal, measuredSignal, block * blockSize);
        assist.processBlock(buffer, 0, 1, didi_compensator::dsp::PhaseAssist::Mode::broad, true);
    }
    REQUIRE(assist.cachedSearch.valid);
    REQUIRE(assist.isActive());

    for(int block = 0; block < silentBlocks; ++block) {
        buffer.clear();
        assist.processBlock(buffer, 0, 1, didi_compensator::dsp::PhaseAssist::Mode::broad, true);
    }

    CHECK_FALSE(assist.cachedSearch.valid);
    CHECK_FALSE(assist.isActive());
    CHECK(assist.getBeforeCorrelation() < -0.99f);
    CHECK(assist.getAfterCorrelation() < -0.99f);
}

TEST_CASE("PhaseAssist treats a window as silent at its own threshold (1e-9)")
{
    constexpr int blockSize = 128;
    juce::AudioBuffer<float> buffer(2, blockSize);
    // Denominators 128 * 2^-36 = 2^-29 (~1.9e-9) and 128 * 2^-38 = 2^-31 (~4.7e-10).
    for(const auto& [exponent, expected] : {std::pair {-18, 1.0f}, std::pair {-19, -1.0f}}) {
        CAPTURE(exponent);
        didi_compensator::dsp::PhaseAssist assist;
        assist.prepare(48000.0, blockSize);
        for(int block = 0; block < 256; ++block) {
            fillLevel(buffer, std::ldexp(1.0f, exponent));
            assist.processBlock(buffer, 0, 1, didi_compensator::dsp::PhaseAssist::Mode::broad, false);
        }
        CHECK(assist.getBeforeCorrelation() == doctest::Approx(expected).epsilon(1.0e-3));
    }
}

TEST_CASE("AdaptiveFirFilter stays transparent while disabled")
{
    didi_compensator::testing::FirAccess filter;
    const auto sampleRate = 48000.0;
    constexpr int blockSize = 128;

    filter.prepare(sampleRate, blockSize);

    juce::AudioBuffer<float> buffer(2, blockSize);
    const auto referenceSignal = createDeterministicNoise(blockSize);
    const auto measuredSignal = applyFir(referenceSignal, {0.85f, 0.10f, -0.03f});
    writeSignalBlock(buffer, referenceSignal, measuredSignal, 0);
    const auto before = buffer;

    filter.processBlock(
        buffer, 0, 1, false, didi_compensator::testing::FirAccess::Mode::automatic, 1.0f, 0.35f, makeStableGate());

    CHECK_FALSE(filter.isActive());
    CHECK_FALSE(filter.isLearning());
    CHECK_FALSE(filter.isGateOpen());
    for(int sample = 0; sample < blockSize; ++sample) {
        CHECK(buffer.getSample(1, sample) == doctest::Approx(before.getSample(1, sample)).epsilon(1.0e-6f));
    }
}

TEST_CASE("AdaptiveFirFilter learn mode reduces a gentle spectral mismatch")
{
    didi_compensator::testing::FirAccess filter;
    const auto sampleRate = 48000.0;
    constexpr int blockSize = 128;
    constexpr int totalBlocks = 140;
    constexpr int evaluationBlocks = 24;

    filter.prepare(sampleRate, blockSize);

    const auto drySignal = createDeterministicNoise(totalBlocks * blockSize);
    const auto referenceSignal = applyFir(drySignal, {0.80f, 0.18f, -0.05f});
    const auto measuredSignal = drySignal;

    juce::AudioBuffer<float> buffer(2, blockSize);
    auto differenceBefore = 0.0f;
    auto differenceAfter = 0.0f;

    for(int block = 0; block < totalBlocks; ++block) {
        writeSignalBlock(buffer, referenceSignal, measuredSignal, block * blockSize);

        if(block >= (totalBlocks - evaluationBlocks)) {
            differenceBefore += calculateRmsDifference(buffer, 0, 1);
        }

        filter.processBlock(
            buffer, 0, 1, true, didi_compensator::testing::FirAccess::Mode::automatic, 1.0f, 0.35f, makeStableGate());

        if(block >= (totalBlocks - evaluationBlocks)) {
            differenceAfter += calculateRmsDifference(buffer, 0, 1);
        }
    }

    CHECK(filter.isGateOpen());
    CHECK(filter.isLearning());
    CHECK(filter.isActive());
    CHECK(filter.getAfterCorrelation() > filter.getBeforeCorrelation() + 0.01f);
    CHECK((differenceAfter / static_cast<float>(evaluationBlocks))
          < (differenceBefore / static_cast<float>(evaluationBlocks)) - 0.01f);
}

TEST_CASE("AdaptiveFirFilter freeze mode preserves the learned coefficients")
{
    didi_compensator::testing::FirAccess filter;
    const auto sampleRate = 48000.0;
    constexpr int blockSize = 128;
    constexpr int learningBlocks = 120;
    constexpr int freezeBlocks = 20;

    filter.prepare(sampleRate, blockSize);

    const auto drySignal = createDeterministicNoise((learningBlocks + freezeBlocks) * blockSize);
    const auto learnedReferenceSignal = applyFir(drySignal, {0.80f, 0.18f, -0.05f});
    const auto changedReferenceSignal = applyFir(drySignal, {0.60f, -0.20f, 0.15f});
    const auto measuredSignal = drySignal;

    juce::AudioBuffer<float> buffer(2, blockSize);
    for(int block = 0; block < learningBlocks; ++block) {
        writeSignalBlock(buffer, learnedReferenceSignal, measuredSignal, block * blockSize);
        filter.processBlock(
            buffer, 0, 1, true, didi_compensator::testing::FirAccess::Mode::automatic, 1.0f, 0.35f, makeStableGate());
    }

    const auto learnedCoefficientsBeforeFreeze = filter.learnedCoefficients;
    REQUIRE(learnedCoefficientsBeforeFreeze.size()
            == static_cast<size_t>(didi_compensator::testing::FirAccess::defaultTapCount));

    for(int block = 0; block < freezeBlocks; ++block) {
        writeSignalBlock(
            buffer, changedReferenceSignal, measuredSignal, (learningBlocks * blockSize) + (block * blockSize));
        filter.processBlock(
            buffer, 0, 1, true, didi_compensator::testing::FirAccess::Mode::hold, 1.0f, 0.35f, makeStableGate());
    }

    CHECK(filter.isGateOpen());
    CHECK_FALSE(filter.isLearning());
    for(size_t tap = 0; tap < learnedCoefficientsBeforeFreeze.size(); ++tap) {
        CHECK(filter.learnedCoefficients[tap]
              == doctest::Approx(learnedCoefficientsBeforeFreeze[tap]).epsilon(1.0e-6f));
    }
}

TEST_CASE("AdaptiveFirFilter aggressive mode learns faster than soft mode")
{
    didi_compensator::testing::FirAccess softFilter;
    didi_compensator::testing::FirAccess aggressiveFilter;
    const auto sampleRate = 48000.0;
    constexpr int blockSize = 128;
    constexpr int totalBlocks = 28;

    softFilter.prepare(sampleRate, blockSize);
    aggressiveFilter.prepare(sampleRate, blockSize);

    const auto drySignal = createDeterministicNoise(totalBlocks * blockSize);
    const auto referenceSignal = applyFir(drySignal, {0.80f, 0.18f, -0.05f});
    const auto measuredSignal = drySignal;

    juce::AudioBuffer<float> softBuffer(2, blockSize);
    juce::AudioBuffer<float> aggressiveBuffer(2, blockSize);

    for(int block = 0; block < totalBlocks; ++block) {
        writeSignalBlock(softBuffer, referenceSignal, measuredSignal, block * blockSize);
        writeSignalBlock(aggressiveBuffer, referenceSignal, measuredSignal, block * blockSize);

        softFilter.processBlock(softBuffer,
                                0,
                                1,
                                true,
                                didi_compensator::testing::FirAccess::Mode::automatic,
                                1.0f,
                                0.10f,
                                makeStableGate());
        aggressiveFilter.processBlock(aggressiveBuffer,
                                      0,
                                      1,
                                      true,
                                      didi_compensator::testing::FirAccess::Mode::automatic,
                                      1.0f,
                                      0.90f,
                                      makeStableGate());
    }

    CHECK(aggressiveFilter.getLearningProgress() >= softFilter.getLearningProgress());
    CHECK(aggressiveFilter.getAfterCorrelation() >= softFilter.getAfterCorrelation() - 0.01f);
}

TEST_CASE("AdaptiveFirFilter longer tap settings can learn a longer coloration tail")
{
    didi_compensator::testing::FirAccess longFilter;
    const auto sampleRate = 48000.0;
    constexpr int blockSize = 128;
    constexpr int totalBlocks = 180;
    constexpr int evaluationBlocks = 36;

    longFilter.prepare(sampleRate, blockSize);
    longFilter.setTapCount(96);

    std::vector<float> longMismatch(72, 0.0f);
    longMismatch[0] = 0.58f;
    longMismatch[18] = 0.20f;
    longMismatch[34] = -0.16f;
    longMismatch[51] = 0.12f;
    longMismatch[68] = -0.08f;

    const auto drySignal = createDeterministicNoise(totalBlocks * blockSize);
    const auto referenceSignal = applyFir(drySignal, longMismatch);
    const auto measuredSignal = drySignal;

    juce::AudioBuffer<float> longBuffer(2, blockSize);
    auto longDifferenceBefore = 0.0f;
    auto longDifferenceAfter = 0.0f;

    for(int block = 0; block < totalBlocks; ++block) {
        writeSignalBlock(longBuffer, referenceSignal, measuredSignal, block * blockSize);

        if(block >= (totalBlocks - evaluationBlocks)) {
            longDifferenceBefore += calculateRmsDifference(longBuffer, 0, 1);
        }

        longFilter.processBlock(longBuffer,
                                0,
                                1,
                                true,
                                didi_compensator::testing::FirAccess::Mode::automatic,
                                1.0f,
                                0.55f,
                                makeStableGate());

        if(block >= (totalBlocks - evaluationBlocks)) {
            longDifferenceAfter += calculateRmsDifference(longBuffer, 0, 1);
        }
    }

    CHECK(longFilter.getTapCount() == 96);
    CHECK(longFilter.learnedCoefficients.size() == static_cast<size_t>(96));
    CHECK(longFilter.getAfterCorrelation() > longFilter.getBeforeCorrelation() + 0.02f);
    CHECK((longDifferenceAfter / static_cast<float>(evaluationBlocks))
          < (longDifferenceBefore / static_cast<float>(evaluationBlocks)) - 0.01f);
}

TEST_CASE("AdaptiveFirFilter reads an unmeasurable window as zero correlation")
{
    const auto sampleRate = 48000.0;
    constexpr int blockSize = 128;
    constexpr int signalBlocks = 64;
    constexpr int silentBlocks = 256;
    const auto drySignal = createDeterministicNoise(signalBlocks * blockSize);
    const auto referenceSignal = applyFir(drySignal, {0.80f, 0.18f, -0.05f});

    // Both sides silent, or one side silent under a loud other side.
    for(const auto& [referenceGain, targetGain] :
        {std::pair {0.0f, 0.0f}, std::pair {1.0f, 0.0f}, std::pair {0.0f, 1.0f}}) {
        CAPTURE(referenceGain);
        CAPTURE(targetGain);
        didi_compensator::dsp::AdaptiveFirFilter filter;
        filter.prepare(sampleRate, blockSize);
        juce::AudioBuffer<float> buffer(2, blockSize);
        for(int block = 0; block < signalBlocks; ++block) {
            writeSignalBlock(buffer, referenceSignal, drySignal, block * blockSize);
            filter.processBlock(buffer,
                                0,
                                1,
                                true,
                                didi_compensator::dsp::AdaptiveFirFilter::Mode::automatic,
                                1.0f,
                                0.35f,
                                makeStableGate());
        }
        REQUIRE(filter.getBeforeCorrelation() > 0.5f);
        REQUIRE(filter.getAfterCorrelation() > 0.5f);

        for(int block = 0; block < silentBlocks; ++block) {
            writeSignalBlock(buffer, referenceSignal, drySignal, (block % signalBlocks) * blockSize);
            buffer.applyGain(0, 0, blockSize, referenceGain);
            buffer.applyGain(1, 0, blockSize, targetGain);
            filter.processBlock(buffer,
                                0,
                                1,
                                true,
                                didi_compensator::dsp::AdaptiveFirFilter::Mode::automatic,
                                1.0f,
                                0.35f,
                                makeStableGate());
        }

        // The readouts settle on "no correlation" (0), not on PhaseAssist's -1.
        CHECK(filter.getBeforeCorrelation() == doctest::Approx(0.0f));
        CHECK(filter.getAfterCorrelation() == doctest::Approx(0.0f));
    }
}

TEST_CASE("AdaptiveFirFilter treats a window as silent at its own threshold (1e-5)")
{
    constexpr int blockSize = 128;
    juce::AudioBuffer<float> buffer(2, blockSize);
    // Denominators 128 * 2^-22 = 2^-15 (~3.1e-5) and 128 * 2^-24 = 2^-17 (~7.6e-6).
    for(const auto& [exponent, expected] : {std::pair {-11, 1.0f}, std::pair {-12, 0.0f}}) {
        CAPTURE(exponent);
        didi_compensator::dsp::AdaptiveFirFilter filter;
        filter.prepare(48000.0, blockSize);
        for(int block = 0; block < 256; ++block) {
            fillLevel(buffer, std::ldexp(1.0f, exponent));
            filter.processBlock(
                buffer, 0, 1, true, didi_compensator::dsp::AdaptiveFirFilter::Mode::automatic, 1.0f, 0.35f, {});
        }
        CHECK(filter.getBeforeCorrelation() == doctest::Approx(expected).epsilon(1.0e-3));
    }
}
