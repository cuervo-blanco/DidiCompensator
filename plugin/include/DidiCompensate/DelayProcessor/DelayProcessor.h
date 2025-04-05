#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include "AmplitudeAnalyzer.h"
#include "CrossCorrelationAnalyzer.h"
#include "CorrelationTracker.h"

namespace audio_settings { 
    struct Settings; 
}

namespace audio_plugin {

class DelayProcessor : public juce::Component, private juce::Timer {
public:
    DelayProcessor();
    ~DelayProcessor() override;

    void initialize(audio_settings::Settings* settingsConfig);

    void analyzeAudioChannels();
    void applyCrossCorrelation(int channel);

    void enableAnalysisForChannel(int channel);
    void disableAnalysisForChannel(int channel);

    bool hasAnalysisEnabled(int channel) const;
    int numberOfCrossCorrelationFrames() const;

private:
  friend class TestDelayProcessor;
    void timerCallback() override;
    void detectAndUpdatePeaks(int channel);
    void selectMaxPeakForCrossCorrelation();
    void handleCrossCorrelationPeaks(int channel);
    void performCrossCorrelation(int channel);
    bool isChannelEnabledForAnalysis(int channel) const;

    void initializeCompensationSettings();
    void initializeAnalysisResults();
    void initializeCorrelationResults(audio_settings::DelayCorrelationResults& results, int channel);
    void initializeSampleBuffers();

    std::unique_ptr<AmplitudeAnalyzer> amplitudeAnalyzer;
    std::unique_ptr<CrossCorrelationAnalyzer> crossCorrelationAnalyzer;
    std::unique_ptr<CorrelationTracker> correlationTracker;

    audio_settings::Settings* delaySettings { nullptr };

    int relativeRingBufferSize { 0 };
    bool isFree { true };
    PeakFinder peakFinder;

    juce::Array<bool> activeChannelsForAnalysis;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DelayProcessor)
};

} // namespace audio_plugin

