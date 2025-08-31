#pragma once

#include "PeakFinder.h"
#include "Results.h"
#include "AmplitudeStats.h"
#include "Config.h"
#include "Clock.h"

#include "DidiCompensate/core/AnalysisBuffer.h"
#include "DidiCompensate/core/DelayHistory.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>

namespace audio_plugin::dsp {

class CrossCorrelator
{
public:
    CrossCorrelator() = default;
    ~CrossCorrelator() = default;

    void initialize(double sampleRate);
    void tick(int blockSamples) noexcept;

    void setDelay(core::DelayHistory* history, int initialDelayRange);
    void setSize(int bufferSize, int windowSize, int channelCount);
    void setParameters(const std::atomic<float>* referenceTrackIndex, const std::atomic<float>* threshold);
    void clear();

    void analyzeChannel(int channel);
    void analyzeChannels(int numChannels);
    juce::Array<bool>* getActiveChannelsForAnalysis();
    void enableAnalysisForChannel(int channel);
    void disableAnalysisForChannel(int channel);

    [[nodiscard]] float getAdaptiveThreshold(int channel, float threshold, float peakWeight) const;

    void applyCrossCorrelation();
    void apply(int channel);
    void computeCrossCorrelator(juce::AudioBuffer<float>* buffer, int maxDelayInSamples);
    void computeCrossCorrelatorVector(juce::AudioBuffer<float>* buffer, int maxDelayInSamples);

    void normalize(juce::AudioBuffer<float>* buffer);
    void pushBuffer(juce::AudioBuffer<float>* buffer);

    float getDeltaPeaks(std::vector<float> inVect, std::vector<int> outVect);
    static float getMaxPeak(std::vector<float> inVect, std::vector<int> outVect);
    void getPeakInfo(std::vector<float> inVect, std::vector<int> outVect);

    void updateCorrelationStats(int channel, float correlation, float phase, float delay);

    void setMatrixValue(juce::Array<float>* matrix, int channelIndex, int frameIndex, float value) const
    {
        matrix->set((channelIndex * config.numWindows) + frameIndex, value);
    }

    float getMatrixValue(juce::Array<float>* matrix, int channelIndex, int frameIndex) const
    {
        return matrix->getUnchecked((channelIndex * config.numWindows) + frameIndex);
    }

#ifdef UNIT_TESTING
    Clock& _testClock() noexcept
    {
        return analysisClock;
    }
    bool _testIsReady() const noexcept
    {
        return isReady;
    }
    void _testSetIsReady(bool v) noexcept
    {
        isReady = v;
    }
    void _testPrepareClock(double sr) noexcept
    {
        analysisClock.prepare(sr);
    }

public:
#else
private:
#endif
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrossCorrelator)
    Config config;
    PeakFinder peakFinder;
    Clock analysisClock;

    core::DelayHistory* delayHistory;
    const std::atomic<float>* detectionThreshold;
    const std::atomic<float>* referenceTrack;
    float defaultThreshold = 0.05f;
    int defaultRefTrack = 0;

    core::AnalysisBuffer analysisBuffer;
    juce::AudioBuffer<float> internalBuffer;

    core::Results results;
    core::AmplitudeStats stats;

    juce::Array<float> correlationResults; // repeated inside results
    std::vector<float> correlationResultsVector;
    juce::Array<float> correlationSumIndices;

    float peakContrastRatio;
    int firstPeakPosition;
    int secondPeakPosition;

    int maxDelay;
    int minDelay;

    std::atomic<bool> isReady {true};
    juce::dsp::IIR::Filter<float> analysisBandPassLeft;
    juce::dsp::IIR::Filter<float> analysisBandPassRight;

    float estimateSubSampleDelay(const std::vector<float>& corr, int peakIndex, int maxDelay);
};
} // namespace audio_plugin::dsp
