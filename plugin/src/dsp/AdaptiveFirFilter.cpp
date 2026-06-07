#include "DidiCompensate/dsp/AdaptiveFirFilter.h"

#include <algorithm>
#include <cmath>

namespace didi_compensate::dsp {
namespace {
    constexpr int requiredStableBlocks = 10;
    constexpr float mixSmoothingAmount = 0.18f;
    constexpr float coefficientSmoothingAmount = 0.12f;
    constexpr float normalizedStepSize = 0.0040f;
    constexpr float leakageAmount = 0.0002f;
    constexpr float maxDeviationNorm = 1.10f;
    constexpr float deviationActivityThreshold = 0.01f;
    constexpr float errorClamp = 0.45f;
    constexpr float energyEpsilon = 1.0e-5f;
} // namespace

void AdaptiveFirFilter::prepare(double newSampleRate, int newMaximumBlockSize)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    ensureCapacity(newMaximumBlockSize);
    reset();
}

void AdaptiveFirFilter::reset()
{
    learnedCoefficients.assign(static_cast<size_t>(tapCount), 0.0f);
    appliedCoefficients.assign(static_cast<size_t>(tapCount), 0.0f);
    learnedCoefficients.front() = 1.0f;
    appliedCoefficients.front() = 1.0f;
    resetRuntimeState();
}

void AdaptiveFirFilter::processBlock(juce::AudioBuffer<float>& buffer,
                                     int referenceChannel,
                                     int targetChannel,
                                     bool enabled,
                                     Mode mode,
                                     float wetDry,
                                     const GateState& gateState)
{
    const auto numSamples = buffer.getNumSamples();
    if(numSamples <= 0) {
        gateOpen = false;
        learning = false;
        return;
    }

    ensureCapacity(numSamples);

    if(referenceChannel < 0 || targetChannel < 0 || referenceChannel >= buffer.getNumChannels()
       || targetChannel >= buffer.getNumChannels() || referenceChannel == targetChannel) {
        resetRuntimeState();
        return;
    }

    if(referenceChannel != lastReferenceChannel || targetChannel != lastTargetChannel) {
        reset();
        lastReferenceChannel = referenceChannel;
        lastTargetChannel = targetChannel;
    }

    if(! enabled) {
        gateOpen = false;
        learning = false;
        stableBlockCount = 0;
        smoothedWetDry = 0.0f;
        smoothedBeforeCorrelation *= 0.85f;
        smoothedAfterCorrelation *= 0.85f;
        return;
    }

    const auto requestedWetDry = juce::jlimit(0.0f, 1.0f, wetDry);
    smoothedWetDry += mixSmoothingAmount * (requestedWetDry - smoothedWetDry);

    auto* targetSamples = buffer.getWritePointer(targetChannel);
    const auto* referenceSamples = buffer.getReadPointer(referenceChannel);

    std::copy(inputHistory.begin(), inputHistory.end(), extendedInput.begin());

    for(int sample = 0; sample < numSamples; ++sample) {
        const auto drySample = targetSamples[sample];
        dryInput[static_cast<size_t>(sample)] = drySample;
        extendedInput[static_cast<size_t>(tapCount - 1 + sample)] = drySample;
    }

    const auto beforeCorrelation = calculateCorrelation(referenceSamples, dryInput.data(), numSamples);

    for(int sample = 0; sample < numSamples; ++sample) {
        const auto baseIndex = tapCount - 1 + sample;

        double filteredSample = 0.0;
        for(int tap = 0; tap < tapCount; ++tap) {
            filteredSample += static_cast<double>(appliedCoefficients[static_cast<size_t>(tap)])
                              * static_cast<double>(extendedInput[static_cast<size_t>(baseIndex - tap)]);
        }

        filteredOutput[static_cast<size_t>(sample)] = static_cast<float>(filteredSample);
        targetSamples[sample] =
            dryInput[static_cast<size_t>(sample)]
            + (smoothedWetDry * (filteredOutput[static_cast<size_t>(sample)] - dryInput[static_cast<size_t>(sample)]));
    }

    gateOpen = gateState.analysisPrimed && gateState.signalPresent && gateState.levelStable && gateState.lagLocked
               && gateState.confidenceStable && gateState.correlationStable && gateState.coherenceStable
               && (! gateState.reverbHeavy);

    if(mode == Mode::learn && gateOpen) {
        stableBlockCount = std::min(stableBlockCount + 1, requiredStableBlocks * 4);
    } else {
        stableBlockCount = 0;
    }

    learning = mode == Mode::learn && gateOpen && stableBlockCount >= requiredStableBlocks;
    if(learning) {
        updateLearnedCoefficients(referenceSamples, extendedInput, numSamples);
    }

    smoothAppliedCoefficients();
    copyHistoryFromBlock(extendedInput, numSamples);

    const auto afterCorrelation = calculateCorrelation(referenceSamples, targetSamples, numSamples);
    smoothedBeforeCorrelation += coefficientSmoothingAmount * (beforeCorrelation - smoothedBeforeCorrelation);
    smoothedAfterCorrelation += coefficientSmoothingAmount * (afterCorrelation - smoothedAfterCorrelation);
}

bool AdaptiveFirFilter::isActive() const noexcept
{
    return smoothedWetDry > 1.0e-3f && calculateDeviationNorm(appliedCoefficients) >= deviationActivityThreshold;
}

bool AdaptiveFirFilter::isLearning() const noexcept
{
    return learning;
}

bool AdaptiveFirFilter::isGateOpen() const noexcept
{
    return gateOpen;
}

float AdaptiveFirFilter::getLearningProgress() const noexcept
{
    return juce::jlimit(0.0f, 1.0f, static_cast<float>(stableBlockCount) / static_cast<float>(requiredStableBlocks));
}

float AdaptiveFirFilter::getStrength() const noexcept
{
    return juce::jlimit(0.0f, 1.0f, calculateDeviationNorm(appliedCoefficients) / maxDeviationNorm);
}

float AdaptiveFirFilter::getMovement() const noexcept
{
    return juce::jlimit(0.0f, 1.0f, calculateCoefficientGapNorm() / maxDeviationNorm);
}

float AdaptiveFirFilter::getBeforeCorrelation() const noexcept
{
    return smoothedBeforeCorrelation;
}

float AdaptiveFirFilter::getAfterCorrelation() const noexcept
{
    return smoothedAfterCorrelation;
}

void AdaptiveFirFilter::ensureCapacity(int newMaximumBlockSize)
{
    maximumBlockSize = std::max(maximumBlockSize, std::max(1, newMaximumBlockSize));
    inputHistory.resize(static_cast<size_t>(tapCount - 1), 0.0f);
    dryInput.resize(static_cast<size_t>(maximumBlockSize), 0.0f);
    filteredOutput.resize(static_cast<size_t>(maximumBlockSize), 0.0f);
    extendedInput.resize(static_cast<size_t>(maximumBlockSize + tapCount - 1), 0.0f);

    if(learnedCoefficients.empty() || appliedCoefficients.empty()) {
        learnedCoefficients.assign(static_cast<size_t>(tapCount), 0.0f);
        appliedCoefficients.assign(static_cast<size_t>(tapCount), 0.0f);
        learnedCoefficients.front() = 1.0f;
        appliedCoefficients.front() = 1.0f;
    }
}

void AdaptiveFirFilter::resetRuntimeState()
{
    std::fill(inputHistory.begin(), inputHistory.end(), 0.0f);
    std::fill(dryInput.begin(), dryInput.end(), 0.0f);
    std::fill(filteredOutput.begin(), filteredOutput.end(), 0.0f);
    std::fill(extendedInput.begin(), extendedInput.end(), 0.0f);
    stableBlockCount = 0;
    smoothedWetDry = 0.0f;
    gateOpen = false;
    learning = false;
    smoothedBeforeCorrelation = 0.0f;
    smoothedAfterCorrelation = 0.0f;
    lastReferenceChannel = -1;
    lastTargetChannel = -1;
}

void AdaptiveFirFilter::updateLearnedCoefficients(const float* referenceSamples,
                                                  const std::vector<float>& currentExtendedInput,
                                                  int numSamples)
{
    if(referenceSamples == nullptr || numSamples <= 0) {
        return;
    }

    for(int sample = 0; sample < numSamples; ++sample) {
        const auto baseIndex = tapCount - 1 + sample;

        double estimate = 0.0;
        double energy = energyEpsilon;
        for(int tap = 0; tap < tapCount; ++tap) {
            const auto inputSample = currentExtendedInput[static_cast<size_t>(baseIndex - tap)];
            estimate +=
                static_cast<double>(learnedCoefficients[static_cast<size_t>(tap)]) * static_cast<double>(inputSample);
            energy += static_cast<double>(inputSample) * static_cast<double>(inputSample);
        }

        const auto clippedError =
            juce::jlimit(-errorClamp, errorClamp, referenceSamples[sample] - static_cast<float>(estimate));
        const auto adaptationScale = normalizedStepSize * clippedError / static_cast<float>(energy);

        for(int tap = 0; tap < tapCount; ++tap) {
            const auto inputSample = currentExtendedInput[static_cast<size_t>(baseIndex - tap)];
            learnedCoefficients[static_cast<size_t>(tap)] += adaptationScale * inputSample;
        }

        learnedCoefficients.front() += leakageAmount * (1.0f - learnedCoefficients.front());
        for(int tap = 1; tap < tapCount; ++tap) {
            learnedCoefficients[static_cast<size_t>(tap)] *= (1.0f - leakageAmount);
        }
    }

    constrainCoefficientDeviation(learnedCoefficients);
}

void AdaptiveFirFilter::smoothAppliedCoefficients()
{
    for(int tap = 0; tap < tapCount; ++tap) {
        auto& applied = appliedCoefficients[static_cast<size_t>(tap)];
        const auto learned = learnedCoefficients[static_cast<size_t>(tap)];
        applied += coefficientSmoothingAmount * (learned - applied);
    }

    constrainCoefficientDeviation(appliedCoefficients);
}

void AdaptiveFirFilter::constrainCoefficientDeviation(std::vector<float>& coefficients) const
{
    if(coefficients.empty()) {
        return;
    }

    auto deviationNormSquared = 0.0f;
    for(int tap = 0; tap < tapCount; ++tap) {
        const auto passthroughValue = tap == 0 ? 1.0f : 0.0f;
        const auto deviation = coefficients[static_cast<size_t>(tap)] - passthroughValue;
        deviationNormSquared += deviation * deviation;
    }

    const auto deviationNorm = std::sqrt(deviationNormSquared);
    if(deviationNorm <= maxDeviationNorm || deviationNorm <= 1.0e-6f) {
        return;
    }

    const auto scale = maxDeviationNorm / deviationNorm;
    for(int tap = 0; tap < tapCount; ++tap) {
        const auto passthroughValue = tap == 0 ? 1.0f : 0.0f;
        auto& coefficient = coefficients[static_cast<size_t>(tap)];
        coefficient = passthroughValue + ((coefficient - passthroughValue) * scale);
    }
}

float AdaptiveFirFilter::calculateDeviationNorm(const std::vector<float>& coefficients) const noexcept
{
    auto deviationNormSquared = 0.0f;
    for(int tap = 0; tap < tapCount; ++tap) {
        const auto passthroughValue = tap == 0 ? 1.0f : 0.0f;
        const auto deviation = coefficients[static_cast<size_t>(tap)] - passthroughValue;
        deviationNormSquared += deviation * deviation;
    }

    return std::sqrt(deviationNormSquared);
}

float AdaptiveFirFilter::calculateCoefficientGapNorm() const noexcept
{
    auto gapNormSquared = 0.0f;
    for(int tap = 0; tap < tapCount; ++tap) {
        const auto gap = learnedCoefficients[static_cast<size_t>(tap)] - appliedCoefficients[static_cast<size_t>(tap)];
        gapNormSquared += gap * gap;
    }

    return std::sqrt(gapNormSquared);
}

float AdaptiveFirFilter::calculateCorrelation(const float* referenceSamples,
                                              const float* measuredSamples,
                                              int numSamples) const noexcept
{
    if(referenceSamples == nullptr || measuredSamples == nullptr || numSamples <= 0) {
        return 0.0f;
    }

    double crossSum = 0.0;
    double referencePower = 0.0;
    double measuredPower = 0.0;

    for(int sample = 0; sample < numSamples; ++sample) {
        const auto referenceValue = referenceSamples[sample];
        const auto measuredValue = measuredSamples[sample];
        crossSum += static_cast<double>(referenceValue) * static_cast<double>(measuredValue);
        referencePower += static_cast<double>(referenceValue) * static_cast<double>(referenceValue);
        measuredPower += static_cast<double>(measuredValue) * static_cast<double>(measuredValue);
    }

    const auto denominator = std::sqrt(referencePower * measuredPower);
    if(denominator <= energyEpsilon) {
        return 0.0f;
    }

    return juce::jlimit(-1.0f, 1.0f, static_cast<float>(crossSum / denominator));
}

void AdaptiveFirFilter::copyHistoryFromBlock(const std::vector<float>& currentExtendedInput, int numSamples)
{
    if(inputHistory.empty()) {
        return;
    }

    const auto historyLength = tapCount - 1;
    const auto startIndex = std::max(0, historyLength + numSamples - historyLength);
    for(int sample = 0; sample < historyLength; ++sample) {
        inputHistory[static_cast<size_t>(sample)] = currentExtendedInput[static_cast<size_t>(startIndex + sample)];
    }
}

} // namespace didi_compensate::dsp
