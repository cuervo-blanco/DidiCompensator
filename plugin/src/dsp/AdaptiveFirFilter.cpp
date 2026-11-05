#include "DidiCompensator/dsp/AdaptiveFirFilter.h"
#include "DidiCompensator/processing/Timing.h"

#include <algorithm>
#include <cmath>

namespace didi_compensator::dsp {
namespace {
    constexpr float mixSmoothingAmount = 0.18f;
    constexpr float deviationActivityThreshold = 0.01f;
    constexpr float energyEpsilon = 1.0e-5f;

    auto clampTapCount(int requestedTapCount) noexcept -> int
    {
        return juce::jlimit(AdaptiveFirFilter::defaultTapCount, AdaptiveFirFilter::maximumTapCount, requestedTapCount);
    }

    auto getRequiredStableBlocks(float aggression) noexcept -> int
    {
        return juce::roundToInt(juce::jmap(juce::jlimit(0.0f, 1.0f, aggression), 0.0f, 1.0f, 16.0f, 6.0f));
    }

    auto getCoefficientSmoothingAmount(float aggression) noexcept -> float
    {
        return juce::jmap(juce::jlimit(0.0f, 1.0f, aggression), 0.0f, 1.0f, 0.08f, 0.18f);
    }

    auto getNormalizedStepSize(float aggression) noexcept -> float
    {
        return juce::jmap(juce::jlimit(0.0f, 1.0f, aggression), 0.0f, 1.0f, 0.0015f, 0.0085f);
    }

    auto getLeakageAmount(float aggression) noexcept -> float
    {
        return juce::jmap(juce::jlimit(0.0f, 1.0f, aggression), 0.0f, 1.0f, 0.00045f, 0.00008f);
    }

    auto getMaxDeviationNorm(float aggression) noexcept -> float
    {
        return juce::jmap(juce::jlimit(0.0f, 1.0f, aggression), 0.0f, 1.0f, 0.45f, 1.35f);
    }

    auto getErrorClamp(float aggression) noexcept -> float
    {
        return juce::jmap(juce::jlimit(0.0f, 1.0f, aggression), 0.0f, 1.0f, 0.20f, 0.60f);
    }
} // namespace

void AdaptiveFirFilter::prepare(double newSampleRate, int newMaximumBlockSize)
{
    const auto saved = calibration();
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    inputHistory.reserve(maximumTapCount - 1);
    learnedCoefficients.reserve(maximumTapCount);
    appliedCoefficients.reserve(maximumTapCount);
    extendedInput.reserve(static_cast<size_t>(std::max(1, newMaximumBlockSize) + maximumTapCount - 1));
    ensureCapacity(newMaximumBlockSize);
    reset();
    restoreCalibration(saved);
}

auto AdaptiveFirFilter::calibration() const noexcept -> Calibration
{
    Calibration state;
    state.reference = lastReferenceChannel;
    state.target = lastTargetChannel;
    state.sampleRate = sampleRate;
    state.taps = activeTapCount;
    state.valid = lastReferenceChannel >= 0 && lastTargetChannel >= 0
                  && learnedCoefficients.size() == static_cast<size_t>(activeTapCount);
    if(state.valid) {
        std::copy(learnedCoefficients.begin(), learnedCoefficients.end(), state.learned.begin());
        std::copy(appliedCoefficients.begin(), appliedCoefficients.end(), state.applied.begin());
    }
    return state;
}

auto AdaptiveFirFilter::isValidCalibration(const Calibration& state) noexcept -> bool
{
    if(! state.valid || state.reference < 0 || state.reference >= processing::maximumSupportedChannelCount
       || state.target < 0 || state.target >= processing::maximumSupportedChannelCount
       || state.reference == state.target || state.taps < defaultTapCount || state.taps > maximumTapCount
       || ! std::isfinite(state.sampleRate) || state.sampleRate < 8000.0 || state.sampleRate > 768000.0)
        return false;
    for(const auto* coefficients : {&state.learned, &state.applied}) {
        double norm = 0.0;
        for(int i = 0; i < state.taps; ++i) {
            const auto value = (*coefficients)[static_cast<size_t>(i)];
            if(! std::isfinite(value))
                return false;
            const auto deviation = value - (i == 0 ? 1.0f : 0.0f);
            norm += static_cast<double>(deviation) * deviation;
        }
        if(norm > 1.36 * 1.36)
            return false;
    }
    return true;
}

auto AdaptiveFirFilter::restoreCalibration(const Calibration& state) noexcept -> bool
{
    if(! isValidCalibration(state) || state.taps != activeTapCount || std::abs(state.sampleRate - sampleRate) > 0.5
       || learnedCoefficients.size() != static_cast<size_t>(activeTapCount))
        return false;
    std::copy_n(state.learned.begin(), activeTapCount, learnedCoefficients.begin());
    std::copy_n(state.applied.begin(), activeTapCount, appliedCoefficients.begin());
    lastReferenceChannel = state.reference;
    lastTargetChannel = state.target;
    return true;
}

void AdaptiveFirFilter::reset()
{
    learnedCoefficients.assign(static_cast<size_t>(activeTapCount), 0.0f);
    appliedCoefficients.assign(static_cast<size_t>(activeTapCount), 0.0f);
    learnedCoefficients.front() = 1.0f;
    appliedCoefficients.front() = 1.0f;
    resetRuntimeState();
}

void AdaptiveFirFilter::suspend()
{
    const auto saved = calibration();
    resetRuntimeState();
    restoreCalibration(saved);
}

void AdaptiveFirFilter::setTapCount(int requestedTapCount)
{
    const auto clampedTapCount = clampTapCount(requestedTapCount);
    if(clampedTapCount == activeTapCount) {
        return;
    }

    activeTapCount = clampedTapCount;
    if(maximumBlockSize > 0) {
        ensureCapacity(maximumBlockSize);
    }
    reset();
}

void AdaptiveFirFilter::processBlock(juce::AudioBuffer<float>& buffer,
                                     int referenceChannel,
                                     int targetChannel,
                                     bool enabled,
                                     Mode mode,
                                     float wetDry,
                                     float aggression,
                                     const GateState& gateState)
{
    const auto numSamples = buffer.getNumSamples();
    currentBlockSamples = numSamples;
    if(numSamples <= 0) {
        gateOpen = false;
        learning = false;
        return;
    }

    // Processor splits oversized host callbacks into prepared-size views.
    if(numSamples > maximumBlockSize) {
        gateOpen = false;
        learning = false;
        return;
    }

    if(referenceChannel < 0 || targetChannel < 0 || referenceChannel >= buffer.getNumChannels()
       || targetChannel >= buffer.getNumChannels() || referenceChannel == targetChannel) {
        resetRuntimeState();
        return;
    }

    const auto stageEnabled = enabled && mode != Mode::off;
    if(! stageEnabled) {
        gateOpen = false;
        learning = false;
        stableSamples = 0;
        smoothedWetDry = 0.0f;
        smoothedBeforeCorrelation *= 1.0f - processing::smoothingForSamples(0.15f, numSamples, sampleRate);
        smoothedAfterCorrelation *= 1.0f - processing::smoothingForSamples(0.15f, numSamples, sampleRate);
        return;
    }

    if(referenceChannel != lastReferenceChannel || targetChannel != lastTargetChannel) {
        if(mode == Mode::hold && lastReferenceChannel >= 0)
            return;
        reset();
        lastReferenceChannel = referenceChannel;
        lastTargetChannel = targetChannel;
    }

    const auto requestedWetDry = juce::jlimit(0.0f, 1.0f, wetDry);
    currentAggression = juce::jlimit(0.0f, 1.0f, aggression);
    requiredStableSamples =
        std::max(1, juce::roundToInt(getRequiredStableBlocks(currentAggression) * 128.0 * sampleRate / 48000.0));
    currentMaxDeviationNorm = getMaxDeviationNorm(currentAggression);
    const auto mixStep = processing::smoothingForSamples(mixSmoothingAmount, 1, sampleRate);

    auto* targetSamples = buffer.getWritePointer(targetChannel);
    const auto* referenceSamples = buffer.getReadPointer(referenceChannel);

    std::copy(inputHistory.begin(), inputHistory.end(), extendedInput.begin());

    for(int sample = 0; sample < numSamples; ++sample) {
        const auto drySample = targetSamples[sample];
        dryInput[static_cast<size_t>(sample)] = drySample;
        extendedInput[static_cast<size_t>(activeTapCount - 1 + sample)] = drySample;
    }

    const auto beforeCorrelation = calculateCorrelation(referenceSamples, dryInput.data(), numSamples);

    for(int sample = 0; sample < numSamples; ++sample) {
        const auto baseIndex = activeTapCount - 1 + sample;

        double filteredSample = 0.0;
        for(int tap = 0; tap < activeTapCount; ++tap) {
            filteredSample += static_cast<double>(appliedCoefficients[static_cast<size_t>(tap)])
                              * static_cast<double>(extendedInput[static_cast<size_t>(baseIndex - tap)]);
        }

        filteredOutput[static_cast<size_t>(sample)] = static_cast<float>(filteredSample);
        smoothedWetDry += mixStep * (requestedWetDry - smoothedWetDry);
        targetSamples[sample] =
            dryInput[static_cast<size_t>(sample)]
            + (smoothedWetDry * (filteredOutput[static_cast<size_t>(sample)] - dryInput[static_cast<size_t>(sample)]));
    }

    gateOpen = gateState.analysisPrimed && gateState.signalPresent && gateState.levelStable && gateState.lagLocked
               && (! gateState.reverbHeavy);

    const auto updateSafe =
        gateOpen && gateState.confidenceStable && gateState.correlationStable && gateState.coherenceStable;

    if(updateSafe) {
        stableSamples = std::min(stableSamples + numSamples, requiredStableSamples * 4);
    } else {
        stableSamples = 0;
    }

    learning = mode == Mode::automatic && updateSafe && stableSamples >= requiredStableSamples;
    if(learning) {
        updateLearnedCoefficients(referenceSamples, extendedInput, numSamples);
    }

    smoothAppliedCoefficients();
    copyHistoryFromBlock(extendedInput, numSamples);

    const auto afterCorrelation = calculateCorrelation(referenceSamples, targetSamples, numSamples);
    const auto telemetrySmoothing =
        processing::smoothingForSamples(getCoefficientSmoothingAmount(currentAggression), numSamples, sampleRate);
    smoothedBeforeCorrelation += telemetrySmoothing * (beforeCorrelation - smoothedBeforeCorrelation);
    smoothedAfterCorrelation += telemetrySmoothing * (afterCorrelation - smoothedAfterCorrelation);
}

auto AdaptiveFirFilter::isActive() const noexcept -> bool
{
    return smoothedWetDry > 1.0e-3f && calculateDeviationNorm(appliedCoefficients) >= deviationActivityThreshold;
}

auto AdaptiveFirFilter::isLearning() const noexcept -> bool
{
    return learning;
}

auto AdaptiveFirFilter::isGateOpen() const noexcept -> bool
{
    return gateOpen;
}

auto AdaptiveFirFilter::getTapCount() const noexcept -> int
{
    return activeTapCount;
}

auto AdaptiveFirFilter::getLearningProgress() const noexcept -> float
{
    return juce::jlimit(
        0.0f, 1.0f, static_cast<float>(stableSamples) / static_cast<float>(std::max(1, requiredStableSamples)));
}

auto AdaptiveFirFilter::getSettledProgress() const noexcept -> float
{
    const auto normalizedGap = juce::jlimit(0.0f, 1.0f, calculateCoefficientGapNorm() / currentMaxDeviationNorm);
    return 1.0f - normalizedGap;
}

auto AdaptiveFirFilter::getStrength() const noexcept -> float
{
    return juce::jlimit(0.0f, 1.0f, calculateDeviationNorm(appliedCoefficients) / currentMaxDeviationNorm);
}

auto AdaptiveFirFilter::getMovement() const noexcept -> float
{
    return juce::jlimit(0.0f, 1.0f, calculateCoefficientGapNorm() / currentMaxDeviationNorm);
}

auto AdaptiveFirFilter::getBeforeCorrelation() const noexcept -> float
{
    return smoothedBeforeCorrelation;
}

auto AdaptiveFirFilter::getAfterCorrelation() const noexcept -> float
{
    return smoothedAfterCorrelation;
}

void AdaptiveFirFilter::ensureCapacity(int newMaximumBlockSize)
{
    maximumBlockSize = std::max(maximumBlockSize, std::max(1, newMaximumBlockSize));
    inputHistory.resize(static_cast<size_t>(activeTapCount - 1), 0.0f);
    dryInput.resize(static_cast<size_t>(maximumBlockSize), 0.0f);
    filteredOutput.resize(static_cast<size_t>(maximumBlockSize), 0.0f);
    extendedInput.resize(static_cast<size_t>(maximumBlockSize + activeTapCount - 1), 0.0f);

    if(learnedCoefficients.size() != static_cast<size_t>(activeTapCount)
       || appliedCoefficients.size() != static_cast<size_t>(activeTapCount)) {
        learnedCoefficients.assign(static_cast<size_t>(activeTapCount), 0.0f);
        appliedCoefficients.assign(static_cast<size_t>(activeTapCount), 0.0f);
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
    stableSamples = 0;
    requiredStableSamples = 10;
    currentAggression = processing::defaultAdaptiveFirIntensity;
    currentMaxDeviationNorm = getMaxDeviationNorm(currentAggression);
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

    const auto leakageAmount =
        static_cast<float>(1.0 - std::pow(1.0 - getLeakageAmount(currentAggression), 48000.0 / sampleRate));
    for(int sample = 0; sample < numSamples; ++sample) {
        const auto baseIndex = activeTapCount - 1 + sample;

        double estimate = 0.0;
        double energy = energyEpsilon;
        for(int tap = 0; tap < activeTapCount; ++tap) {
            const auto inputSample = currentExtendedInput[static_cast<size_t>(baseIndex - tap)];
            estimate +=
                static_cast<double>(learnedCoefficients[static_cast<size_t>(tap)]) * static_cast<double>(inputSample);
            energy += static_cast<double>(inputSample) * static_cast<double>(inputSample);
        }

        const auto clippedError = juce::jlimit(-getErrorClamp(currentAggression),
                                               getErrorClamp(currentAggression),
                                               referenceSamples[sample] - static_cast<float>(estimate));
        const auto adaptationScale = getNormalizedStepSize(currentAggression) * static_cast<float>(48000.0 / sampleRate)
                                     * clippedError / static_cast<float>(energy);

        for(int tap = 0; tap < activeTapCount; ++tap) {
            const auto inputSample = currentExtendedInput[static_cast<size_t>(baseIndex - tap)];
            learnedCoefficients[static_cast<size_t>(tap)] += adaptationScale * inputSample;
        }

        learnedCoefficients.front() += leakageAmount * (1.0f - learnedCoefficients.front());
        for(int tap = 1; tap < activeTapCount; ++tap) {
            learnedCoefficients[static_cast<size_t>(tap)] *= (1.0f - leakageAmount);
        }
    }

    constrainCoefficientDeviation(learnedCoefficients);
}

void AdaptiveFirFilter::smoothAppliedCoefficients()
{
    const auto smoothing = processing::smoothingForSamples(
        getCoefficientSmoothingAmount(currentAggression), currentBlockSamples, sampleRate);
    for(int tap = 0; tap < activeTapCount; ++tap) {
        auto& applied = appliedCoefficients[static_cast<size_t>(tap)];
        const auto learned = learnedCoefficients[static_cast<size_t>(tap)];
        applied += smoothing * (learned - applied);
    }

    constrainCoefficientDeviation(appliedCoefficients);
}

void AdaptiveFirFilter::constrainCoefficientDeviation(std::vector<float>& coefficients) const
{
    if(coefficients.empty()) {
        return;
    }

    auto deviationNormSquared = 0.0f;
    for(int tap = 0; tap < activeTapCount; ++tap) {
        const auto passthroughValue = tap == 0 ? 1.0f : 0.0f;
        const auto deviation = coefficients[static_cast<size_t>(tap)] - passthroughValue;
        deviationNormSquared += deviation * deviation;
    }

    const auto deviationNorm = std::sqrt(deviationNormSquared);
    if(deviationNorm <= currentMaxDeviationNorm || deviationNorm <= 1.0e-6f) {
        return;
    }

    const auto scale = currentMaxDeviationNorm / deviationNorm;
    for(int tap = 0; tap < activeTapCount; ++tap) {
        const auto passthroughValue = tap == 0 ? 1.0f : 0.0f;
        auto& coefficient = coefficients[static_cast<size_t>(tap)];
        coefficient = passthroughValue + ((coefficient - passthroughValue) * scale);
    }
}

auto AdaptiveFirFilter::calculateDeviationNorm(const std::vector<float>& coefficients) const noexcept -> float
{
    auto deviationNormSquared = 0.0f;
    for(int tap = 0; tap < activeTapCount; ++tap) {
        const auto passthroughValue = tap == 0 ? 1.0f : 0.0f;
        const auto deviation = coefficients[static_cast<size_t>(tap)] - passthroughValue;
        deviationNormSquared += deviation * deviation;
    }

    return std::sqrt(deviationNormSquared);
}

auto AdaptiveFirFilter::calculateCoefficientGapNorm() const noexcept -> float
{
    auto gapNormSquared = 0.0f;
    for(int tap = 0; tap < activeTapCount; ++tap) {
        const auto gap = learnedCoefficients[static_cast<size_t>(tap)] - appliedCoefficients[static_cast<size_t>(tap)];
        gapNormSquared += gap * gap;
    }

    return std::sqrt(gapNormSquared);
}

auto AdaptiveFirFilter::calculateCorrelation(const float* referenceSamples,
                                             const float* measuredSamples,
                                             int numSamples) const noexcept -> float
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

    const auto historyLength = activeTapCount - 1;
    const auto startIndex = std::max(0, numSamples);
    for(int sample = 0; sample < historyLength; ++sample) {
        inputHistory[static_cast<size_t>(sample)] = currentExtendedInput[static_cast<size_t>(startIndex + sample)];
    }
}

} // namespace didi_compensator::dsp
