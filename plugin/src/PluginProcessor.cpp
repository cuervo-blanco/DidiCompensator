#include "DidiCompensate/JsonSerializer.h"
#include "DidiCompensate/PluginProcessor.h"
#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/core/Utils.h"
#include "DidiCompensate/licensing/LicenseServiceFactory.h"
#include "DidiCompensate/licensing/UnavailableLicenseService.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cmath>
#include <limits>

namespace didi_compensate {
namespace {
    constexpr std::array<int, 4> analysisWindowOptions {512, 1024, 2048, 4096};
    constexpr std::array<int, 4> adaptiveFirTapOptions {24, 48, 96, 192};
    constexpr int defaultAnalysisWindowIndex = 3;
    constexpr int defaultPhaseAssistModeIndex = 0;
    constexpr int defaultAdaptiveFirModeIndex = 0;
    constexpr int defaultAdaptiveFirTapCountIndex = 0;
    constexpr float maximumDelayStepPerBlockFactor = 0.33f;
    constexpr float minimumAnalysisThresholdDb = -96.0f;
    constexpr float defaultAnalysisThresholdDb = -34.0f;
    constexpr float clipDetectionThreshold = 0.999f;
    constexpr int clipHoldBlockCount = 24;

    auto sanitizeAppearanceMode(int storedValue) noexcept -> AppearanceMode
    {
        switch(static_cast<AppearanceMode>(storedValue)) {
            case AppearanceMode::system:
                return AppearanceMode::system;
            case AppearanceMode::light:
                return AppearanceMode::light;
            case AppearanceMode::dark:
            default:
                return AppearanceMode::dark;
        }
    }

    auto clampAnalysisThresholdDb(float value) noexcept -> float
    {
        return juce::jlimit(minimumAnalysisThresholdDb, 0.0f, value);
    }

    auto analysisThresholdDbToGain(float value) noexcept -> float
    {
        return juce::Decibels::decibelsToGain(clampAnalysisThresholdDb(value));
    }

    auto legacyAnalysisThresholdGainToDb(float legacyGain) noexcept -> float
    {
        const auto minimumGain = juce::Decibels::decibelsToGain(minimumAnalysisThresholdDb);
        const auto clampedGain = std::max(minimumGain, legacyGain);
        return clampAnalysisThresholdDb(juce::Decibels::gainToDecibels(clampedGain, minimumAnalysisThresholdDb));
    }

    auto formatThresholdText(float value, int) noexcept -> juce::String
    {
        return juce::String(clampAnalysisThresholdDb(value), 1) + " dBFS";
    }

    auto parseThresholdText(const juce::String& text) noexcept -> float
    {
        return clampAnalysisThresholdDb(text.upToFirstOccurrenceOf("dBFS", false, false).trim().getFloatValue());
    }

    auto formatPercentText(float value, int) noexcept -> juce::String
    {
        return juce::String(juce::jlimit(0.0f, 1.0f, value) * 100.0f, 0) + "%";
    }

    auto parsePercentText(const juce::String& text) noexcept -> float
    {
        return juce::jlimit(0.0f, 1.0f, text.upToFirstOccurrenceOf("%", false, false).trim().getFloatValue() / 100.0f);
    }

    void updateClipIndicatorHold(int& holdCounter, bool clipped) noexcept
    {
        if(clipped) {
            holdCounter = clipHoldBlockCount;
            return;
        }

        holdCounter = std::max(0, holdCounter - 1);
    }

    auto getAnalysisWindowFromIndex(int optionIndex) -> int
    {
        const auto clampedIndex = juce::jlimit(0, static_cast<int>(analysisWindowOptions.size()) - 1, optionIndex);
        return analysisWindowOptions[static_cast<size_t>(clampedIndex)];
    }

    auto createAnalysisWindowChoices() -> juce::StringArray
    {
        juce::StringArray labels;
        for(const auto windowSize : analysisWindowOptions) {
            labels.add(juce::String(windowSize) + " samples");
        }

        return labels;
    }

    auto createFramesPerSecondChoices() -> juce::StringArray
    {
        juce::StringArray labels;
        labels.add("23.976 fps");
        labels.add("24 fps");
        labels.add("25 fps");
        labels.add("29.97 fps");
        labels.add("30 fps");
        return labels;
    }

    auto createPhaseAssistChoices() -> juce::StringArray
    {
        return {"Off", "Broad", "Cascade"};
    }

    auto createChannelChoices() -> juce::StringArray
    {
        juce::StringArray labels;
        for(int channel = 0; channel < AudioPluginAudioProcessor::maximumSupportedChannelCount; ++channel) {
            labels.add("Channel " + juce::String(channel + 1));
        }

        return labels;
    }

    auto createAdaptiveFirModeChoices() -> juce::StringArray
    {
        return {"Off", "Auto", "Hold"};
    }

    auto createAdaptiveFirTapChoices() -> juce::StringArray
    {
        juce::StringArray labels;
        for(const auto tapCount : adaptiveFirTapOptions) {
            labels.add(juce::String(tapCount) + " taps");
        }

        return labels;
    }

    auto getAdaptiveFirTapCountFromIndex(int optionIndex) -> int
    {
        const auto clampedIndex = juce::jlimit(0, static_cast<int>(adaptiveFirTapOptions.size()) - 1, optionIndex);
        return adaptiveFirTapOptions[static_cast<size_t>(clampedIndex)];
    }

    auto getInvertChannelPolarityParameterId(int channel) -> juce::String
    {
        return "invertChannel" + juce::String(channel + 1) + "Polarity";
    }

    auto getChannelPostGainParameterId(int channel) -> juce::String
    {
        return "channel" + juce::String(channel + 1) + "PostGainDb";
    }

    auto migrateLegacyAdaptiveFirModeIndex(bool legacyEnabled, int legacyModeIndex) noexcept -> int
    {
        if(! legacyEnabled) {
            return 0;
        }

        return legacyModeIndex <= 0 ? 1 : 2;
    }

    auto clampChannelSelection(const std::atomic<float>* parameter, int channelCount, int fallbackChannel) noexcept
        -> int
    {
        if(channelCount <= 0) {
            return 0;
        }

        const auto selectedChannel = parameter != nullptr
                                         ? static_cast<int>(std::lround(parameter->load(std::memory_order_relaxed)))
                                         : fallbackChannel;
        return juce::jlimit(0, channelCount - 1, selectedChannel);
    }

    void migrateLegacyXmlAnalysisThreshold(juce::ValueTree& state)
    {
        for(auto child : state) {
            if(child["id"].toString() != "analysisThreshold") {
                continue;
            }

            const auto legacyThreshold = static_cast<float>(double(child.getProperty("value")));
            child.setProperty("value", legacyAnalysisThresholdGainToDb(legacyThreshold), nullptr);
            break;
        }
    }

    void migrateLegacyXmlAdaptiveFirMode(juce::ValueTree& state)
    {
        juce::ValueTree adaptiveFirModeState;
        auto adaptiveFirEnabled = false;

        for(auto child : state) {
            const auto parameterId = child["id"].toString();
            if(parameterId == "adaptiveFirEnabled") {
                adaptiveFirEnabled = static_cast<float>(double(child.getProperty("value"))) >= 0.5f;
            } else if(parameterId == "adaptiveFirMode") {
                adaptiveFirModeState = child;
            }
        }

        if(! adaptiveFirModeState.isValid()) {
            return;
        }

        const auto legacyModeIndex =
            juce::roundToInt(static_cast<float>(double(adaptiveFirModeState.getProperty("value"))));
        adaptiveFirModeState.setProperty(
            "value", migrateLegacyAdaptiveFirModeIndex(adaptiveFirEnabled, legacyModeIndex), nullptr);
    }

} // namespace

auto AudioPluginAudioProcessor::calculateZeroLagCorrelation(const juce::AudioBuffer<float>& buffer,
                                                            int firstChannel,
                                                            int secondChannel,
                                                            bool* valid) const noexcept -> float
{
    if(valid != nullptr) {
        *valid = false;
    }

    if(firstChannel < 0 || secondChannel < 0 || firstChannel >= buffer.getNumChannels()
       || secondChannel >= buffer.getNumChannels()) {
        return 0.0f;
    }

    const auto numSamples = buffer.getNumSamples();
    if(numSamples <= 0) {
        return 0.0f;
    }

    const auto* firstSamples = buffer.getReadPointer(firstChannel);
    const auto* secondSamples = buffer.getReadPointer(secondChannel);

    double crossSum = 0.0;
    double firstPower = 0.0;
    double secondPower = 0.0;

    for(int sample = 0; sample < numSamples; ++sample) {
        const auto firstValue = firstSamples[sample];
        const auto secondValue = secondSamples[sample];
        crossSum += static_cast<double>(firstValue) * static_cast<double>(secondValue);
        firstPower += static_cast<double>(firstValue) * static_cast<double>(firstValue);
        secondPower += static_cast<double>(secondValue) * static_cast<double>(secondValue);
    }

    const auto denominator = std::sqrt(firstPower * secondPower);
    if(denominator <= 1.0e-9) {
        return 0.0f;
    }

    if(valid != nullptr) {
        *valid = true;
    }

    return juce::jlimit(-1.0f, 1.0f, static_cast<float>(crossSum / denominator));
}

auto AudioPluginAudioProcessor::stepAppliedDelayTowardTarget(float currentDelay,
                                                             float targetDelay,
                                                             int blockLength) const noexcept -> float
{
    const auto maxStep = std::max(4.0f, static_cast<float>(std::max(1, blockLength)) * maximumDelayStepPerBlockFactor);
    const auto delta = targetDelay - currentDelay;

    if(std::abs(delta) <= maxStep) {
        return targetDelay;
    }

    return currentDelay + std::copysign(maxStep, delta);
}

AudioPluginAudioProcessor::AudioPluginAudioProcessor()
    : AudioPluginAudioProcessor(licensing::createDefaultLicenseService())
{
}

AudioPluginAudioProcessor::AudioPluginAudioProcessor(std::unique_ptr<licensing::LicenseService> injectedLicenseService)
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameterState(*this, nullptr, "Parameters", createParameterLayout()),
      compensationEnabledParameter(parameterState.getRawParameterValue("compensationEnabled")),
      referenceChannelParameter(parameterState.getRawParameterValue("referenceChannel")),
      analysisThresholdParameter(parameterState.getRawParameterValue("analysisThreshold")),
      minimumConfidenceParameter(parameterState.getRawParameterValue("minimumConfidence")),
      analysisWindowParameter(parameterState.getRawParameterValue("analysisWindowSize")),
      framesPerSecondParameter(parameterState.getRawParameterValue("framesPerSecond")),
      phaseAssistModeParameter(parameterState.getRawParameterValue("phaseAssistMode")),
      adaptiveFirEnabledParameter(parameterState.getRawParameterValue("adaptiveFirEnabled")),
      adaptiveFirModeParameter(parameterState.getRawParameterValue("adaptiveFirMode")),
      adaptiveFirTapCountParameter(parameterState.getRawParameterValue("adaptiveFirTapCount")),
      adaptiveFirMixParameter(parameterState.getRawParameterValue("adaptiveFirMix")),
      adaptiveFirIntensityParameter(parameterState.getRawParameterValue("adaptiveFirIntensity")),
      licenseService(injectedLicenseService != nullptr ? std::move(injectedLicenseService)
                                                       : licensing::createDefaultLicenseService())
{
    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        channelAlignmentEnabledStates[static_cast<size_t>(channel)].store(true, std::memory_order_relaxed);
        channelDisplayNames[static_cast<size_t>(channel)] = getDefaultChannelName(channel);
    }

    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        invertChannelPolarityParameters[static_cast<size_t>(channel)] =
            parameterState.getRawParameterValue(getInvertChannelPolarityParameterId(channel));
        channelPostGainParameters[static_cast<size_t>(channel)] =
            parameterState.getRawParameterValue(getChannelPostGainParameterId(channel));
    }

    parameterState.addParameterListener("analysisWindowSize", this);
    parameterState.addParameterListener("analysisThreshold", this);
    parameterState.addParameterListener("minimumConfidence", this);
    initializeLicensing();
    resetUiState();
}

AudioPluginAudioProcessor::~AudioPluginAudioProcessor()
{
    parameterState.removeParameterListener("analysisWindowSize", this);
    parameterState.removeParameterListener("analysisThreshold", this);
    parameterState.removeParameterListener("minimumConfidence", this);
    delayLine.deallocate();
}

void AudioPluginAudioProcessor::initializeLicensing()
{
    if(licenseService == nullptr) {
        licenseService = licensing::createDefaultLicenseService();
    }

    storeLicenseSnapshot(licenseService->getSnapshot());
    refreshLicenseState();
}

void AudioPluginAudioProcessor::storeLicenseSnapshot(const licensing::LicenseSnapshot& snapshot)
{
    {
        const std::scoped_lock lock {licenseSnapshotMutex};
        licenseSnapshot = snapshot;
    }

    licenseProcessingAllowed.store(snapshot.allowsProcessing, std::memory_order_relaxed);
    licenseEnforcementActive.store(snapshot.enforcementEnabled, std::memory_order_relaxed);
}

auto AudioPluginAudioProcessor::getLicenseSnapshot() const -> licensing::LicenseSnapshot
{
    const std::scoped_lock lock {licenseSnapshotMutex};
    return licenseSnapshot;
}

auto AudioPluginAudioProcessor::isLicenseProcessingAllowed() const noexcept -> bool
{
    return licenseProcessingAllowed.load(std::memory_order_relaxed);
}

auto AudioPluginAudioProcessor::isLicenseEnforced() const noexcept -> bool
{
    return licenseEnforcementActive.load(std::memory_order_relaxed);
}

auto AudioPluginAudioProcessor::refreshLicenseState() -> licensing::LicenseOperationResult
{
    if(licenseService == nullptr) {
        auto unavailableService =
            std::make_unique<licensing::UnavailableLicenseService>("No licensing service is available.", false);
        licenseService = std::move(unavailableService);
    }

    const auto result = licenseService->refresh();
    storeLicenseSnapshot(result.snapshot);
    trackingRefreshRequested.store(true, std::memory_order_relaxed);
    analysisPipelineDirty.store(true, std::memory_order_relaxed);
    return result;
}

auto AudioPluginAudioProcessor::activateLicenseOnline(const juce::String& licenseKey)
    -> licensing::LicenseOperationResult
{
    const auto result =
        licenseService != nullptr ? licenseService->activateOnline(licenseKey) : licensing::LicenseOperationResult {};
    storeLicenseSnapshot(result.snapshot);
    trackingRefreshRequested.store(true, std::memory_order_relaxed);
    analysisPipelineDirty.store(true, std::memory_order_relaxed);
    return result;
}

auto AudioPluginAudioProcessor::deactivateLicense() -> licensing::LicenseOperationResult
{
    const auto result =
        licenseService != nullptr ? licenseService->deactivateCurrentLicense() : licensing::LicenseOperationResult {};
    storeLicenseSnapshot(result.snapshot);
    trackingRefreshRequested.store(true, std::memory_order_relaxed);
    analysisPipelineDirty.store(true, std::memory_order_relaxed);
    return result;
}

auto AudioPluginAudioProcessor::generateOfflineActivationRequest(const juce::String& licenseKey,
                                                                 const juce::File& outputFile)
    -> licensing::LicenseOperationResult
{
    const auto result = licenseService != nullptr
                            ? licenseService->generateOfflineActivationRequest(licenseKey, outputFile)
                            : licensing::LicenseOperationResult {};
    storeLicenseSnapshot(result.snapshot);
    return result;
}

auto AudioPluginAudioProcessor::applyOfflineActivationResponse(const juce::File& responseFile)
    -> licensing::LicenseOperationResult
{
    const auto result = licenseService != nullptr ? licenseService->applyOfflineActivationResponse(responseFile)
                                                  : licensing::LicenseOperationResult {};
    storeLicenseSnapshot(result.snapshot);
    trackingRefreshRequested.store(true, std::memory_order_relaxed);
    analysisPipelineDirty.store(true, std::memory_order_relaxed);
    return result;
}

auto AudioPluginAudioProcessor::getName() const -> const juce::String
{
    return JucePlugin_Name;
}

auto AudioPluginAudioProcessor::acceptsMidi() const -> bool
{
#if JucePlugin_WantsMidiInput
    return true;
#else
    return false;
#endif
}

auto AudioPluginAudioProcessor::producesMidi() const -> bool
{
#if JucePlugin_ProducesMidiOutput
    return true;
#else
    return false;
#endif
}

auto AudioPluginAudioProcessor::isMidiEffect() const -> bool
{
#if JucePlugin_IsMidiEffect
    return true;
#else
    return false;
#endif
}

auto AudioPluginAudioProcessor::getTailLengthSeconds() const -> double
{
    return 0.0;
}

auto AudioPluginAudioProcessor::getNumPrograms() -> int
{
    return 1;
}

auto AudioPluginAudioProcessor::getCurrentProgram() -> int
{
    return 0;
}

void AudioPluginAudioProcessor::setCurrentProgram(int index)
{
    juce::ignoreUnused(index);
}

auto AudioPluginAudioProcessor::getProgramName(int index) -> const juce::String
{
    juce::ignoreUnused(index);
    return {};
}

void AudioPluginAudioProcessor::changeProgramName(int index, const juce::String& newName)
{
    juce::ignoreUnused(index, newName);
}

void AudioPluginAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    refreshLicenseState();

    const auto maxInputChannels = getTotalNumInputChannels();
    const double targetMs = 2.0;
    interpolationSamples = juce::jlimit(16, 256, juce::roundToInt(sampleRate * (targetMs / 1000.0)));
    for(auto& phaseAssistStage : phaseAssistStages) {
        phaseAssistStage.prepare(sampleRate, std::max(samplesPerBlock, 256));
    }
    adaptiveFirFilter.setTapCount(adaptiveFirTapCountParameter != nullptr
                                      ? getAdaptiveFirTapCountFromIndex(static_cast<int>(
                                          std::lround(adaptiveFirTapCountParameter->load(std::memory_order_relaxed))))
                                      : adaptiveFirTapOptions[static_cast<size_t>(defaultAdaptiveFirTapCountIndex)]);
    adaptiveFirFilter.prepare(sampleRate, std::max(samplesPerBlock, 256));
    analysisPipelineDirty.store(true, std::memory_order_relaxed);
    configureAnalysisPipeline(sampleRate, samplesPerBlock, maxInputChannels, true);
    analysisPipelineDirty.store(false, std::memory_order_relaxed);
    publishUiState(compensationEnabledParameter == nullptr
                   || compensationEnabledParameter->load(std::memory_order_relaxed) >= 0.5f);
}

void AudioPluginAudioProcessor::releaseResources()
{
    for(auto& phaseAssistStage : phaseAssistStages) {
        phaseAssistStage.reset();
    }
    adaptiveFirFilter.reset();
    resetUiState();
}

auto AudioPluginAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const -> bool
{
#if JucePlugin_IsMidiEffect
    juce::ignoreUnused(layouts);
    return true;
#else
    const auto inputLayout = layouts.getMainInputChannelSet();
    const auto outputLayout = layouts.getMainOutputChannelSet();

    if(inputLayout.isDisabled() || outputLayout.isDisabled()) {
        return false;
    }

    const auto requestedInputChannelCount = inputLayout.size();
    const auto requestedOutputChannelCount = outputLayout.size();

    if(requestedInputChannelCount < 2 || requestedInputChannelCount > maximumSupportedChannelCount
       || requestedOutputChannelCount < 2 || requestedOutputChannelCount > maximumSupportedChannelCount) {
        return false;
    }

    if(wrapperType == juce::AudioProcessor::wrapperType_Standalone) {
        return requestedOutputChannelCount <= requestedInputChannelCount;
    }

    return requestedInputChannelCount == requestedOutputChannelCount;
#endif
}

void AudioPluginAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);

    juce::ScopedNoDenormals noDenormals;
    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();

    const auto forcePipelineRefresh = analysisPipelineDirty.exchange(false, std::memory_order_relaxed);
    configureAnalysisPipeline(getSampleRate() > 0.0 ? getSampleRate() : 44100.0,
                              expectedBlockSize,
                              totalNumInputChannels,
                              forcePipelineRefresh);
    const auto compensationEnabled = compensationEnabledParameter == nullptr
                                     || compensationEnabledParameter->load(std::memory_order_relaxed) >= 0.5f;

    // this is here to avoid screaming feedback
    for(auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i) {
        buffer.clear(i, 0, buffer.getNumSamples());
    }

    const auto safeChannels = std::min(inputChannelCount, buffer.getNumChannels());
    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        const auto inputRms = channel < safeChannels ? buffer.getRMSLevel(channel, 0, buffer.getNumSamples()) : 0.0f;
        const auto inputPeak = channel < safeChannels ? buffer.getMagnitude(channel, 0, buffer.getNumSamples()) : 0.0f;
        const auto inputClipped = channel < safeChannels && inputPeak >= clipDetectionThreshold;
        updateClipIndicatorHold(inputClipHoldBlocks[static_cast<size_t>(channel)], inputClipped);
        uiState.channels[static_cast<size_t>(channel)].inputRms.store(inputRms, std::memory_order_relaxed);
        uiState.channels[static_cast<size_t>(channel)].inputClipped.store(
            inputClipHoldBlocks[static_cast<size_t>(channel)] > 0, std::memory_order_relaxed);
    }

    if(isLicenseEnforced() && ! isLicenseProcessingAllowed()) {
        delayEstimator.clear();
        delayEstimator.invalidateTracking();
        adaptiveFirFilter.reset();
        for(auto& phaseAssistStage : phaseAssistStages) {
            phaseAssistStage.reset();
        }

        const auto activeDelayChannels = std::min(inputChannelCount, delayHistory.appliedDelaySamples.size());
        for(int channel = 0; channel < activeDelayChannels; ++channel) {
            delayHistory.targetDelaySamples.set(channel, 0.0f);
            delayHistory.appliedDelaySamples.set(channel, 0.0f);
        }

        uiState.postCorrelation.store(0.0f, std::memory_order_relaxed);
        uiState.postCorrelationAvailable.store(false, std::memory_order_relaxed);
        for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
            uiState.channels[static_cast<size_t>(channel)].postCorrelation.store(0.0f, std::memory_order_relaxed);
            uiState.channels[static_cast<size_t>(channel)].postCorrelationAvailable.store(false,
                                                                                          std::memory_order_relaxed);
        }

        for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
            const auto outputRms =
                channel < safeChannels ? buffer.getRMSLevel(channel, 0, buffer.getNumSamples()) : 0.0f;
            const auto outputPeak =
                channel < safeChannels ? buffer.getMagnitude(channel, 0, buffer.getNumSamples()) : 0.0f;
            const auto outputClipped = channel < safeChannels && outputPeak >= clipDetectionThreshold;
            updateClipIndicatorHold(outputClipHoldBlocks[static_cast<size_t>(channel)], outputClipped);
            uiState.channels[static_cast<size_t>(channel)].outputRms.store(outputRms, std::memory_order_relaxed);
            uiState.channels[static_cast<size_t>(channel)].outputClipped.store(
                outputClipHoldBlocks[static_cast<size_t>(channel)] > 0, std::memory_order_relaxed);
        }

        publishUiState(false);
        return;
    }

    delayEstimator.pushBuffer(&buffer);
    delayLine.store(&buffer, 0);

    if(trackingRefreshRequested.exchange(false, std::memory_order_relaxed)) {
        delayEstimator.invalidateTracking();
    }

    delayEstimator.updateDelayHistory();

    const auto phaseAssistMode = phaseAssistModeParameter != nullptr ? static_cast<dsp::PhaseAssist::Mode>(juce::jlimit(
                                     0, 2, static_cast<int>(phaseAssistModeParameter->load(std::memory_order_relaxed))))
                                                                     : dsp::PhaseAssist::Mode::off;
    const auto adaptiveFirMode =
        adaptiveFirModeParameter != nullptr ? static_cast<dsp::AdaptiveFirFilter::Mode>(
            juce::jlimit(0, 2, static_cast<int>(adaptiveFirModeParameter->load(std::memory_order_relaxed))))
                                            : dsp::AdaptiveFirFilter::Mode::off;
    const auto adaptiveFirTapCount =
        adaptiveFirTapCountParameter != nullptr
            ? getAdaptiveFirTapCountFromIndex(
                static_cast<int>(std::lround(adaptiveFirTapCountParameter->load(std::memory_order_relaxed))))
            : adaptiveFirTapOptions[static_cast<size_t>(defaultAdaptiveFirTapCountIndex)];
    adaptiveFirFilter.setTapCount(adaptiveFirTapCount);
    const auto adaptiveFirStageEnabled = adaptiveFirMode != dsp::AdaptiveFirFilter::Mode::off;
    const auto adaptiveFirMix =
        adaptiveFirMixParameter != nullptr ? adaptiveFirMixParameter->load(std::memory_order_relaxed) : 0.35f;
    const auto adaptiveFirIntensity = adaptiveFirIntensityParameter != nullptr
                                          ? adaptiveFirIntensityParameter->load(std::memory_order_relaxed)
                                          : 0.35f;
    const auto referenceChannel = getSelectedReferenceChannel();
    const auto focusChannel = getSelectedFocusChannel(referenceChannel);
    auto postCorrelationValid = false;
    std::array<float, maximumSupportedChannelCount> channelPostCorrelations {};
    std::array<bool, maximumSupportedChannelCount> channelPostCorrelationAvailable {};

    if(! compensationEnabled) {
        for(auto& phaseAssistStage : phaseAssistStages) {
            phaseAssistStage.reset();
        }
        adaptiveFirFilter.reset();

        const auto activeDelayChannels = std::min(inputChannelCount, delayHistory.appliedDelaySamples.size());
        for(int channel = 0; channel < activeDelayChannels; ++channel) {
            delayHistory.appliedDelaySamples.set(channel, 0.0f);
        }

        for(int channel = 0; channel < activeDelayChannels; ++channel) {
            if(isChannelPolarityInverted(channel)) {
                buffer.applyGain(channel, 0, buffer.getNumSamples(), -1.0f);
            }

            const auto postGain = getChannelPostGainLinear(channel);
            if(std::abs(postGain - 1.0f) > 1.0e-4f) {
                buffer.applyGain(channel, 0, buffer.getNumSamples(), postGain);
            }
        }

        for(int channel = 0; channel < activeDelayChannels; ++channel) {
            if(channel == referenceChannel) {
                channelPostCorrelations[static_cast<size_t>(channel)] = 1.0f;
                channelPostCorrelationAvailable[static_cast<size_t>(channel)] = true;
                continue;
            }

            if(! isChannelAvailableForAlignment(channel)) {
                channelPostCorrelations[static_cast<size_t>(channel)] = 0.0f;
                channelPostCorrelationAvailable[static_cast<size_t>(channel)] = false;
                continue;
            }

            auto correlationValid = false;
            channelPostCorrelations[static_cast<size_t>(channel)] =
                calculateZeroLagCorrelation(buffer, referenceChannel, channel, &correlationValid);
            channelPostCorrelationAvailable[static_cast<size_t>(channel)] = correlationValid;
        }

        for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
            uiState.channels[static_cast<size_t>(channel)].postCorrelation.store(
                channelPostCorrelations[static_cast<size_t>(channel)], std::memory_order_relaxed);
            uiState.channels[static_cast<size_t>(channel)].postCorrelationAvailable.store(
                channelPostCorrelationAvailable[static_cast<size_t>(channel)], std::memory_order_relaxed);
        }

        auto overallMeasuredCorrelation = 0.0f;
        auto overallMeasuredCorrelationAvailable = false;
        auto weightedCorrelationSum = 0.0f;
        auto weightSum = 0.0f;
        auto fallbackCorrelationSum = 0.0f;
        auto fallbackCorrelationCount = 0;
        for(int channel = 0; channel < activeDelayChannels; ++channel) {
            if(channel == referenceChannel || ! channelPostCorrelationAvailable[static_cast<size_t>(channel)]) {
                continue;
            }

            const auto analysisState = delayEstimator.getChannelAnalysisState(channel);
            const auto weight = juce::jlimit(0.0f, 1.0f, analysisState.confidence);
            weightedCorrelationSum += weight * channelPostCorrelations[static_cast<size_t>(channel)];
            weightSum += weight;
            fallbackCorrelationSum += channelPostCorrelations[static_cast<size_t>(channel)];
            ++fallbackCorrelationCount;
        }

        if(weightSum > 1.0e-6f) {
            overallMeasuredCorrelation = weightedCorrelationSum / weightSum;
            overallMeasuredCorrelationAvailable = true;
        } else if(fallbackCorrelationCount > 0) {
            overallMeasuredCorrelation = fallbackCorrelationSum / static_cast<float>(fallbackCorrelationCount);
            overallMeasuredCorrelationAvailable = true;
        }

        uiState.postCorrelation.store(overallMeasuredCorrelation, std::memory_order_relaxed);
        uiState.postCorrelationAvailable.store(overallMeasuredCorrelationAvailable, std::memory_order_relaxed);
        for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
            const auto outputRms =
                channel < activeDelayChannels ? buffer.getRMSLevel(channel, 0, buffer.getNumSamples()) : 0.0f;
            const auto outputPeak =
                channel < activeDelayChannels ? buffer.getMagnitude(channel, 0, buffer.getNumSamples()) : 0.0f;
            const auto outputClipped = channel < activeDelayChannels && outputPeak >= clipDetectionThreshold;
            updateClipIndicatorHold(outputClipHoldBlocks[static_cast<size_t>(channel)], outputClipped);
            uiState.channels[static_cast<size_t>(channel)].outputRms.store(outputRms, std::memory_order_relaxed);
            uiState.channels[static_cast<size_t>(channel)].outputClipped.store(
                outputClipHoldBlocks[static_cast<size_t>(channel)] > 0, std::memory_order_relaxed);
        }
        publishUiState(false);
        return;
    }

    const auto transitionSamples = buffer.getNumSamples();
    auto delayTransitionError = 0.0f;

    for(int channel = 0; channel < safeChannels; ++channel) {
        const auto targetDelay = delayHistory.targetDelaySamples.getUnchecked(channel);
        const auto appliedDelay = delayHistory.appliedDelaySamples.getUnchecked(channel);
        const auto steppedDelay = stepAppliedDelayTowardTarget(appliedDelay, targetDelay, buffer.getNumSamples());
        delayTransitionError = std::max(delayTransitionError, std::abs(targetDelay - steppedDelay));

        buffer.clear(channel, 0, buffer.getNumSamples());
        if(std::abs(steppedDelay - appliedDelay) > 1.0e-3f && transitionSamples > 1) {
            delayLine.fetchInterpolated(
                &buffer, channel, channel, buffer.getNumSamples(), appliedDelay, steppedDelay, transitionSamples);
        } else {
            delayLine.fetch(&buffer, channel, channel, buffer.getNumSamples(), steppedDelay);
        }

        delayHistory.appliedDelaySamples.set(channel, steppedDelay);
    }

    const auto focusState = focusChannel >= 0 ? delayEstimator.getChannelAnalysisState(focusChannel)
                                              : dsp::CrossCorrelator::ChannelAnalysisState {};

    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        if(channel >= safeChannels || channel == referenceChannel || ! isChannelAvailableForAlignment(channel)) {
            phaseAssistStages[static_cast<size_t>(channel)].reset();
            continue;
        }

        const auto analysisState = delayEstimator.getChannelAnalysisState(channel);
        phaseAssistStages[static_cast<size_t>(channel)].processBlock(buffer,
                                                                     referenceChannel,
                                                                     channel,
                                                                     phaseAssistMode,
                                                                     analysisState.signalPresent
                                                                         && analysisState.estimateAccepted);
    }

    auto adaptiveGateCorrelationValid = false;
    const auto adaptiveGateCorrelation =
        focusChannel >= 0
            ? calculateZeroLagCorrelation(buffer, referenceChannel, focusChannel, &adaptiveGateCorrelationValid)
            : 0.0f;
    const auto analysisThresholdDb = analysisThresholdParameter != nullptr
                                         ? analysisThresholdParameter->load(std::memory_order_relaxed)
                                         : defaultAnalysisThresholdDb;
    const auto analysisThreshold = analysisThresholdDbToGain(analysisThresholdDb);
    const auto minimumConfidence =
        minimumConfidenceParameter != nullptr ? minimumConfidenceParameter->load(std::memory_order_relaxed) : 0.10f;
    const auto reverbHeavy =
        focusState.coherence < 0.22f || (adaptiveGateCorrelationValid && std::abs(adaptiveGateCorrelation) < 0.18f);
    dsp::AdaptiveFirFilter::GateState adaptiveGate;
    adaptiveGate.analysisPrimed = delayEstimator.isAnalysisPrimed();
    adaptiveGate.signalPresent = focusState.signalPresent;
    adaptiveGate.levelStable = focusState.rms >= analysisThreshold;
    adaptiveGate.lagLocked = focusState.estimateAccepted && delayTransitionError <= 1.5f;
    adaptiveGate.confidenceStable = focusState.confidence >= std::max(0.25f, minimumConfidence + 0.05f);
    adaptiveGate.correlationStable = adaptiveGateCorrelationValid && std::abs(adaptiveGateCorrelation) >= 0.35f;
    adaptiveGate.coherenceStable = focusState.coherence >= 0.30f;
    adaptiveGate.reverbHeavy = reverbHeavy;

    if(focusChannel >= 0) {
        adaptiveFirFilter.processBlock(buffer,
                                       referenceChannel,
                                       focusChannel,
                                       adaptiveFirStageEnabled,
                                       adaptiveFirMode,
                                       adaptiveFirMix,
                                       adaptiveFirIntensity,
                                       adaptiveGate);
    } else {
        adaptiveFirFilter.reset();
    }

    for(int channel = 0; channel < safeChannels; ++channel) {
        if(isChannelPolarityInverted(channel)) {
            buffer.applyGain(channel, 0, buffer.getNumSamples(), -1.0f);
        }

        const auto postGain = getChannelPostGainLinear(channel);
        if(std::abs(postGain - 1.0f) > 1.0e-4f) {
            buffer.applyGain(channel, 0, buffer.getNumSamples(), postGain);
        }
    }

    for(int channel = 0; channel < safeChannels; ++channel) {
        if(channel == referenceChannel) {
            channelPostCorrelations[static_cast<size_t>(channel)] = 1.0f;
            channelPostCorrelationAvailable[static_cast<size_t>(channel)] = true;
            continue;
        }

        if(! isChannelAvailableForAlignment(channel)) {
            channelPostCorrelations[static_cast<size_t>(channel)] = 0.0f;
            channelPostCorrelationAvailable[static_cast<size_t>(channel)] = false;
            continue;
        }

        auto correlationValid = false;
        channelPostCorrelations[static_cast<size_t>(channel)] =
            calculateZeroLagCorrelation(buffer, referenceChannel, channel, &correlationValid);
        channelPostCorrelationAvailable[static_cast<size_t>(channel)] = correlationValid;
    }

    auto overallMeasuredCorrelation = 0.0f;
    auto overallMeasuredCorrelationAvailable = false;
    auto weightedCorrelationSum = 0.0f;
    auto weightSum = 0.0f;
    auto fallbackCorrelationSum = 0.0f;
    auto fallbackCorrelationCount = 0;
    for(int channel = 0; channel < safeChannels; ++channel) {
        if(channel == referenceChannel || ! channelPostCorrelationAvailable[static_cast<size_t>(channel)]) {
            continue;
        }

        const auto analysisState = delayEstimator.getChannelAnalysisState(channel);
        const auto weight = juce::jlimit(0.0f, 1.0f, analysisState.confidence);
        weightedCorrelationSum += weight * channelPostCorrelations[static_cast<size_t>(channel)];
        weightSum += weight;
        fallbackCorrelationSum += channelPostCorrelations[static_cast<size_t>(channel)];
        ++fallbackCorrelationCount;
    }

    if(weightSum > 1.0e-6f) {
        overallMeasuredCorrelation = weightedCorrelationSum / weightSum;
        overallMeasuredCorrelationAvailable = true;
    } else if(fallbackCorrelationCount > 0) {
        overallMeasuredCorrelation = fallbackCorrelationSum / static_cast<float>(fallbackCorrelationCount);
        overallMeasuredCorrelationAvailable = true;
    }
    postCorrelationValid = overallMeasuredCorrelationAvailable;

    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        uiState.channels[static_cast<size_t>(channel)].postCorrelation.store(
            channelPostCorrelations[static_cast<size_t>(channel)], std::memory_order_relaxed);
        uiState.channels[static_cast<size_t>(channel)].postCorrelationAvailable.store(
            channelPostCorrelationAvailable[static_cast<size_t>(channel)], std::memory_order_relaxed);
    }

    uiState.postCorrelation.store(overallMeasuredCorrelation, std::memory_order_relaxed);
    uiState.postCorrelationAvailable.store(postCorrelationValid, std::memory_order_relaxed);
    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        const auto outputRms = channel < safeChannels ? buffer.getRMSLevel(channel, 0, buffer.getNumSamples()) : 0.0f;
        const auto outputPeak = channel < safeChannels ? buffer.getMagnitude(channel, 0, buffer.getNumSamples()) : 0.0f;
        const auto outputClipped = channel < safeChannels && outputPeak >= clipDetectionThreshold;
        updateClipIndicatorHold(outputClipHoldBlocks[static_cast<size_t>(channel)], outputClipped);
        uiState.channels[static_cast<size_t>(channel)].outputRms.store(outputRms, std::memory_order_relaxed);
        uiState.channels[static_cast<size_t>(channel)].outputClipped.store(
            outputClipHoldBlocks[static_cast<size_t>(channel)] > 0, std::memory_order_relaxed);
    }
    publishUiState(true);
}

auto AudioPluginAudioProcessor::hasEditor() const -> bool
{
    return true;
}

auto AudioPluginAudioProcessor::createEditor() -> juce::AudioProcessorEditor*
{
    return new didi_compensate::AudioPluginAudioProcessorEditor(*this);
}

void AudioPluginAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    juce::MemoryOutputStream outputStream {destData, true};
    JsonSerializer::AdditionalState additionalState {};
    getPersistentChannelState(additionalState.channelNames, additionalState.channelAlignmentEnabled);
    additionalState.appearanceMode = getAppearanceMode();
    additionalState.hasAppearanceMode = true;
    JsonSerializer::serialize(parameterState, additionalState, outputStream);
}

void AudioPluginAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    juce::MemoryInputStream jsonInput {data, static_cast<size_t>(sizeInBytes), false};
    JsonSerializer::AdditionalState additionalState {};
    const auto jsonResult = JsonSerializer::deserialize(jsonInput, parameterState, additionalState);
    if(jsonResult.failed()) {
        if(auto xmlState = getXmlFromBinary(data, sizeInBytes)) {
            if(xmlState->hasTagName(parameterState.state.getType())) {
                auto restoredState = juce::ValueTree::fromXml(*xmlState);
                migrateLegacyXmlAnalysisThreshold(restoredState);
                migrateLegacyXmlAdaptiveFirMode(restoredState);
                parameterState.replaceState(restoredState);
                analysisPipelineDirty.store(true, std::memory_order_relaxed);
                return;
            }
        }

        DBG("State restore failed: " + jsonResult.getErrorMessage());
        return;
    }

    applyPersistentChannelState(additionalState.channelNames, additionalState.channelAlignmentEnabled);
    if(additionalState.hasAppearanceMode) {
        setAppearanceMode(additionalState.appearanceMode);
    }
    analysisPipelineDirty.store(true, std::memory_order_relaxed);
    trackingRefreshRequested.store(true, std::memory_order_relaxed);
}

auto AudioPluginAudioProcessor::getValueTreeState() noexcept -> juce::AudioProcessorValueTreeState&
{
    return parameterState;
}

auto AudioPluginAudioProcessor::getUiState() const noexcept -> const AudioPluginAudioProcessor::UiState&
{
    return uiState;
}

auto AudioPluginAudioProcessor::getDefaultChannelName(int channel) -> juce::String
{
    return "Channel " + juce::String(channel + 1);
}

auto AudioPluginAudioProcessor::getChannelDisplayName(int channel) const -> juce::String
{
    if(channel < 0 || channel >= maximumSupportedChannelCount) {
        return {};
    }

    const auto& name = channelDisplayNames[static_cast<size_t>(channel)];
    return name.isNotEmpty() ? name : getDefaultChannelName(channel);
}

auto AudioPluginAudioProcessor::getAppearanceMode() const noexcept -> AppearanceMode
{
    return sanitizeAppearanceMode(appearanceModeState.load(std::memory_order_relaxed));
}

void AudioPluginAudioProcessor::setAppearanceMode(AppearanceMode mode) noexcept
{
    appearanceModeState.store(static_cast<int>(sanitizeAppearanceMode(static_cast<int>(mode))),
                              std::memory_order_relaxed);
    updateHostDisplay();
}

void AudioPluginAudioProcessor::setChannelDisplayName(int channel, const juce::String& name)
{
    if(channel < 0 || channel >= maximumSupportedChannelCount) {
        return;
    }

    const auto trimmedName = name.trim();
    channelDisplayNames[static_cast<size_t>(channel)] =
        trimmedName.isNotEmpty() ? trimmedName : getDefaultChannelName(channel);
    updateHostDisplay();
}

auto AudioPluginAudioProcessor::isChannelAlignmentEnabled(int channel) const noexcept -> bool
{
    if(channel < 0 || channel >= maximumSupportedChannelCount) {
        return false;
    }

    return channelAlignmentEnabledStates[static_cast<size_t>(channel)].load(std::memory_order_relaxed);
}

void AudioPluginAudioProcessor::setChannelAlignmentEnabled(int channel, bool enabled) noexcept
{
    if(channel < 0 || channel >= maximumSupportedChannelCount) {
        return;
    }

    channelAlignmentEnabledStates[static_cast<size_t>(channel)].store(enabled, std::memory_order_relaxed);
    analysisPipelineDirty.store(true, std::memory_order_relaxed);
    trackingRefreshRequested.store(true, std::memory_order_relaxed);
    updateHostDisplay();
}

void AudioPluginAudioProcessor::getPersistentChannelState(
    std::array<juce::String, maximumSupportedChannelCount>& channelNamesOut,
    std::array<bool, maximumSupportedChannelCount>& channelAlignmentEnabledOut) const
{
    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        channelNamesOut[static_cast<size_t>(channel)] = getChannelDisplayName(channel);
        channelAlignmentEnabledOut[static_cast<size_t>(channel)] = isChannelAlignmentEnabled(channel);
    }
}

void AudioPluginAudioProcessor::applyPersistentChannelState(
    const std::array<juce::String, maximumSupportedChannelCount>& channelNamesIn,
    const std::array<bool, maximumSupportedChannelCount>& channelAlignmentEnabledIn) noexcept
{
    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        channelDisplayNames[static_cast<size_t>(channel)] =
            channelNamesIn[static_cast<size_t>(channel)].trim().isNotEmpty()
                ? channelNamesIn[static_cast<size_t>(channel)].trim()
                : getDefaultChannelName(channel);
        channelAlignmentEnabledStates[static_cast<size_t>(channel)].store(
            channelAlignmentEnabledIn[static_cast<size_t>(channel)], std::memory_order_relaxed);
    }
}

void AudioPluginAudioProcessor::resetToDefaultState()
{
    for(auto* parameter : getParameters()) {
        if(parameter != nullptr) {
            parameter->setValueNotifyingHost(parameter->getDefaultValue());
        }
    }

    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        channelDisplayNames[static_cast<size_t>(channel)] = getDefaultChannelName(channel);
        channelAlignmentEnabledStates[static_cast<size_t>(channel)].store(true, std::memory_order_relaxed);
    }

    setAppearanceMode(AppearanceMode::dark);

    delayEstimator.clear();
    delayEstimator.invalidateTracking();

    for(auto& phaseAssistStage : phaseAssistStages) {
        phaseAssistStage.reset();
    }

    adaptiveFirFilter.reset();

    const auto activeDelayChannels = std::min(inputChannelCount, delayHistory.appliedDelaySamples.size());
    for(int channel = 0; channel < activeDelayChannels; ++channel) {
        delayHistory.targetDelaySamples.set(channel, 0.0f);
        delayHistory.appliedDelaySamples.set(channel, 0.0f);
    }

    trackingRefreshRequested.store(true, std::memory_order_relaxed);
    analysisPipelineDirty.store(true, std::memory_order_relaxed);
    publishUiState(compensationEnabledParameter == nullptr
                   || compensationEnabledParameter->load(std::memory_order_relaxed) >= 0.5f);
    updateHostDisplay();
}

void AudioPluginAudioProcessor::configureAnalysisPipeline(double sampleRate,
                                                          int samplesPerBlock,
                                                          int channelCount,
                                                          bool forceRebuild)
{
    auto newExpectedBlockSize = samplesPerBlock > 0 ? samplesPerBlock : getBlockSize();
    if(newExpectedBlockSize <= 0) {
        newExpectedBlockSize = 512;
    }

    const auto requestedWindowSize = getSelectedAnalysisWindowSamples();
    const auto blockCount = std::max(1,
                                     static_cast<int>(core::ceilDiv(static_cast<uint32_t>(requestedWindowSize),
                                                                    static_cast<uint32_t>(newExpectedBlockSize))));
    const auto newAnalysisWindowSize = blockCount * newExpectedBlockSize;
    const auto newMaxDelaySamples = std::max(1, newAnalysisWindowSize / 2);
    const auto newInputChannelCount = std::max(0, channelCount);

    if(! forceRebuild && expectedBlockSize == newExpectedBlockSize && analysisWindowSize == newAnalysisWindowSize
       && maxDelaySamples == newMaxDelaySamples && inputChannelCount == newInputChannelCount) {
        return;
    }

    expectedBlockSize = newExpectedBlockSize;
    analysisWindowSize = newAnalysisWindowSize;
    maxDelaySamples = newMaxDelaySamples;
    inputChannelCount = newInputChannelCount;

    delayEstimator.initialize(sampleRate);
    delayEstimator.setDelayHistory(&delayHistory, maxDelaySamples);
    delayEstimator.setAnalysisSize(expectedBlockSize, analysisWindowSize, inputChannelCount);
    delayEstimator.setParameters(referenceChannelParameter, analysisThresholdParameter, minimumConfidenceParameter);
    delayEstimator.clear();

    for(int channel = 0; channel < inputChannelCount; ++channel) {
        if(isChannelAvailableForAlignment(channel)) {
            delayEstimator.enableAnalysisForChannel(channel);
        } else {
            delayEstimator.disableAnalysisForChannel(channel);
        }
    }

    delayHistory.resize(inputChannelCount);

    const auto block = static_cast<uint32_t>(expectedBlockSize);
    const auto maxDelay = static_cast<uint32_t>(maxDelaySamples);
    const auto interpTail = static_cast<uint32_t>(interpolationSamples);
    const auto guard = block;

    const auto need = maxDelay + block + guard + interpTail;
    auto ringBufferSize = core::nextPowerOfTwo(need);
    if(core::isPow2(block)) {
        ringBufferSize = core::chooseRingSize_pow2Blocks(need, block);
    }
    ringBufferSize = core::nextPowerOfTwo(ringBufferSize);

    delayLine.allocate(inputChannelCount, ringBufferSize);
}

auto AudioPluginAudioProcessor::getSelectedAnalysisWindowSamples() const noexcept -> int
{
    const auto optionIndex = analysisWindowParameter != nullptr
                                 ? static_cast<int>(analysisWindowParameter->load(std::memory_order_relaxed))
                                 : defaultAnalysisWindowIndex;
    return getAnalysisWindowFromIndex(optionIndex);
}

auto AudioPluginAudioProcessor::getSelectedReferenceChannel() const noexcept -> int
{
    const auto selectedChannel = clampChannelSelection(referenceChannelParameter, inputChannelCount, 0);
    if(isChannelAvailableForAlignment(selectedChannel)) {
        return selectedChannel;
    }

    for(int channel = 0; channel < inputChannelCount; ++channel) {
        if(isChannelAvailableForAlignment(channel)) {
            return channel;
        }
    }

    return selectedChannel;
}

auto AudioPluginAudioProcessor::getSelectedFocusChannel(int referenceChannel) const noexcept -> int
{
    auto fallbackChannel = -1;
    for(int channel = 0; channel < inputChannelCount; ++channel) {
        if(channel != referenceChannel && isChannelAvailableForAlignment(channel)) {
            fallbackChannel = channel;
            break;
        }
    }
    if(fallbackChannel < 0) {
        return -1;
    }

    if(inputChannelCount <= 2) {
        return fallbackChannel;
    }

    auto bestChannel = fallbackChannel;
    auto bestScore = std::numeric_limits<float>::lowest();

    for(int channel = 0; channel < inputChannelCount; ++channel) {
        if(channel == referenceChannel || ! isChannelAvailableForAlignment(channel)) {
            continue;
        }

        const auto analysisState = delayEstimator.getChannelAnalysisState(channel);
        auto score = 0.0f;
        score += analysisState.analysisEnabled ? 0.25f : 0.0f;
        score += analysisState.signalPresent ? 0.75f : 0.0f;
        score += analysisState.estimateAccepted ? 2.0f : 0.0f;
        score += analysisState.confidence * 2.0f;
        score += analysisState.coherence;
        score += juce::jlimit(0.0f, 1.0f, analysisState.rms / 0.10f);
        score += 0.25f * std::abs(analysisState.trackedLagSamples);

        if(score > bestScore) {
            bestScore = score;
            bestChannel = channel;
        }
    }

    return bestChannel;
}

auto AudioPluginAudioProcessor::isChannelPolarityInverted(int channel) const noexcept -> bool
{
    if(channel < 0 || channel >= maximumSupportedChannelCount) {
        return false;
    }

    return invertChannelPolarityParameters[static_cast<size_t>(channel)] != nullptr
           && invertChannelPolarityParameters[static_cast<size_t>(channel)]->load(std::memory_order_relaxed) >= 0.5f;
}

auto AudioPluginAudioProcessor::getChannelPostGainLinear(int channel) const noexcept -> float
{
    if(channel < 0 || channel >= maximumSupportedChannelCount) {
        return 1.0f;
    }

    const auto* parameter = channelPostGainParameters[static_cast<size_t>(channel)];
    const auto gainDb = parameter != nullptr ? parameter->load(std::memory_order_relaxed) : 0.0f;
    return juce::Decibels::decibelsToGain(gainDb);
}

auto AudioPluginAudioProcessor::isChannelAvailableForAlignment(int channel) const noexcept -> bool
{
    return channel >= 0 && channel < inputChannelCount && isChannelAlignmentEnabled(channel);
}

void AudioPluginAudioProcessor::resetUiState() noexcept
{
    uiState.sampleRateHz.store(44100.0f, std::memory_order_relaxed);
    uiState.analysisThreshold.store(defaultAnalysisThresholdDb, std::memory_order_relaxed);
    uiState.minimumConfidence.store(0.10f, std::memory_order_relaxed);
    uiState.alignmentErrorSamples.store(0.0f, std::memory_order_relaxed);
    uiState.maximumAppliedDelaySamples.store(0.0f, std::memory_order_relaxed);
    uiState.postCorrelation.store(0.0f, std::memory_order_relaxed);
    uiState.inputChannelCount.store(0, std::memory_order_relaxed);
    uiState.referenceChannel.store(0, std::memory_order_relaxed);
    uiState.analysisWindowSamples.store(0, std::memory_order_relaxed);
    uiState.maxDelaySamples.store(maxDelaySamples, std::memory_order_relaxed);
    uiState.compensationEnabled.store(true, std::memory_order_relaxed);
    uiState.phaseAssistModeIndex.store(defaultPhaseAssistModeIndex, std::memory_order_relaxed);
    uiState.phaseAssistActive.store(false, std::memory_order_relaxed);
    uiState.phaseAssistActiveCount.store(0, std::memory_order_relaxed);
    uiState.phaseAssistAverageStrength.store(0.0f, std::memory_order_relaxed);
    uiState.phaseAssistAverageImprovement.store(0.0f, std::memory_order_relaxed);
    uiState.phaseAssistAverageBeforeCorrelation.store(0.0f, std::memory_order_relaxed);
    uiState.phaseAssistAverageAfterCorrelation.store(0.0f, std::memory_order_relaxed);
    uiState.adaptiveFirEnabled.store(false, std::memory_order_relaxed);
    uiState.adaptiveFirModeIndex.store(defaultAdaptiveFirModeIndex, std::memory_order_relaxed);
    uiState.adaptiveFirMix.store(0.35f, std::memory_order_relaxed);
    uiState.adaptiveFirLearning.store(false, std::memory_order_relaxed);
    uiState.adaptiveFirGateOpen.store(false, std::memory_order_relaxed);
    uiState.adaptiveFirActive.store(false, std::memory_order_relaxed);
    uiState.adaptiveFirLearningProgress.store(0.0f, std::memory_order_relaxed);
    uiState.adaptiveFirSettledProgress.store(0.0f, std::memory_order_relaxed);
    uiState.adaptiveFirBeforeCorrelation.store(0.0f, std::memory_order_relaxed);
    uiState.adaptiveFirAfterCorrelation.store(0.0f, std::memory_order_relaxed);
    uiState.analysisPrimed.store(false, std::memory_order_relaxed);
    uiState.postCorrelationAvailable.store(false, std::memory_order_relaxed);
    uiState.licenseEnforcementEnabled.store(false, std::memory_order_relaxed);
    uiState.licenseAllowsProcessing.store(true, std::memory_order_relaxed);
    uiState.licenseState.store(static_cast<int>(licensing::LicenseState::unavailable), std::memory_order_relaxed);

    for(auto& channelState : uiState.channels) {
        channelState.trackedLagSamples.store(0.0f, std::memory_order_relaxed);
        channelState.confidence.store(0.0f, std::memory_order_relaxed);
        channelState.inputRms.store(0.0f, std::memory_order_relaxed);
        channelState.outputRms.store(0.0f, std::memory_order_relaxed);
        channelState.targetDelaySamples.store(0.0f, std::memory_order_relaxed);
        channelState.appliedDelaySamples.store(0.0f, std::memory_order_relaxed);
        channelState.postCorrelation.store(0.0f, std::memory_order_relaxed);
        channelState.coherence.store(0.0f, std::memory_order_relaxed);
        channelState.polarityCorrelation.store(0.0f, std::memory_order_relaxed);
        channelState.signalPresent.store(false, std::memory_order_relaxed);
        channelState.analysisEnabled.store(false, std::memory_order_relaxed);
        channelState.estimateAccepted.store(false, std::memory_order_relaxed);
        channelState.postCorrelationAvailable.store(false, std::memory_order_relaxed);
        channelState.inputClipped.store(false, std::memory_order_relaxed);
        channelState.outputClipped.store(false, std::memory_order_relaxed);
        channelState.polarityInvertEnabled.store(false, std::memory_order_relaxed);
        channelState.channelAlignmentEnabled.store(true, std::memory_order_relaxed);
        channelState.potentialPolarityInversion.store(false, std::memory_order_relaxed);
        channelState.phaseAssistActive.store(false, std::memory_order_relaxed);
    }
}

void AudioPluginAudioProcessor::publishUiState(bool compensationEnabled) noexcept
{
    const auto sampleRate = getSampleRate() > 0.0 ? static_cast<float>(getSampleRate()) : 44100.0f;
    const auto referenceChannel = getSelectedReferenceChannel();
    const auto currentLicenseSnapshot = getLicenseSnapshot();

    uiState.sampleRateHz.store(sampleRate, std::memory_order_relaxed);
    uiState.analysisThreshold.store(analysisThresholdParameter != nullptr
                                        ? analysisThresholdParameter->load(std::memory_order_relaxed)
                                        : defaultAnalysisThresholdDb,
                                    std::memory_order_relaxed);
    uiState.minimumConfidence.store(
        minimumConfidenceParameter != nullptr ? minimumConfidenceParameter->load(std::memory_order_relaxed) : 0.10f,
        std::memory_order_relaxed);
    uiState.alignmentErrorSamples.store(0.0f, std::memory_order_relaxed);
    uiState.maximumAppliedDelaySamples.store(0.0f, std::memory_order_relaxed);
    uiState.inputChannelCount.store(inputChannelCount, std::memory_order_relaxed);
    uiState.referenceChannel.store(referenceChannel, std::memory_order_relaxed);
    uiState.analysisWindowSamples.store(analysisWindowSize, std::memory_order_relaxed);
    uiState.maxDelaySamples.store(maxDelaySamples, std::memory_order_relaxed);
    uiState.compensationEnabled.store(compensationEnabled, std::memory_order_relaxed);
    uiState.phaseAssistModeIndex.store(
        phaseAssistModeParameter != nullptr
            ? juce::jlimit(0, 2, static_cast<int>(phaseAssistModeParameter->load(std::memory_order_relaxed)))
            : defaultPhaseAssistModeIndex,
        std::memory_order_relaxed);
    const auto adaptiveFirModeIndex =
        adaptiveFirModeParameter != nullptr
            ? juce::jlimit(0, 2, static_cast<int>(adaptiveFirModeParameter->load(std::memory_order_relaxed)))
            : defaultAdaptiveFirModeIndex;
    uiState.adaptiveFirEnabled.store(adaptiveFirModeIndex != 0, std::memory_order_relaxed);
    uiState.adaptiveFirModeIndex.store(adaptiveFirModeIndex, std::memory_order_relaxed);
    uiState.adaptiveFirMix.store(
        adaptiveFirMixParameter != nullptr ? adaptiveFirMixParameter->load(std::memory_order_relaxed) : 0.35f,
        std::memory_order_relaxed);
    uiState.adaptiveFirLearning.store(compensationEnabled && adaptiveFirFilter.isLearning(), std::memory_order_relaxed);
    uiState.adaptiveFirGateOpen.store(compensationEnabled && adaptiveFirFilter.isGateOpen(), std::memory_order_relaxed);
    uiState.adaptiveFirActive.store(compensationEnabled && adaptiveFirFilter.isActive(), std::memory_order_relaxed);
    uiState.adaptiveFirLearningProgress.store(compensationEnabled ? adaptiveFirFilter.getLearningProgress() : 0.0f,
                                              std::memory_order_relaxed);
    uiState.adaptiveFirSettledProgress.store(compensationEnabled ? adaptiveFirFilter.getSettledProgress() : 0.0f,
                                             std::memory_order_relaxed);
    uiState.adaptiveFirBeforeCorrelation.store(compensationEnabled ? adaptiveFirFilter.getBeforeCorrelation() : 0.0f,
                                               std::memory_order_relaxed);
    uiState.adaptiveFirAfterCorrelation.store(compensationEnabled ? adaptiveFirFilter.getAfterCorrelation() : 0.0f,
                                              std::memory_order_relaxed);
    uiState.analysisPrimed.store(delayEstimator.isAnalysisPrimed(), std::memory_order_relaxed);
    uiState.licenseEnforcementEnabled.store(currentLicenseSnapshot.enforcementEnabled, std::memory_order_relaxed);
    uiState.licenseAllowsProcessing.store(currentLicenseSnapshot.allowsProcessing, std::memory_order_relaxed);
    uiState.licenseState.store(static_cast<int>(currentLicenseSnapshot.state), std::memory_order_relaxed);

    float minimumArrival = std::numeric_limits<float>::max();
    float maximumArrival = std::numeric_limits<float>::lowest();
    float maximumAppliedDelay = 0.0f;
    auto hasArrival = false;
    auto anyPhaseAssistActive = false;
    auto measuredAlignmentChannelCount = 0;
    auto phaseAssistActiveCount = 0;
    auto phaseAssistStrengthSum = 0.0f;
    auto phaseAssistImprovementSum = 0.0f;
    auto phaseAssistBeforeCorrelationSum = 0.0f;
    auto phaseAssistAfterCorrelationSum = 0.0f;

    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        auto& channelState = uiState.channels[static_cast<size_t>(channel)];

        if(channel < inputChannelCount) {
            const auto analysisState = delayEstimator.getChannelAnalysisState(channel);
            const auto targetDelay = channel < delayHistory.targetDelaySamples.size()
                                         ? delayHistory.targetDelaySamples.getUnchecked(channel)
                                         : 0;
            const auto appliedDelay = compensationEnabled && channel < delayHistory.appliedDelaySamples.size()
                                          ? delayHistory.appliedDelaySamples.getUnchecked(channel)
                                          : 0;

            channelState.trackedLagSamples.store(analysisState.trackedLagSamples, std::memory_order_relaxed);
            channelState.confidence.store(analysisState.confidence, std::memory_order_relaxed);
            channelState.coherence.store(analysisState.coherence, std::memory_order_relaxed);
            channelState.polarityCorrelation.store(analysisState.polarityCorrelation, std::memory_order_relaxed);
            channelState.targetDelaySamples.store(targetDelay, std::memory_order_relaxed);
            channelState.appliedDelaySamples.store(appliedDelay, std::memory_order_relaxed);
            channelState.signalPresent.store(analysisState.signalPresent, std::memory_order_relaxed);
            channelState.analysisEnabled.store(analysisState.analysisEnabled, std::memory_order_relaxed);
            channelState.estimateAccepted.store(analysisState.estimateAccepted, std::memory_order_relaxed);
            channelState.polarityInvertEnabled.store(isChannelPolarityInverted(channel), std::memory_order_relaxed);
            channelState.channelAlignmentEnabled.store(isChannelAvailableForAlignment(channel),
                                                       std::memory_order_relaxed);
            channelState.potentialPolarityInversion.store(analysisState.potentialPolarityInversion,
                                                          std::memory_order_relaxed);
            const auto phaseAssistActive = compensationEnabled && channel != referenceChannel
                                           && phaseAssistStages[static_cast<size_t>(channel)].isActive();
            channelState.phaseAssistActive.store(phaseAssistActive, std::memory_order_relaxed);

            const auto arrival = analysisState.trackedLagSamples + appliedDelay;
            minimumArrival = std::min(minimumArrival, arrival);
            maximumArrival = std::max(maximumArrival, arrival);
            maximumAppliedDelay = std::max(maximumAppliedDelay, appliedDelay);
            hasArrival = true;
            anyPhaseAssistActive = anyPhaseAssistActive || phaseAssistActive;

            if(channel != referenceChannel && isChannelAvailableForAlignment(channel)) {
                ++measuredAlignmentChannelCount;
                phaseAssistActiveCount += phaseAssistActive ? 1 : 0;
                phaseAssistStrengthSum += phaseAssistStages[static_cast<size_t>(channel)].getStrength();
                phaseAssistImprovementSum += phaseAssistStages[static_cast<size_t>(channel)].getImprovement();
                phaseAssistBeforeCorrelationSum +=
                    phaseAssistStages[static_cast<size_t>(channel)].getBeforeCorrelation();
                phaseAssistAfterCorrelationSum += phaseAssistStages[static_cast<size_t>(channel)].getAfterCorrelation();
            }
        } else {
            channelState.trackedLagSamples.store(0.0f, std::memory_order_relaxed);
            channelState.confidence.store(0.0f, std::memory_order_relaxed);
            channelState.inputRms.store(0.0f, std::memory_order_relaxed);
            channelState.outputRms.store(0.0f, std::memory_order_relaxed);
            channelState.coherence.store(0.0f, std::memory_order_relaxed);
            channelState.polarityCorrelation.store(0.0f, std::memory_order_relaxed);
            channelState.targetDelaySamples.store(0.0f, std::memory_order_relaxed);
            channelState.appliedDelaySamples.store(0.0f, std::memory_order_relaxed);
            channelState.signalPresent.store(false, std::memory_order_relaxed);
            channelState.analysisEnabled.store(false, std::memory_order_relaxed);
            channelState.estimateAccepted.store(false, std::memory_order_relaxed);
            channelState.postCorrelation.store(0.0f, std::memory_order_relaxed);
            channelState.postCorrelationAvailable.store(false, std::memory_order_relaxed);
            channelState.inputClipped.store(false, std::memory_order_relaxed);
            channelState.outputClipped.store(false, std::memory_order_relaxed);
            channelState.polarityInvertEnabled.store(false, std::memory_order_relaxed);
            channelState.channelAlignmentEnabled.store(false, std::memory_order_relaxed);
            channelState.potentialPolarityInversion.store(false, std::memory_order_relaxed);
            channelState.phaseAssistActive.store(false, std::memory_order_relaxed);
        }
    }

    if(hasArrival) {
        uiState.alignmentErrorSamples.store(maximumArrival - minimumArrival, std::memory_order_relaxed);
    }
    uiState.maximumAppliedDelaySamples.store(maximumAppliedDelay, std::memory_order_relaxed);
    uiState.phaseAssistActive.store(anyPhaseAssistActive, std::memory_order_relaxed);
    uiState.phaseAssistActiveCount.store(phaseAssistActiveCount, std::memory_order_relaxed);
    uiState.phaseAssistAverageStrength.store(
        measuredAlignmentChannelCount > 0 ? phaseAssistStrengthSum / static_cast<float>(measuredAlignmentChannelCount)
                                          : 0.0f,
        std::memory_order_relaxed);
    uiState.phaseAssistAverageImprovement.store(measuredAlignmentChannelCount > 0
                                                    ? phaseAssistImprovementSum
                                                          / static_cast<float>(measuredAlignmentChannelCount)
                                                    : 0.0f,
                                                std::memory_order_relaxed);
    uiState.phaseAssistAverageBeforeCorrelation.store(measuredAlignmentChannelCount > 0
                                                          ? phaseAssistBeforeCorrelationSum
                                                                / static_cast<float>(measuredAlignmentChannelCount)
                                                          : 0.0f,
                                                      std::memory_order_relaxed);
    uiState.phaseAssistAverageAfterCorrelation.store(measuredAlignmentChannelCount > 0
                                                         ? phaseAssistAfterCorrelationSum
                                                               / static_cast<float>(measuredAlignmentChannelCount)
                                                         : 0.0f,
                                                     std::memory_order_relaxed);
}

void AudioPluginAudioProcessor::parameterChanged(const juce::String& parameterID, float newValue)
{
    juce::ignoreUnused(newValue);

    if(parameterID == "analysisWindowSize") {
        analysisPipelineDirty.store(true, std::memory_order_relaxed);
        return;
    }

    if(parameterID == "analysisThreshold" || parameterID == "minimumConfidence") {
        trackingRefreshRequested.store(true, std::memory_order_relaxed);
    }
}

auto AudioPluginAudioProcessor::createParameterLayout() -> juce::AudioProcessorValueTreeState::ParameterLayout
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(
        std::make_unique<juce::AudioParameterBool>(juce::ParameterID {"compensationEnabled", 1}, "Compensation", true));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID {"referenceChannel", 2}, "Reference Channel", createChannelChoices(), 0));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID {"analysisThreshold", 3},
        "Signal Threshold",
        juce::NormalisableRange<float>(minimumAnalysisThresholdDb, 0.0f, 0.5f),
        defaultAnalysisThresholdDb,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction(formatThresholdText)
            .withValueFromStringFunction(parseThresholdText)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID {"minimumConfidence", 4},
                                                                 "Confidence Floor",
                                                                 juce::NormalisableRange<float>(0.0f, 0.95f, 0.01f),
                                                                 0.10f,
                                                                 juce::AudioParameterFloatAttributes()
                                                                     .withStringFromValueFunction(formatPercentText)
                                                                     .withValueFromStringFunction(parsePercentText)));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID {"analysisWindowSize", 5},
                                                                  "Analysis Window",
                                                                  createAnalysisWindowChoices(),
                                                                  defaultAnalysisWindowIndex));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID {"framesPerSecond", 6}, "Frames Per Second", createFramesPerSecondChoices(), 1));
    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID {getInvertChannelPolarityParameterId(channel), 14 + channel},
            "Invert Channel " + juce::String(channel + 1) + " Polarity",
            false));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID {getChannelPostGainParameterId(channel), 30 + channel},
            "Channel " + juce::String(channel + 1) + " Post Gain",
            juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f),
            0.0f));
    }
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID {"phaseAssistMode", 9},
                                                                  "Phase Assist",
                                                                  createPhaseAssistChoices(),
                                                                  defaultPhaseAssistModeIndex));
    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID {"adaptiveFirEnabled", 10}, "Adaptive FIR Enabled", false));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID {"adaptiveFirMode", 11},
                                                                  "Adaptive FIR Mode",
                                                                  createAdaptiveFirModeChoices(),
                                                                  defaultAdaptiveFirModeIndex));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID {"adaptiveFirTapCount", 18},
                                                                  "Adaptive FIR Taps",
                                                                  createAdaptiveFirTapChoices(),
                                                                  defaultAdaptiveFirTapCountIndex));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID {"adaptiveFirMix", 12},
                                                                 "Adaptive FIR Mix",
                                                                 juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
                                                                 0.35f,
                                                                 juce::AudioParameterFloatAttributes()
                                                                     .withStringFromValueFunction(formatPercentText)
                                                                     .withValueFromStringFunction(parsePercentText)));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID {"adaptiveFirIntensity", 13},
                                                                 "Adaptive FIR Strength",
                                                                 juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
                                                                 0.35f,
                                                                 juce::AudioParameterFloatAttributes()
                                                                     .withStringFromValueFunction(formatPercentText)
                                                                     .withValueFromStringFunction(parsePercentText)));

    return {params.begin(), params.end()};
}
} // namespace didi_compensate

auto JUCE_CALLTYPE createPluginFilter() -> juce::AudioProcessor*
{
    return new didi_compensate::AudioPluginAudioProcessor();
}
