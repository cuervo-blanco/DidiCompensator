#pragma once

#include "PeakFinder.h"
#include "Results.h"
#include "AmplitudeStats.h"

#include "DidiCompensate/core/AnalysisBuffer.h"
#include "DidiCompensate/core/DelayHistory.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>

namespace audio_plugin::dsp {
class CrossCorrelation : public juce::Timer
{
public:
    CrossCorrelation() = default;
    ~CrossCorrelation() override = default;
    void timerCallback() override;

    void initialize(double sampleRate,
                    int channelCount,
                    int referenceTrackIndex,
                    int windowSize,
                    int maxDelayInSamples,
                    int bufferSize,
                    core::DelayHistory* delaySetup,
                    float* threshold);

    void analyzeChannels();
    juce::Array<bool>* getActiveChannelsForAnalysis();
    void enableAnalysisForChannel(int channel);
    void disableAnalysisForChannel(int channel);

    void applyCrossCorrelation(int channel);
    void computeCrossCorrelation(juce::AudioBuffer<float>* buffer, int maxDelayInSamples);
    void computeCrossCorrelationVector(juce::AudioBuffer<float>* buffer, int maxDelayInSamples);

    void normalize(juce::AudioBuffer<float>* buffer);
    void pushBuffer(juce::AudioBuffer<float>* buffer);

    float getDeltaPeaks(std::vector<float> inVect, std::vector<int> outVect);
    static float getMaxPeak(std::vector<float> inVect, std::vector<int> outVect);
    void getPeakInfo(std::vector<float> inVect, std::vector<int> outVect);

    void updateCorrelationStats(int channel, float correlation, float phase, float delay);

    void setMatrixValue(juce::Array<float>* matrix, int channelIndex, int frameIndex, float value) const
    {
        matrix->set((channelIndex * numWindows) + frameIndex, value);
    }

    float getMatrixValue(juce::Array<float>* matrix, int channelIndex, int frameIndex) const
    {
        return matrix->getUnchecked((channelIndex * numWindows) + frameIndex);
    }

#ifdef UNIT_TESTING
public:
#else
private:
#endif
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrossCorrelation)

    core::DelayHistory* delayHistory;
    core::AnalysisBuffer analysisBuffer;
    core::Results results;
    core::AmplitudeStats amplitudeStats;

    float* detectionThreshold;

    juce::AudioBuffer<float> sampleBuffer;
    juce::Array<float> correlationResults; // repeated inside results
    std::vector<float> correlationResultsVector;
    juce::Array<float> correlationSumIndices;

    PeakFinder peakFinder;
    int bufferSize;
    int numWindows;
    int inputChannels;
    int referenceTrack;
    int correlationWindowSize;

    float peakContrastRatio;
    int firstPeakPosition;
    int secondPeakPosition;
    int maxDelay;

    bool isReady {true};
    juce::dsp::IIR::Filter<float> analysisBandPassLeft;
    juce::dsp::IIR::Filter<float> analysisBandPassRight;

    float estimateSubSampleDelay(const std::vector<float>& corr, int peakIndex, int maxDelay);
};
} // namespace audio_plugin::dsp
