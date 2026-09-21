#include "DidiCompensator/dsp/PhaseAssist.h"

#include <algorithm>
#include <cmath>

namespace didi_compensator::dsp {
namespace {
    constexpr float epsilon = 1.0e-9f;
    constexpr float coefficientSmoothing = 0.14f;
    constexpr float minimumImprovement = 0.01f;
    constexpr float broadCenterFrequencyHz = 1500.0f;
    constexpr float lowCenterFrequencyHz = 700.0f;
    constexpr float highCenterFrequencyHz = 2600.0f;
    constexpr std::array<float, 6> broadPhaseCandidates {0.0f, 0.04f, 0.08f, 0.12f, 0.16f, 0.20f};
    constexpr std::array<float, 5> cascadePhaseCandidates {0.0f, 0.03f, 0.06f, 0.09f, 0.12f};
    constexpr float idleDecay = 0.85f;
} // namespace

void PhaseAssist::AllPassSection::reset() noexcept
{
    coefficient = 1.0f;
    previousInput = 0.0f;
    previousOutput = 0.0f;
    active = false;
}

void PhaseAssist::AllPassSection::setPhaseLag(float phaseLagRadians,
                                              float centerFrequencyHz,
                                              double sampleRate) noexcept
{
    if(! std::isfinite(phaseLagRadians) || ! std::isfinite(centerFrequencyHz) || ! std::isfinite(sampleRate)
       || phaseLagRadians < 0.01f || centerFrequencyHz <= 10.0f || sampleRate <= 0.0) {
        reset();
        return;
    }

    const auto omega = juce::MathConstants<float>::twoPi * centerFrequencyHz / static_cast<float>(sampleRate);
    const auto tanHalfOmega = std::tan(omega * 0.5f);

    if(! std::isfinite(tanHalfOmega) || std::abs(tanHalfOmega) <= 1.0e-6f) {
        reset();
        return;
    }

    const auto k = std::tan(phaseLagRadians * 0.5f) / tanHalfOmega;
    const auto denominator = 1.0f + k;
    if(! std::isfinite(k) || std::abs(denominator) <= 1.0e-6f) {
        reset();
        return;
    }

    coefficient = juce::jlimit(-0.995f, 0.995f, (1.0f - k) / denominator);
    active = true;
}

auto PhaseAssist::AllPassSection::processSample(float input) noexcept -> float
{
    if(! active) {
        return input;
    }

    const auto output = (coefficient * input) + previousInput - (coefficient * previousOutput);
    previousInput = input;
    previousOutput = output;
    return output;
}

void PhaseAssist::prepare(double newSampleRate, int maximumBlockSize)
{
    sampleRateHz = newSampleRate > 0.0 ? newSampleRate : 44100.0;
    historyLimitSamples = std::max(256, maximumBlockSize * 4);
    reset();
}

void PhaseAssist::reset()
{
    recentReferenceSamples.clear();
    recentMeasuredSamples.clear();

    std::fill(smoothedTargetPhaseLagRad.begin(), smoothedTargetPhaseLagRad.end(), 0.0f);
    std::fill(targetSectionActive.begin(), targetSectionActive.end(), false);
    smoothedImprovement = 0.0f;
    smoothedBeforeCorrelation = 0.0f;
    smoothedAfterCorrelation = 0.0f;

    for(auto& section : sections) {
        section.reset();
    }
}

auto PhaseAssist::calculateCorrelation(const float* referenceSamples,
                                       const float* measuredSamples,
                                       int numSamples) const noexcept -> float
{
    if(referenceSamples == nullptr || measuredSamples == nullptr || numSamples <= 0) {
        return -1.0f;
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
    if(denominator <= epsilon) {
        return -1.0f;
    }

    return juce::jlimit(-1.0f, 1.0f, static_cast<float>(crossSum / denominator));
}

auto PhaseAssist::evaluateCandidate(const float* referenceSamples,
                                    const float* measuredSamples,
                                    int numSamples,
                                    const std::array<float, 2>& phaseLagsRad,
                                    Mode mode) const -> float
{
    if(referenceSamples == nullptr || measuredSamples == nullptr || numSamples <= 0) {
        return -1.0f;
    }

    std::vector<float> measuredProcessed(measuredSamples, measuredSamples + numSamples);

    auto applySectionChain = [this, mode](std::vector<float>& signal, const std::array<float, 2>& phaseLagRadians) {
        std::array<AllPassSection, 2> candidateSections;
        candidateSections[0].setPhaseLag(
            phaseLagRadians[0], mode == Mode::broad ? broadCenterFrequencyHz : lowCenterFrequencyHz, sampleRateHz);
        candidateSections[1].setPhaseLag(
            mode == Mode::cascade ? phaseLagRadians[1] : 0.0f, highCenterFrequencyHz, sampleRateHz);

        for(auto& sample : signal) {
            sample = candidateSections[0].processSample(sample);
            sample = candidateSections[1].processSample(sample);
        }
    };

    applySectionChain(measuredProcessed, phaseLagsRad);

    return calculateCorrelation(referenceSamples, measuredProcessed.data(), numSamples);
}

auto PhaseAssist::findBestConfiguration(const float* referenceSamples,
                                        const float* measuredSamples,
                                        int numSamples,
                                        Mode mode) const -> PhaseAssist::SearchResult
{
    SearchResult bestResult;
    const auto baseScore = calculateCorrelation(referenceSamples, measuredSamples, numSamples);

    if(mode == Mode::broad) {
        for(const auto phaseLag : broadPhaseCandidates) {
            const std::array<float, 2> phaseLags {phaseLag, 0.0f};
            const auto score = evaluateCandidate(referenceSamples, measuredSamples, numSamples, phaseLags, mode);
            if(score > bestResult.score) {
                bestResult.phaseLagsRad = phaseLags;
                bestResult.score = score;
            }
        }
    } else if(mode == Mode::cascade) {
        for(const auto lowPhase : cascadePhaseCandidates) {
            for(const auto highPhase : cascadePhaseCandidates) {
                const std::array<float, 2> phaseLags {lowPhase, highPhase};
                const auto score = evaluateCandidate(referenceSamples, measuredSamples, numSamples, phaseLags, mode);
                if(score > bestResult.score) {
                    bestResult.phaseLagsRad = phaseLags;
                    bestResult.score = score;
                }
            }
        }
    }

    bestResult.improvement = std::max(0.0f, bestResult.score - baseScore);
    bestResult.valid = bestResult.score > (baseScore + minimumImprovement);
    if(! bestResult.valid) {
        bestResult.phaseLagsRad = {0.0f, 0.0f};
        bestResult.improvement = 0.0f;
    }
    return bestResult;
}

void PhaseAssist::updateTargetsFromSearch(const SearchResult& searchResult, Mode mode, bool allowUpdate) noexcept
{
    if(mode == Mode::off || ! allowUpdate || ! searchResult.valid) {
        for(auto& targetPhase : smoothedTargetPhaseLagRad) {
            targetPhase *= idleDecay;
        }
        smoothedImprovement *= idleDecay;
        std::fill(targetSectionActive.begin(), targetSectionActive.end(), false);
        if(smoothedTargetPhaseLagRad[0] < 0.005f && smoothedTargetPhaseLagRad[1] < 0.005f) {
            for(auto& section : sections) {
                section.reset();
            }
        }
    } else {
        smoothedTargetPhaseLagRad[0] +=
            coefficientSmoothing * (searchResult.phaseLagsRad[0] - smoothedTargetPhaseLagRad[0]);
        smoothedTargetPhaseLagRad[1] +=
            coefficientSmoothing * (searchResult.phaseLagsRad[1] - smoothedTargetPhaseLagRad[1]);
        smoothedImprovement += coefficientSmoothing * (searchResult.improvement - smoothedImprovement);
        targetSectionActive[0] = smoothedTargetPhaseLagRad[0] >= 0.01f;
        targetSectionActive[1] = mode == Mode::cascade && smoothedTargetPhaseLagRad[1] >= 0.01f;
    }

    sections[0].setPhaseLag(targetSectionActive[0] ? smoothedTargetPhaseLagRad[0] : 0.0f,
                            mode == Mode::broad ? broadCenterFrequencyHz : lowCenterFrequencyHz,
                            sampleRateHz);
    sections[1].setPhaseLag(
        targetSectionActive[1] ? smoothedTargetPhaseLagRad[1] : 0.0f, highCenterFrequencyHz, sampleRateHz);
}

void PhaseAssist::processBlock(juce::AudioBuffer<float>& buffer,
                               int referenceChannel,
                               int measuredChannel,
                               Mode mode,
                               bool allowUpdate)
{
    if(mode == Mode::off || referenceChannel < 0 || measuredChannel < 0 || referenceChannel >= buffer.getNumChannels()
       || measuredChannel >= buffer.getNumChannels()) {
        updateTargetsFromSearch({}, Mode::off, false);
        smoothedBeforeCorrelation *= idleDecay;
        smoothedAfterCorrelation *= idleDecay;
        return;
    }

    const auto* referenceSamples = buffer.getReadPointer(referenceChannel);
    const auto* measuredSamples = buffer.getReadPointer(measuredChannel);
    const auto beforeCorrelation = calculateCorrelation(referenceSamples, measuredSamples, buffer.getNumSamples());

    recentReferenceSamples.insert(
        recentReferenceSamples.end(), referenceSamples, referenceSamples + buffer.getNumSamples());
    if(static_cast<int>(recentReferenceSamples.size()) > historyLimitSamples) {
        recentReferenceSamples.erase(recentReferenceSamples.begin(),
                                     recentReferenceSamples.begin()
                                         + (static_cast<int>(recentReferenceSamples.size()) - historyLimitSamples));
    }

    recentMeasuredSamples.insert(
        recentMeasuredSamples.end(), measuredSamples, measuredSamples + buffer.getNumSamples());
    if(static_cast<int>(recentMeasuredSamples.size()) > historyLimitSamples) {
        recentMeasuredSamples.erase(recentMeasuredSamples.begin(),
                                    recentMeasuredSamples.begin()
                                        + (static_cast<int>(recentMeasuredSamples.size()) - historyLimitSamples));
    }

    const auto searchSampleCount =
        static_cast<int>(std::min(recentReferenceSamples.size(), recentMeasuredSamples.size()));
    const auto searchResult =
        findBestConfiguration(recentReferenceSamples.data(), recentMeasuredSamples.data(), searchSampleCount, mode);
    updateTargetsFromSearch(searchResult, mode, allowUpdate);

    auto* outputSamples = buffer.getWritePointer(measuredChannel);

    for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        auto value = outputSamples[sample];
        value = sections[0].processSample(value);
        value = sections[1].processSample(value);
        outputSamples[sample] = value;
    }

    const auto afterCorrelation = calculateCorrelation(referenceSamples, outputSamples, buffer.getNumSamples());
    smoothedBeforeCorrelation += coefficientSmoothing * (beforeCorrelation - smoothedBeforeCorrelation);
    smoothedAfterCorrelation += coefficientSmoothing * (afterCorrelation - smoothedAfterCorrelation);
}

auto PhaseAssist::isActive() const noexcept -> bool
{
    return targetSectionActive[0] || targetSectionActive[1];
}

auto PhaseAssist::getStrength() const noexcept -> float
{
    constexpr auto broadMaximumPhaseLag = 0.20f;
    constexpr auto cascadeMaximumPhaseLag = 0.12f;

    const auto lowBandStrength = juce::jlimit(0.0f, 1.0f, smoothedTargetPhaseLagRad[0] / broadMaximumPhaseLag);
    const auto highBandStrength = juce::jlimit(0.0f, 1.0f, smoothedTargetPhaseLagRad[1] / cascadeMaximumPhaseLag);

    if(targetSectionActive[1]) {
        return 0.5f * (lowBandStrength + highBandStrength);
    }

    return targetSectionActive[0] ? lowBandStrength : 0.0f;
}

auto PhaseAssist::getImprovement() const noexcept -> float
{
    return std::max(0.0f, smoothedImprovement);
}

auto PhaseAssist::getBeforeCorrelation() const noexcept -> float
{
    return smoothedBeforeCorrelation;
}

auto PhaseAssist::getAfterCorrelation() const noexcept -> float
{
    return smoothedAfterCorrelation;
}

} // namespace didi_compensator::dsp
