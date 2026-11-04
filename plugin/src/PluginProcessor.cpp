#include "DidiCompensator/JsonSerializer.h"
#include "DidiCompensator/ParameterIds.h"
#include "DidiCompensator/PluginProcessor.h"
#include "DidiCompensator/PluginEditor.h"
#include "DidiCompensator/core/Utils.h"
#include "DidiCompensator/core/ControlTransaction.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <thread>

namespace didi_compensator {
namespace {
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

    auto legacyAnalysisThresholdGainToDb(float legacyGain) noexcept -> float
    {
        const auto minimumGain = juce::Decibels::decibelsToGain(processing::minimumAnalysisThresholdDb);
        const auto clampedGain = std::max(minimumGain, legacyGain);
        return processing::clampAnalysisThresholdDb(
            juce::Decibels::gainToDecibels(clampedGain, processing::minimumAnalysisThresholdDb));
    }

    auto formatThresholdText(float value, int) noexcept -> juce::String
    {
        return juce::String(processing::clampAnalysisThresholdDb(value), 1) + " dBFS";
    }

    auto parseThresholdText(const juce::String& text) noexcept -> float
    {
        return processing::clampAnalysisThresholdDb(
            text.upToFirstOccurrenceOf("dBFS", false, false).trim().getFloatValue());
    }

    auto formatPercentText(float value, int) noexcept -> juce::String
    {
        return juce::String(juce::jlimit(0.0f, 1.0f, value) * 100.0f, 0) + "%";
    }

    auto parsePercentText(const juce::String& text) noexcept -> float
    {
        return juce::jlimit(0.0f, 1.0f, text.upToFirstOccurrenceOf("%", false, false).trim().getFloatValue() / 100.0f);
    }

    auto createAnalysisWindowChoices() -> juce::StringArray
    {
        juce::StringArray labels;
        for(const auto windowSize : processing::analysisWindowOptions) {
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
        for(const auto tapCount : processing::adaptiveFirTapOptions) {
            labels.add(juce::String(tapCount) + " taps");
        }

        return labels;
    }

    auto migrateLegacyAdaptiveFirModeIndex(bool legacyEnabled, int legacyModeIndex) noexcept -> int
    {
        if(! legacyEnabled) {
            return 0;
        }

        return legacyModeIndex <= 0 ? 1 : 2;
    }

    void migrateLegacyXmlAnalysisThreshold(juce::ValueTree& state)
    {
        for(auto child : state) {
            if(child["id"].toString() != parameter_ids::analysisThreshold) {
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
            if(parameterId == parameter_ids::adaptiveFirEnabled) {
                adaptiveFirEnabled = static_cast<float>(double(child.getProperty("value"))) >= 0.5f;
            } else if(parameterId == parameter_ids::adaptiveFirMode) {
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

AudioPluginAudioProcessor::AudioPluginAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameterState(*this, nullptr, "Parameters", createParameterLayout()),
      compensationEnabledParameter(parameterState.getRawParameterValue(parameter_ids::compensationEnabled)),
      referenceChannelParameter(parameterState.getRawParameterValue(parameter_ids::referenceChannel)),
      analysisThresholdParameter(parameterState.getRawParameterValue(parameter_ids::analysisThreshold)),
      minimumConfidenceParameter(parameterState.getRawParameterValue(parameter_ids::minimumConfidence)),
      analysisWindowParameter(parameterState.getRawParameterValue(parameter_ids::analysisWindowSize)),
      lookaheadParameter(parameterState.getRawParameterValue(parameter_ids::lookahead)),
      trackingResponseParameter(parameterState.getRawParameterValue(parameter_ids::trackingResponse)),
      framesPerSecondParameter(parameterState.getRawParameterValue(parameter_ids::framesPerSecond)),
      phaseAssistModeParameter(parameterState.getRawParameterValue(parameter_ids::phaseAssistMode)),
      adaptiveFirEnabledParameter(parameterState.getRawParameterValue(parameter_ids::adaptiveFirEnabled)),
      adaptiveFirModeParameter(parameterState.getRawParameterValue(parameter_ids::adaptiveFirMode)),
      adaptiveFirTapCountParameter(parameterState.getRawParameterValue(parameter_ids::adaptiveFirTapCount)),
      adaptiveFirMixParameter(parameterState.getRawParameterValue(parameter_ids::adaptiveFirMix)),
      adaptiveFirIntensityParameter(parameterState.getRawParameterValue(parameter_ids::adaptiveFirIntensity))
{
    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        channelAlignmentEnabledStates[static_cast<size_t>(channel)].store(true, std::memory_order_relaxed);
        channelDisplayNames[static_cast<size_t>(channel)] = getDefaultChannelName(channel);
    }

    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        invertChannelPolarityParameters[static_cast<size_t>(channel)] =
            parameterState.getRawParameterValue(parameter_ids::invertChannelPolarity(channel));
        channelPostGainParameters[static_cast<size_t>(channel)] =
            parameterState.getRawParameterValue(parameter_ids::channelPostGain(channel));
    }
    startTimerHz(20);
}

AudioPluginAudioProcessor::~AudioPluginAudioProcessor()
{
    stopTimer();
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
    UiState state;
    (void) publishedTelemetry.tryRead(state);
    return 0.2 + processing::lookaheadMilliseconds.back() / 1000.0
           + (processing::analysisWindowOptions.back() / 2.0 + dsp::AdaptiveFirFilter::maximumTapCount)
                 / std::max(8000.0f, state.sampleRateHz);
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
    captureSettings();
    engine.prepare(sampleRate, samplesPerBlock, getTotalNumInputChannels(), blockSettings);
    publishRuntime();
    setLatencySamples(latencyToReport.load());
}

void AudioPluginAudioProcessor::releaseResources()
{
    engine.releaseResources();
    publishRuntime();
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

void AudioPluginAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ignoreUnused(midi);
    captureSettings();
    engine.process(buffer, blockSettings, blockCalibrationRequest);
    publishRuntime();
}
void AudioPluginAudioProcessor::publishRuntime() noexcept
{
    latencyToReport.store(engine.telemetry().lookaheadSamples, std::memory_order_relaxed);
    publishedTelemetry.publish(engine.telemetry());
    calibrationResults.publish(engine.calibration());
}

void AudioPluginAudioProcessor::timerCallback()
{
    // Host notification can allocate or call into the wrapper. Never send it
    // from processBlock, including when a host changes a parameter there.
    const auto latency = latencyToReport.load(std::memory_order_relaxed);
    if(latency != getLatencySamples())
        setLatencySamples(latency);
}

void AudioPluginAudioProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ignoreUnused(midi);
    captureSettings();
    auto drySettings = blockSettings;
    drySettings.compensationEnabled = false;
    drySettings.inverted.fill(false);
    drySettings.gainDb.fill(0.0f);
    engine.process(buffer, drySettings, blockCalibrationRequest);
    publishRuntime();
}

void AudioPluginAudioProcessor::captureSettings() noexcept
{
    const auto before = sessionSequence.load();
    if((before & 1u) != 0)
        return;
    processing::Settings next;
    next.compensationEnabled = compensationEnabledParameter->load() >= 0.5f;
    next.referenceChannel = juce::roundToInt(referenceChannelParameter->load());
    next.analysisWindowIndex = juce::roundToInt(analysisWindowParameter->load());
    next.lookaheadIndex = juce::roundToInt(lookaheadParameter->load());
    next.trackingResponseIndex = juce::roundToInt(trackingResponseParameter->load());
    next.analysisThreshold = analysisThresholdParameter->load();
    next.minimumConfidence = minimumConfidenceParameter->load();
    next.phaseAssistMode = juce::roundToInt(phaseAssistModeParameter->load());
    next.adaptiveFirMode = juce::roundToInt(adaptiveFirModeParameter->load());
    next.adaptiveFirTapIndex = juce::roundToInt(adaptiveFirTapCountParameter->load());
    next.adaptiveFirMix = adaptiveFirMixParameter->load();
    next.adaptiveFirIntensity = adaptiveFirIntensityParameter->load();
    next.resetGeneration = resetGeneration.load();
    next.generation = before;
    for(size_t channel = 0; channel < next.enabled.size(); ++channel) {
        next.enabled[channel] = channelAlignmentEnabledStates[channel].load();
        next.inverted[channel] = invertChannelPolarityParameters[channel]->load() >= 0.5f;
        next.gainDb[channel] = channelPostGainParameters[channel]->load();
    }
    auto calibration = blockCalibrationRequest;
    if(! calibrationRequests.tryRead(calibration) || sessionSequence.load() != before)
        return;
    blockSettings = next;
    blockCalibrationRequest = calibration;
}

auto AudioPluginAudioProcessor::hasEditor() const -> bool
{
    return true;
}

auto AudioPluginAudioProcessor::createEditor() -> juce::AudioProcessorEditor*
{
    return new didi_compensator::AudioPluginAudioProcessorEditor(*this);
}

void AudioPluginAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    const std::lock_guard lock(sessionMutex);
    destData.reset();
    juce::MemoryOutputStream outputStream {destData, false};
    auto session = captureSession();
    auto learned = cachedCalibration;
    // Saving may wait off the audio thread; never discard a learned filter just
    // because the producer was midway through publishing its frame.
    while(! calibrationResults.tryRead(learned))
        std::this_thread::yield();
    cachedCalibration = learned;
    if(learned.generation != requestedCalibration.generation)
        learned = requestedCalibration;
    session.calibration = learned.calibration;
    JsonSerializer::serialize(session, outputStream);
}

void AudioPluginAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    const core::ControlTransaction transaction(sessionMutex, sessionSequence, sessionTransactionDepth);
    if(data == nullptr || sizeInBytes <= 0) {
        return;
    }

    auto session = captureSession();
    const auto jsonResult = JsonSerializer::deserialize(data, static_cast<size_t>(sizeInBytes), session);
    if(jsonResult.failed()) {
        if(auto xmlState = getXmlFromBinary(data, sizeInBytes)) {
            if(xmlState->hasTagName(parameterState.state.getType())) {
                auto restoredState = juce::ValueTree::fromXml(*xmlState);
                migrateLegacyXmlAnalysisThreshold(restoredState);
                migrateLegacyXmlAdaptiveFirMode(restoredState);
                if(auto* parameter = parameterState.getParameter(parameter_ids::lookahead))
                    parameter->setValueNotifyingHost(parameter->getDefaultValue());
                if(auto* parameter = parameterState.getParameter(parameter_ids::trackingResponse))
                    parameter->setValueNotifyingHost(parameter->getDefaultValue());
                parameterState.replaceState(restoredState);
                resetGeneration.fetch_add(1);
                requestedCalibration.calibration = {};
                ++requestedCalibration.generation;
                calibrationRequests.publish(requestedCalibration);

                return;
            }
        }

        DBG("State restore failed: " + jsonResult.getErrorMessage());
        return;
    }

    applySession(session);
}

auto AudioPluginAudioProcessor::getValueTreeState() noexcept -> juce::AudioProcessorValueTreeState&
{
    return parameterState;
}

auto AudioPluginAudioProcessor::getUiState() const -> UiState
{
    const std::lock_guard lock(telemetryReaderMutex);
    (void) publishedTelemetry.tryRead(lastReadTelemetry);
    return lastReadTelemetry;
}

auto AudioPluginAudioProcessor::getDefaultChannelName(int channel) -> juce::String
{
    return "Channel " + juce::String(channel + 1);
}

auto AudioPluginAudioProcessor::getChannelDisplayName(int channel) const -> juce::String
{
    const std::lock_guard lock(sessionMutex);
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
    const std::lock_guard lock(sessionMutex);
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
    const core::ControlTransaction transaction(sessionMutex, sessionSequence, sessionTransactionDepth);
    if(channel < 0 || channel >= maximumSupportedChannelCount) {
        return;
    }

    channelAlignmentEnabledStates[static_cast<size_t>(channel)].store(enabled, std::memory_order_relaxed);

    updateHostDisplay();
}

void AudioPluginAudioProcessor::getPersistentChannelState(
    std::array<juce::String, maximumSupportedChannelCount>& channelNamesOut,
    std::array<bool, maximumSupportedChannelCount>& channelAlignmentEnabledOut) const
{
    const std::lock_guard lock(sessionMutex);
    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        channelNamesOut[static_cast<size_t>(channel)] = getChannelDisplayName(channel);
        channelAlignmentEnabledOut[static_cast<size_t>(channel)] = isChannelAlignmentEnabled(channel);
    }
}

void AudioPluginAudioProcessor::applyPersistentChannelState(
    const std::array<juce::String, maximumSupportedChannelCount>& channelNamesIn,
    const std::array<bool, maximumSupportedChannelCount>& channelAlignmentEnabledIn) noexcept
{
    const core::ControlTransaction transaction(sessionMutex, sessionSequence, sessionTransactionDepth);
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
    const core::ControlTransaction transaction(sessionMutex, sessionSequence, sessionTransactionDepth);
    JsonSerializer::SessionState defaults;
    defaults.hasAppearanceMode = true;
    applySession(defaults);

    updateHostDisplay();
}

auto AudioPluginAudioProcessor::captureSession() const -> JsonSerializer::SessionState
{
    JsonSerializer::SessionState session;
    const auto idSource = session.parameters;
    JsonSerializer::visitParameters(idSource, [this, &session](const juce::String& parameterId, float) {
        if(const auto* value = parameterState.getRawParameterValue(parameterId)) {
            JsonSerializer::setParameter(session.parameters, parameterId, value->load(std::memory_order_relaxed));
        }
    });
    getPersistentChannelState(session.channelNames, session.channelAlignmentEnabled);
    session.appearanceMode = getAppearanceMode();
    return session;
}

void AudioPluginAudioProcessor::applySession(const JsonSerializer::SessionState& session)
{
    const core::ControlTransaction transaction(sessionMutex, sessionSequence, sessionTransactionDepth);
    JsonSerializer::visitParameters(session.parameters, [this](const juce::String& parameterId, float plainValue) {
        if(auto* parameter = parameterState.getParameter(parameterId)) {
            parameter->setValueNotifyingHost(parameter->convertTo0to1(plainValue));
        }
    });
    applyPersistentChannelState(session.channelNames, session.channelAlignmentEnabled);
    resetGeneration.fetch_add(1);
    requestedCalibration.calibration = session.calibration;
    ++requestedCalibration.generation;
    calibrationRequests.publish(requestedCalibration);
    if(session.hasAppearanceMode) {
        setAppearanceMode(session.appearanceMode);
    }
}

auto AudioPluginAudioProcessor::createParameterLayout() -> juce::AudioProcessorValueTreeState::ParameterLayout
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    const JsonSerializer::SessionState::Parameters defaults;

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID {parameter_ids::compensationEnabled, 1}, "Compensation", defaults.compensationEnabled));
    params.push_back(
        std::make_unique<juce::AudioParameterChoice>(juce::ParameterID {parameter_ids::referenceChannel, 2},
                                                     "Reference Channel",
                                                     createChannelChoices(),
                                                     defaults.referenceChannel));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID {parameter_ids::analysisThreshold, 3},
        "Signal Threshold",
        juce::NormalisableRange<float>(processing::minimumAnalysisThresholdDb, 0.0f, 0.5f),
        defaults.analysisThreshold,
        juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction(formatThresholdText)
            .withValueFromStringFunction(parseThresholdText)));
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>(juce::ParameterID {parameter_ids::minimumConfidence, 4},
                                                    "Confidence Floor",
                                                    juce::NormalisableRange<float>(0.0f, 0.95f, 0.01f),
                                                    defaults.minimumConfidence,
                                                    juce::AudioParameterFloatAttributes()
                                                        .withStringFromValueFunction(formatPercentText)
                                                        .withValueFromStringFunction(parsePercentText)));
    params.push_back(
        std::make_unique<juce::AudioParameterChoice>(juce::ParameterID {parameter_ids::analysisWindowSize, 5},
                                                     "Analysis Window",
                                                     createAnalysisWindowChoices(),
                                                     defaults.analysisWindowIndex));
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID {parameter_ids::framesPerSecond, 6},
                                                                  "Frames Per Second",
                                                                  createFramesPerSecondChoices(),
                                                                  defaults.framesPerSecondIndex));
    for(int channel = 0; channel < maximumSupportedChannelCount; ++channel) {
        params.push_back(std::make_unique<juce::AudioParameterBool>(
            juce::ParameterID {parameter_ids::invertChannelPolarity(channel), 14 + channel},
            "Invert Channel " + juce::String(channel + 1) + " Polarity",
            defaults.invertPolarityByChannel[static_cast<size_t>(channel)]));
        params.push_back(std::make_unique<juce::AudioParameterFloat>(
            juce::ParameterID {parameter_ids::channelPostGain(channel), 30 + channel},
            "Channel " + juce::String(channel + 1) + " Post Gain",
            juce::NormalisableRange<float>(-24.0f, 24.0f, 0.1f),
            defaults.postGainDbByChannel[static_cast<size_t>(channel)]));
    }
    params.push_back(std::make_unique<juce::AudioParameterChoice>(juce::ParameterID {parameter_ids::phaseAssistMode, 9},
                                                                  "Phase Assist",
                                                                  createPhaseAssistChoices(),
                                                                  defaults.phaseAssistModeIndex));
    params.push_back(
        std::make_unique<juce::AudioParameterBool>(juce::ParameterID {parameter_ids::adaptiveFirEnabled, 10},
                                                   "Adaptive FIR Enabled",
                                                   defaults.adaptiveFirModeIndex != 0));
    params.push_back(
        std::make_unique<juce::AudioParameterChoice>(juce::ParameterID {parameter_ids::adaptiveFirMode, 11},
                                                     "Adaptive FIR Mode",
                                                     createAdaptiveFirModeChoices(),
                                                     defaults.adaptiveFirModeIndex));
    params.push_back(
        std::make_unique<juce::AudioParameterChoice>(juce::ParameterID {parameter_ids::adaptiveFirTapCount, 18},
                                                     "Adaptive FIR Taps",
                                                     createAdaptiveFirTapChoices(),
                                                     defaults.adaptiveFirTapCountIndex));
    params.push_back(std::make_unique<juce::AudioParameterFloat>(juce::ParameterID {parameter_ids::adaptiveFirMix, 12},
                                                                 "Adaptive FIR Mix",
                                                                 juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
                                                                 defaults.adaptiveFirMix,
                                                                 juce::AudioParameterFloatAttributes()
                                                                     .withStringFromValueFunction(formatPercentText)
                                                                     .withValueFromStringFunction(parsePercentText)));
    params.push_back(
        std::make_unique<juce::AudioParameterFloat>(juce::ParameterID {parameter_ids::adaptiveFirIntensity, 13},
                                                    "Adaptive FIR Strength",
                                                    juce::NormalisableRange<float>(0.0f, 1.0f, 0.01f),
                                                    defaults.adaptiveFirIntensity,
                                                    juce::AudioParameterFloatAttributes()
                                                        .withStringFromValueFunction(formatPercentText)
                                                        .withValueFromStringFunction(parsePercentText)));

    juce::StringArray lookaheadChoices;
    for(const auto milliseconds : processing::lookaheadMilliseconds)
        lookaheadChoices.add(milliseconds == 0 ? "Off" : juce::String(milliseconds) + " ms");
    params.push_back(
        std::make_unique<juce::AudioParameterChoice>(juce::ParameterID {parameter_ids::lookahead, 38},
                                                     "Lookahead",
                                                     lookaheadChoices,
                                                     defaults.lookaheadIndex,
                                                     juce::AudioParameterChoiceAttributes().withAutomatable(false)));

    juce::StringArray responseChoices;
    for(const auto* name : dsp::trackingResponseNames)
        responseChoices.add(name);
    params.push_back(
        std::make_unique<juce::AudioParameterChoice>(juce::ParameterID {parameter_ids::trackingResponse, 39},
                                                     "Tracking response",
                                                     responseChoices,
                                                     defaults.trackingResponseIndex));

    return {params.begin(), params.end()};
}
} // namespace didi_compensator

auto JUCE_CALLTYPE createPluginFilter() -> juce::AudioProcessor*
{
    return new didi_compensator::AudioPluginAudioProcessor();
}
