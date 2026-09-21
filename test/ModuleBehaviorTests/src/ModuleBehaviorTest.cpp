#define UNIT_TESTING
#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN

#include <doctest/doctest.h>

#include "DidiCompensator/core/DelayHistory.h"
#include "DidiCompensator/dsp/AdaptiveFirFilter.h"
#include "DidiCompensator/dsp/PhaseAssist.h"

#include <cmath>
#include <initializer_list>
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

auto makeStableGate() -> didi_compensator::dsp::AdaptiveFirFilter::GateState
{
    didi_compensator::dsp::AdaptiveFirFilter::GateState gate;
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

TEST_CASE("AdaptiveFirFilter stays transparent while disabled")
{
    didi_compensator::dsp::AdaptiveFirFilter filter;
    const auto sampleRate = 48000.0;
    constexpr int blockSize = 128;

    filter.prepare(sampleRate, blockSize);

    juce::AudioBuffer<float> buffer(2, blockSize);
    const auto referenceSignal = createDeterministicNoise(blockSize);
    const auto measuredSignal = applyFir(referenceSignal, {0.85f, 0.10f, -0.03f});
    writeSignalBlock(buffer, referenceSignal, measuredSignal, 0);
    const auto before = buffer;

    filter.processBlock(
        buffer, 0, 1, false, didi_compensator::dsp::AdaptiveFirFilter::Mode::automatic, 1.0f, 0.35f, makeStableGate());

    CHECK_FALSE(filter.isActive());
    CHECK_FALSE(filter.isLearning());
    CHECK_FALSE(filter.isGateOpen());
    for(int sample = 0; sample < blockSize; ++sample) {
        CHECK(buffer.getSample(1, sample) == doctest::Approx(before.getSample(1, sample)).epsilon(1.0e-6f));
    }
}

TEST_CASE("AdaptiveFirFilter learn mode reduces a gentle spectral mismatch")
{
    didi_compensator::dsp::AdaptiveFirFilter filter;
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

        filter.processBlock(buffer,
                            0,
                            1,
                            true,
                            didi_compensator::dsp::AdaptiveFirFilter::Mode::automatic,
                            1.0f,
                            0.35f,
                            makeStableGate());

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
    didi_compensator::dsp::AdaptiveFirFilter filter;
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
        filter.processBlock(buffer,
                            0,
                            1,
                            true,
                            didi_compensator::dsp::AdaptiveFirFilter::Mode::automatic,
                            1.0f,
                            0.35f,
                            makeStableGate());
    }

    const auto learnedCoefficientsBeforeFreeze = filter.learnedCoefficients;
    REQUIRE(learnedCoefficientsBeforeFreeze.size()
            == static_cast<size_t>(didi_compensator::dsp::AdaptiveFirFilter::defaultTapCount));

    for(int block = 0; block < freezeBlocks; ++block) {
        writeSignalBlock(
            buffer, changedReferenceSignal, measuredSignal, (learningBlocks * blockSize) + (block * blockSize));
        filter.processBlock(
            buffer, 0, 1, true, didi_compensator::dsp::AdaptiveFirFilter::Mode::hold, 1.0f, 0.35f, makeStableGate());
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
    didi_compensator::dsp::AdaptiveFirFilter softFilter;
    didi_compensator::dsp::AdaptiveFirFilter aggressiveFilter;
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
                                didi_compensator::dsp::AdaptiveFirFilter::Mode::automatic,
                                1.0f,
                                0.10f,
                                makeStableGate());
        aggressiveFilter.processBlock(aggressiveBuffer,
                                      0,
                                      1,
                                      true,
                                      didi_compensator::dsp::AdaptiveFirFilter::Mode::automatic,
                                      1.0f,
                                      0.90f,
                                      makeStableGate());
    }

    CHECK(aggressiveFilter.getLearningProgress() >= softFilter.getLearningProgress());
    CHECK(aggressiveFilter.getAfterCorrelation() >= softFilter.getAfterCorrelation() - 0.01f);
}

TEST_CASE("AdaptiveFirFilter longer tap settings can learn a longer coloration tail")
{
    didi_compensator::dsp::AdaptiveFirFilter longFilter;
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
                                didi_compensator::dsp::AdaptiveFirFilter::Mode::automatic,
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
