#include "DidiCompensate/DelayProcessor/DelayProcessor.h"
#include "DidiCompensate/DelayProcessor/AmplitudeAnalyzer.h"
#include "DidiCompensate/DelayProcessor/CrossCorrelationAnalyzer.h"
#include "DidiCompensate/DelayProcessor/CorrelationTracker.h"
#include "DidiCompensate/Settings.h"

namespace audio_plugin {

DelayProcessor::DelayProcessor(){
    amplitudeAnalyzer = std::make_unique<AmplitudeAnalyzer>();
    crossCorrelationAnalyzer = std::make_unique<CrossCorrelationAnalyzer>();
    correlationTracker = std::make_unique<CorrelationTracker>();
}

DelayProcessor::~DelayProcessor() {}

void DelayProcessor::initialize(audio_settings::Settings* settingsConfig){
    delaySettings = settingsConfig;

    relativeRingBufferSize = 
        (delaySettings->compensationSettings().crossCorrelationWindowSize 
            / delaySettings->bufferSettings().bufferSize) 
        + 1;
    delaySettings->compensationSettings().minDelaySamples = 
      std::min(
          delaySettings->compensationSettings().minDelaySamples, 
          delaySettings->compensationSettings().maxDelaySamples
      );

    activeChannelsForAnalysis.clearQuick();
    activeChannelsForAnalysis.insertMultiple(
        0, false, delaySettings->inputChannels()
    );

    amplitudeAnalyzer->initialize(delaySettings);
    crossCorrelationAnalyzer->initialize(delaySettings, relativeRingBufferSize);
    correlationTracker->initialize(delaySettings, relativeRingBufferSize);
    for(int ch = 0; ch < delaySettings->channelsToAnalyze(); ++ch) {
      enableAnalysisForChannel(ch);
    }
}

int DelayProcessor::numberOfCrossCorrelationFrames() const {
    return relativeRingBufferSize;
}

void DelayProcessor::enableAnalysisForChannel(int channel) {
    if (channel >= activeChannelsForAnalysis.size())
        return;

    activeChannelsForAnalysis.set(channel, true);
}

void DelayProcessor::disableAnalysisForChannel(int channel) {
    if (channel >= activeChannelsForAnalysis.size())
        return;

    activeChannelsForAnalysis.set(channel, false);
}

bool DelayProcessor::hasAnalysisEnabled(int channel) const {
    if (channel >= activeChannelsForAnalysis.size())
        return false;

    return activeChannelsForAnalysis.getUnchecked(channel);
}

void DelayProcessor::analyzeAudioChannels() {
    for (int ch = 0; ch < delaySettings->inputChannels(); ++ch){
        if (! hasAnalysisEnabled(ch)){
            continue;
        }

        amplitudeAnalyzer->updateGlobalMaxAmplitude(ch);
        amplitudeAnalyzer->updateAverageAmplitude(ch);
        amplitudeAnalyzer->updateInstantaneousPeak(ch);
    }

    int selectedChannel = amplitudeAnalyzer->findChannelWithMaxPeak(
                              activeChannelsForAnalysis
                          );

    if (selectedChannel >= 0 && isFree) {
        applyCrossCorrelation(selectedChannel);
    }
}

void DelayProcessor::applyCrossCorrelation(int channel) {
    if (! amplitudeAnalyzer->validateAmplitudeResults(channel)){
        return;
    }

    amplitudeAnalyzer->updateReferenceAmplitudes();

    if (amplitudeAnalyzer->shouldPerformCrossCorrelation()){
        isFree = false;

        crossCorrelationAnalyzer->prepareSampleFrames(channel);
        crossCorrelationAnalyzer->runCrossCorrelationAnalysis();

        auto peaks = crossCorrelationAnalyzer->findPeaks();
        auto peakInfo = crossCorrelationAnalyzer->extractPeakInformation(peaks);

        if (peakInfo.peakAmplitudeDiff > CrossCorrelationAnalyzer::PEAK_DETECTION_THRESHOLD) {
            correlationTracker->insertCorrelationObservation(channel, 
                                                             peakInfo.peakAmplitudeDiff,
                                                             1.0f,
                                                             static_cast<float>(peakInfo.primaryPeakOffset));
        }
        startTimer(50);
    }
}

void DelayProcessor::timerCallback(){
    isFree = true;
    stopTimer();
}
} // namespace audio_plugin

