#include "DidiCompensate/dsp/PhaseAssist.h"

#include <algorithm>
#include <cmath>

namespace didi_compensate::dsp {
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

float PhaseAssist::AllPassSection::processSample(float input) noexcept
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
    for(auto& history : recentSamples) {
        history.clear();
    }

    std::fill(smoothedTargetPhaseLagRad.begin(), smoothedTargetPhaseLagRad.end(), 0.0f);
    std::fill(targetSectionActive.begin(), targetSectionActive.end(), false);

    for(auto& channelState : channelStates) {
        for(auto& section : channelState.sections) {
            section.reset();
        }
    }

    activeChannel = -1;
}

float PhaseAssist::calculateCorrelation(const float* referenceSamples,
                                        const float* measuredSamples,
                                        int numSamples) const noexcept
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

float PhaseAssist::evaluateCandidate(const float* referenceSamples,
                                     const float* measuredSamples,
                                     int numSamples,
                                     int targetChannel,
                                     const std::array<float, 2>& phaseLagsRad,
                                     Mode mode) const
{
    if(referenceSamples == nullptr || measuredSamples == nullptr || numSamples <= 0) {
        return -1.0f;
    }

    std::vector<float> referenceProcessed(referenceSamples, referenceSamples + numSamples);
    std::vector<float> measuredProcessed(measuredSamples, measuredSamples + numSamples);

    auto applySectionChain = [this, mode](std::vector<float>& signal, const std::array<float, 2>& phaseLagRadians) {
        std::array<AllPassSection, 2> sections;
        sections[0].setPhaseLag(
            phaseLagRadians[0], mode == Mode::broad ? broadCenterFrequencyHz : lowCenterFrequencyHz, sampleRateHz);
        sections[1].setPhaseLag(mode == Mode::cascade ? phaseLagRadians[1] : 0.0f, highCenterFrequencyHz, sampleRateHz);

        for(auto& sample : signal) {
            sample = sections[0].processSample(sample);
            sample = sections[1].processSample(sample);
        }
    };

    if(targetChannel == 0) {
        applySectionChain(referenceProcessed, phaseLagsRad);
    } else {
        applySectionChain(measuredProcessed, phaseLagsRad);
    }

    return calculateCorrelation(referenceProcessed.data(), measuredProcessed.data(), numSamples);
}

PhaseAssist::SearchResult PhaseAssist::findBestConfiguration(const float* referenceSamples,
                                                             const float* measuredSamples,
                                                             int numSamples,
                                                             int referenceChannel,
                                                             int measuredChannel,
                                                             Mode mode) const
{
    SearchResult bestResult;
    const auto baseScore = calculateCorrelation(referenceSamples, measuredSamples, numSamples);

    if(mode == Mode::broad) {
        for(const auto targetChannel : {referenceChannel, measuredChannel}) {
            for(const auto phaseLag : broadPhaseCandidates) {
                const std::array<float, 2> phaseLags {phaseLag, 0.0f};
                const auto score =
                    evaluateCandidate(referenceSamples, measuredSamples, numSamples, targetChannel, phaseLags, mode);
                if(score > bestResult.score) {
                    bestResult.targetChannel = targetChannel;
                    bestResult.phaseLagsRad = phaseLags;
                    bestResult.score = score;
                }
            }
        }
    } else if(mode == Mode::cascade) {
        for(const auto targetChannel : {referenceChannel, measuredChannel}) {
            for(const auto lowPhase : cascadePhaseCandidates) {
                for(const auto highPhase : cascadePhaseCandidates) {
                    const std::array<float, 2> phaseLags {lowPhase, highPhase};
                    const auto score = evaluateCandidate(
                        referenceSamples, measuredSamples, numSamples, targetChannel, phaseLags, mode);
                    if(score > bestResult.score) {
                        bestResult.targetChannel = targetChannel;
                        bestResult.phaseLagsRad = phaseLags;
                        bestResult.score = score;
                    }
                }
            }
        }
    }

    bestResult.valid = bestResult.score > (baseScore + minimumImprovement);
    if(! bestResult.valid) {
        bestResult.targetChannel = -1;
        bestResult.phaseLagsRad = {0.0f, 0.0f};
    }
    return bestResult;
}

void PhaseAssist::updateTargetsFromSearch(const SearchResult& searchResult, Mode mode, bool allowUpdate) noexcept
{
    if(mode == Mode::off || ! allowUpdate || ! searchResult.valid) {
        for(auto& targetPhase : smoothedTargetPhaseLagRad) {
            targetPhase *= idleDecay;
        }
        std::fill(targetSectionActive.begin(), targetSectionActive.end(), false);
        if(smoothedTargetPhaseLagRad[0] < 0.005f && smoothedTargetPhaseLagRad[1] < 0.005f) {
            for(auto& channelState : channelStates) {
                for(auto& section : channelState.sections) {
                    section.reset();
                }
            }
            activeChannel = -1;
        }
    } else {
        if(activeChannel != searchResult.targetChannel) {
            for(auto& channelState : channelStates) {
                for(auto& section : channelState.sections) {
                    section.reset();
                }
            }
            activeChannel = searchResult.targetChannel;
        }

        smoothedTargetPhaseLagRad[0] +=
            coefficientSmoothing * (searchResult.phaseLagsRad[0] - smoothedTargetPhaseLagRad[0]);
        smoothedTargetPhaseLagRad[1] +=
            coefficientSmoothing * (searchResult.phaseLagsRad[1] - smoothedTargetPhaseLagRad[1]);
        targetSectionActive[0] = smoothedTargetPhaseLagRad[0] >= 0.01f;
        targetSectionActive[1] = mode == Mode::cascade && smoothedTargetPhaseLagRad[1] >= 0.01f;
    }

    for(int channel = 0; channel < static_cast<int>(channelStates.size()); ++channel) {
        auto& channelState = channelStates[static_cast<size_t>(channel)];
        if(channel != activeChannel) {
            for(auto& section : channelState.sections) {
                section.reset();
            }
            continue;
        }

        channelState.sections[0].setPhaseLag(targetSectionActive[0] ? smoothedTargetPhaseLagRad[0] : 0.0f,
                                             mode == Mode::broad ? broadCenterFrequencyHz : lowCenterFrequencyHz,
                                             sampleRateHz);
        channelState.sections[1].setPhaseLag(
            targetSectionActive[1] ? smoothedTargetPhaseLagRad[1] : 0.0f, highCenterFrequencyHz, sampleRateHz);
    }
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
        return;
    }

    for(const auto channel : {referenceChannel, measuredChannel}) {
        auto& history = recentSamples[static_cast<size_t>(channel)];
        const auto* samples = buffer.getReadPointer(channel);
        history.insert(history.end(), samples, samples + buffer.getNumSamples());
        if(static_cast<int>(history.size()) > historyLimitSamples) {
            history.erase(history.begin(), history.begin() + (static_cast<int>(history.size()) - historyLimitSamples));
        }
    }

    const auto searchSampleCount =
        static_cast<int>(std::min(recentSamples[static_cast<size_t>(referenceChannel)].size(),
                                  recentSamples[static_cast<size_t>(measuredChannel)].size()));
    const auto searchResult = findBestConfiguration(recentSamples[static_cast<size_t>(referenceChannel)].data(),
                                                    recentSamples[static_cast<size_t>(measuredChannel)].data(),
                                                    searchSampleCount,
                                                    referenceChannel,
                                                    measuredChannel,
                                                    mode);
    updateTargetsFromSearch(searchResult, mode, allowUpdate);

    if(activeChannel < 0 || activeChannel >= buffer.getNumChannels()) {
        return;
    }

    auto* outputSamples = buffer.getWritePointer(activeChannel);
    auto& channelState = channelStates[static_cast<size_t>(activeChannel)];

    for(int sample = 0; sample < buffer.getNumSamples(); ++sample) {
        auto value = outputSamples[sample];
        value = channelState.sections[0].processSample(value);
        value = channelState.sections[1].processSample(value);
        outputSamples[sample] = value;
    }
}

bool PhaseAssist::isActive() const noexcept
{
    return activeChannel >= 0 && (targetSectionActive[0] || targetSectionActive[1]);
}

} // namespace didi_compensate::dsp
