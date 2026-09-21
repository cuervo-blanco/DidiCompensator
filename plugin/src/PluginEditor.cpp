#include "DidiCompensator/PluginEditor.h"
#include "DidiCompensator/PluginProcessor.h"
#include "editor/EditorSupport.h"

#include <algorithm>

namespace didi_compensator {
using namespace plugin_editor;

namespace {
    void configureViewport(juce::Viewport& viewport)
    {
        viewport.setOpaque(false);
        viewport.setScrollBarsShown(true, false, true, false);
        viewport.setScrollBarThickness(10);
        viewport.getVerticalScrollBar().setColour(juce::ScrollBar::backgroundColourId, panelBackgroundColour());
        viewport.getVerticalScrollBar().setColour(juce::ScrollBar::trackColourId, panelBackgroundColour());
        viewport.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, raisedSectionColour());
    }
} // namespace

void AudioPluginAudioProcessorEditor::setGlobalAppearanceMode(AppearanceMode mode) noexcept
{
    setCurrentAppearanceMode(mode);
}

auto AudioPluginAudioProcessorEditor::getGlobalAppearanceMode() noexcept -> AppearanceMode
{
    return getCurrentAppearanceMode();
}

void AudioPluginAudioProcessorEditor::openUserGuide()
{
    const auto guideFile = createBundledUserGuideFile();
    if(guideFile.existsAsFile()) {
        juce::URL(guideFile).launchInDefaultBrowser();
    }
}

AudioPluginAudioProcessorEditor::AudioPluginAudioProcessorEditor(AudioPluginAudioProcessor& p)
    : juce::AudioProcessorEditor(&p), processorRef(p)
{
    auto& parameters = processorRef.getValueTreeState();

    lastAppliedAppearanceMode = processorRef.getAppearanceMode();
    setGlobalAppearanceMode(lastAppliedAppearanceMode);
    lastResolvedDarkAppearance = useDarkAppearance();

    initialiseEditorFrame();
    initialiseViewports();
    initialiseHeaderComponents();
    initialiseControlComponents();
    initialiseOverviewComponents();
    initialiseChannelComponents(parameters);
    initialiseHelpEntries();
    parameterBindings.bind(parameters, analysisSection, channelTableSection);

    refreshPresetChoices();
    applyTranslations();
    applyAppearance();
    refreshReferenceChannelChoices();
    lastVisibleChannelCount = getVisibleChannelCount();

    const auto editorDimensions = getEditorDimensionsForChannelCount(lastVisibleChannelCount);
    setSize(editorDimensions.width, editorDimensions.height);

    refreshTelemetry();
    refreshHelpText();
    startTimerHz(30);
}

AudioPluginAudioProcessorEditor::~AudioPluginAudioProcessorEditor()
{
    analysisSection.removeMouseListener(this);

    setLookAndFeel(nullptr);
}

void AudioPluginAudioProcessorEditor::initialiseEditorFrame()
{
    setOpaque(true);
    editorLookAndFeel = std::make_unique<EditorLookAndFeel>();
    setLookAndFeel(editorLookAndFeel.get());
    setResizable(true, true);
    setResizeLimits(825, 488, 2200, 1300);
}

void AudioPluginAudioProcessorEditor::initialiseViewports()
{
    controlsViewport.setComponentID("controls-viewport");
    controlsViewport.setViewedComponent(&analysisSection, false);
    configureViewport(controlsViewport);
    addAndMakeVisible(controlsViewport);
    analysisSection.addMouseListener(this, true);
}

void AudioPluginAudioProcessorEditor::initialiseHeaderComponents()
{
    auto& header = headerSection;

    header.setTitleText("DidiCompensator");
    header.setSubtitleText("GCC-PHAT multichannel alignment dashboard");
    header.setPresetPlaceholderText(TRANS("Default"));
    header.setPresetSelectionHandler([this](int selectedId) { handlePresetSelection(selectedId); });
    header.setPreviousPresetHandler([this] { selectPreviousPreset(); });
    header.setNextPresetHandler([this] { selectNextPreset(); });
    header.setAppearanceToggleState(resolveAppearanceMode(lastAppliedAppearanceMode) == ResolvedAppearance::light,
                                    juce::dontSendNotification);
    header.setAppearanceToggleHandler([this](bool) { toggleAppearanceMode(); });
    header.applyTheme();

    addAndMakeVisible(header);
}

void AudioPluginAudioProcessorEditor::initialiseControlComponents()
{
    auto& analysis = analysisSection;

    analysis.refreshStaticText();
    analysis.applyTheme();
    analysis.setOpenUserGuideHandler([] { openUserGuide(); });
    refreshReferenceChannelChoices();
}

void AudioPluginAudioProcessorEditor::initialiseOverviewComponents()
{
    auto& overview = overviewSection;
    overview.refreshStaticText();
    overview.applyTheme();

    configureOverviewTimeCyclingTarget(overview.addedDelayTitleLabel());
    configureOverviewTimeCyclingTarget(overview.addedDelayValueLabel());
    configureOverviewTimeCyclingTarget(overview.outputSkewTitleLabel());
    configureOverviewTimeCyclingTarget(overview.outputSkewValueLabel());

    addAndMakeVisible(overview);
}

void AudioPluginAudioProcessorEditor::initialiseChannelComponents(juce::AudioProcessorValueTreeState&)
{
    channelTableSection.refreshStaticText();
    channelTableSection.applyTheme();
    addAndMakeVisible(channelTableSection);

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        auto& row = channelTableSection.rowAt(channel);
        auto& channelAlignmentButton = row.alignmentButton();

        row.setTitleChangeHandler([this, channel, &row](const juce::String& newTitle) {
            handleChannelTitleChange(channel, row.titleLabel(), newTitle);
        });
        channelAlignmentButton.onClick = [this, channel, &channelAlignmentButton] {
            handleChannelAlignmentToggle(channel, channelAlignmentButton);
        };
    }

    channelTableSection.registerHelpTargets(
        [this](juce::Component& component, const juce::String& key) { hoverHelp.registerTarget(component, key); });
}

void AudioPluginAudioProcessorEditor::initialiseHelpEntries()
{
    const auto addSharedHelp = [this](const juce::String& text, auto&... components) {
        (hoverHelp.registerTarget(components, text), ...);
    };

    headerSection.registerHelpTargets(
        [this](juce::Component& component, const juce::String& key) { hoverHelp.registerTarget(component, key); });
    analysisSection.registerHelpTargets(
        [this](juce::Component& component, const juce::String& key) { hoverHelp.registerTarget(component, key); });
    addSharedHelp("help.compensation", overviewSection.statusValueLabel(), overviewSection.statusTitleLabel());
    addSharedHelp(
        "help.phaseAssist.status", overviewSection.phaseAssistTitleLabel(), overviewSection.phaseAssistValueLabel());
    addSharedHelp("help.addedDelay", overviewSection.addedDelayTitleLabel(), overviewSection.addedDelayValueLabel());
    addSharedHelp("help.outputSkew", overviewSection.outputSkewTitleLabel(), overviewSection.outputSkewValueLabel());
    addSharedHelp(
        "help.adaptiveFir.status", overviewSection.adaptiveFirTitleLabel(), overviewSection.adaptiveFirValueLabel());
    addSharedHelp(
        "help.correlationSummary", overviewSection.weakestPathTitleLabel(), overviewSection.weakestPathValueLabel());
    addSharedHelp("help.correlationSummary", overviewSection.weakestPathDetailLabel());
    addSharedHelp(
        "help.correlationSummary", overviewSection.correlationTitleLabel(), overviewSection.correlationValueLabel());
    addSharedHelp("help.overview",
                  overviewSection.statusTitleLabel(),
                  overviewSection.addedDelayTitleLabel(),
                  overviewSection.outputSkewTitleLabel(),
                  overviewSection.polaritySummaryTitleLabel(),
                  overviewSection.weakestPathTitleLabel(),
                  overviewSection.correlationTitleLabel());

    hoverHelp.resetToDefault();
    analysisSection.setHelpText(hoverHelp.displayedText());
}

void AudioPluginAudioProcessorEditor::configureOverviewTimeCyclingTarget(juce::Component& component)
{
    component.setMouseCursor(juce::MouseCursor::PointingHandCursor);
    component.setInterceptsMouseClicks(true, false);
    component.addMouseListener(this, false);
}

void AudioPluginAudioProcessorEditor::refreshPresetChoices()
{
    presetManager.refreshChoices(headerSection);
}

void AudioPluginAudioProcessorEditor::handlePresetSelection(int selectedId)
{
    if(presetManager.shouldIgnoreSelectionCallback()) {
        return;
    }

    const auto action = presetManager.actionForSelection(selectedId);
    switch(action.kind) {
        case editor::PresetManager::ActionKind::loadFromDisk:
            presetManager.restoreCurrentSelection(headerSection);
            loadStateFromFile();
            return;
        case editor::PresetManager::ActionKind::saveToDisk:
            presetManager.restoreCurrentSelection(headerSection);
            saveCurrentStateToFile();
            return;
        case editor::PresetManager::ActionKind::resetToDefault:
            resetToDefaultState();
            return;
        case editor::PresetManager::ActionKind::loadRecent:
            loadPresetFromFile(action.file);
            return;
        case editor::PresetManager::ActionKind::none:
            return;
    }
}

void AudioPluginAudioProcessorEditor::selectPreviousPreset()
{
    const auto action = presetManager.actionForPrevious();
    if(action.kind == editor::PresetManager::ActionKind::resetToDefault) {
        resetToDefaultState();
        return;
    }

    if(action.kind == editor::PresetManager::ActionKind::loadRecent) {
        loadPresetFromFile(action.file);
    }
}

void AudioPluginAudioProcessorEditor::selectNextPreset()
{
    const auto action = presetManager.actionForNext();
    if(action.kind == editor::PresetManager::ActionKind::resetToDefault) {
        resetToDefaultState();
        return;
    }

    if(action.kind == editor::PresetManager::ActionKind::loadRecent) {
        loadPresetFromFile(action.file);
    }
}

void AudioPluginAudioProcessorEditor::saveCurrentStateToFile()
{
    auto suggestedFile = presetManager.suggestedSaveFile();
    presetFileChooser = std::make_unique<juce::FileChooser>(TRANS("Save preset"), suggestedFile, "*.json");
    const auto flags = juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                       | juce::FileBrowserComponent::warnAboutOverwriting;
    presetFileChooser->launchAsync(
        flags,
        [safeThis =
             juce::Component::SafePointer<AudioPluginAudioProcessorEditor>(this)](const juce::FileChooser& chooser) {
            if(safeThis == nullptr) {
                return;
            }

            auto destination = chooser.getResult();
            safeThis->presetFileChooser.reset();

            if(destination == juce::File {}) {
                return;
            }

            if(! destination.hasFileExtension("json")) {
                destination = destination.withFileExtension("json");
            }

            juce::MemoryBlock stateData;
            safeThis->processorRef.getStateInformation(stateData);
            if(destination.replaceWithData(stateData.getData(), stateData.getSize())) {
                safeThis->presetManager.rememberSavedFile(destination);
                safeThis->refreshPresetChoices();
                return;
            }

            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                                   TRANS("Error whilst saving"),
                                                   TRANS("Couldn't write to the specified file!"));
        });
}

void AudioPluginAudioProcessorEditor::loadStateFromFile()
{
    auto initialDirectory = presetManager.initialLoadDirectory();
    presetFileChooser = std::make_unique<juce::FileChooser>(TRANS("Load a preset"), initialDirectory, "*.json");
    const auto flags = juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles;
    presetFileChooser->launchAsync(flags,
                                   [safeThis = juce::Component::SafePointer<AudioPluginAudioProcessorEditor>(this)](
                                       const juce::FileChooser& chooser) {
                                       if(safeThis == nullptr) {
                                           return;
                                       }

                                       const auto source = chooser.getResult();
                                       safeThis->presetFileChooser.reset();

                                       if(source == juce::File {}) {
                                           return;
                                       }

                                       safeThis->loadPresetFromFile(source);
                                   });
}

void AudioPluginAudioProcessorEditor::loadPresetFromFile(const juce::File& sourceFile)
{
    if(sourceFile == juce::File {}) {
        return;
    }

    juce::MemoryBlock stateData;
    if(! sourceFile.loadFileAsData(stateData)) {
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon,
                                               TRANS("Error whilst loading"),
                                               TRANS("Couldn't read from the specified file!"));
        return;
    }

    processorRef.setStateInformation(stateData.getData(), static_cast<int>(stateData.getSize()));
    refreshUiAfterStateChange(true);
    presetManager.rememberLoadedFile(sourceFile);
    refreshPresetChoices();
}

void AudioPluginAudioProcessorEditor::resetToDefaultState()
{
    processorRef.resetToDefaultState();
    refreshUiAfterStateChange(true);
    presetManager.rememberDefaultSelection();
    refreshPresetChoices();
}

void AudioPluginAudioProcessorEditor::refreshAppearance()
{
    syncAppearanceFromProcessor(true);
}

void AudioPluginAudioProcessorEditor::syncAppearanceFromProcessor(bool force)
{
    const auto processorAppearance = processorRef.getAppearanceMode();
    const auto resolvedDarkAppearance = resolveAppearanceMode(processorAppearance) == ResolvedAppearance::dark;

    if(! force && processorAppearance == lastAppliedAppearanceMode
       && resolvedDarkAppearance == lastResolvedDarkAppearance) {
        return;
    }

    lastAppliedAppearanceMode = processorAppearance;
    lastResolvedDarkAppearance = resolvedDarkAppearance;
    setGlobalAppearanceMode(lastAppliedAppearanceMode);
    applyAppearance();
}

void AudioPluginAudioProcessorEditor::toggleAppearanceMode()
{
    const auto targetMode = headerSection.appearanceToggleState() ? AppearanceMode::light : AppearanceMode::dark;
    processorRef.setAppearanceMode(targetMode);
    syncAppearanceFromProcessor(true);
}

void AudioPluginAudioProcessorEditor::updateAppearanceToggleState()
{
    headerSection.setAppearanceToggleState(
        resolveAppearanceMode(lastAppliedAppearanceMode) == ResolvedAppearance::light, juce::dontSendNotification);
}

void AudioPluginAudioProcessorEditor::applyAppearance()
{
    auto& header = headerSection;
    auto& analysis = analysisSection;
    auto& overview = overviewSection;

    setLookAndFeel(nullptr);
    editorLookAndFeel = std::make_unique<EditorLookAndFeel>();
    setLookAndFeel(editorLookAndFeel.get());
    lastResolvedDarkAppearance = useDarkAppearance();

    const auto styleViewport = [](juce::Viewport& viewport) {
        viewport.getVerticalScrollBar().setColour(juce::ScrollBar::backgroundColourId, panelBackgroundColour());
        viewport.getVerticalScrollBar().setColour(juce::ScrollBar::trackColourId, panelBackgroundColour());
        viewport.getVerticalScrollBar().setColour(juce::ScrollBar::thumbColourId, raisedSectionColour());
    };

    styleViewport(controlsViewport);

    header.applyTheme();
    analysis.applyTheme();
    overview.applyTheme();
    channelTableSection.applyTheme();

    updateAppearanceToggleState();
    refreshTelemetry();
    refreshHelpText();
    repaint();

    overviewSection.repaint();
    analysisSection.repaint();
    channelTableSection.repaint();
}

void AudioPluginAudioProcessorEditor::refreshTranslatedStrings()
{
    applyTranslations();
    syncAppearanceFromProcessor(true);
    refreshTelemetry();
    refreshHelpText();
    resized();
    repaint();
}

auto AudioPluginAudioProcessorEditor::createPresetMenu() const -> juce::PopupMenu
{
    juce::PopupMenu menu;
    presetManager.populateMenu(menu);
    return menu;
}

auto AudioPluginAudioProcessorEditor::isPresetMenuItemId(int selectedId) const noexcept -> bool
{
    return presetManager.isMenuSelectionId(selectedId);
}

void AudioPluginAudioProcessorEditor::handlePresetMenuSelection(int selectedId)
{
    handlePresetSelection(selectedId);
}

void AudioPluginAudioProcessorEditor::applyTranslations()
{
    auto& header = headerSection;
    auto& analysis = analysisSection;

    header.setTitleText("DidiCompensator");
    header.setSubtitleText(TRANS("GCC-PHAT multichannel alignment dashboard"));
    header.setPresetPlaceholderText(TRANS("Default"));
    refreshPresetChoices();
    analysis.refreshStaticText();
    overviewSection.refreshStaticText();
    refreshReferenceChannelChoices();
    channelTableSection.refreshStaticText();
    refreshChannelTitleLabels();

    hoverHelp.resetToDefault();
    analysis.setHelpText(hoverHelp.displayedText());
}

void AudioPluginAudioProcessorEditor::refreshReferenceChannelChoices()
{
    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        analysisSection.setReferenceChannelName(channel + 1, processorRef.getChannelDisplayName(channel));
    }
}

void AudioPluginAudioProcessorEditor::refreshChannelTitleLabels()
{
    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        channelTableSection.rowAt(channel).titleLabel().setText(processorRef.getChannelDisplayName(channel),
                                                                juce::dontSendNotification);
    }
}

void AudioPluginAudioProcessorEditor::refreshUiAfterStateChange(bool shouldResizeEditor)
{
    refreshReferenceChannelChoices();
    refreshChannelTitleLabels();
    refreshTelemetry();
    refreshHelpText();

    if(shouldResizeEditor) {
        resized();
    }

    repaint();
}

auto AudioPluginAudioProcessorEditor::isPolarityToggleVisibleForChannel(int channel) const noexcept -> bool
{
    if(channel < 0 || channel >= channelDisplayCount) {
        return false;
    }

    const auto& row = channelTableSection.rowAt(channel);
    return row.isVisible() && row.polarityButton().isVisible();
}

auto AudioPluginAudioProcessorEditor::isPolarityToggleEnabledForChannel(int channel) const noexcept -> bool
{
    if(channel < 0 || channel >= channelDisplayCount) {
        return false;
    }

    return channelTableSection.rowAt(channel).polarityButton().isEnabled();
}

auto AudioPluginAudioProcessorEditor::isChannelAreaVerticallyScrollable() const noexcept -> bool
{
    return channelTableSection.isVerticallyScrollable();
}

void AudioPluginAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(appBackgroundColour());

    drawDashboardCard(g, headerBounds);
    drawDashboardCard(g, controlsCardBounds);
    drawDashboardCard(g, overviewCardBounds);
    drawDashboardCard(g, channelSectionBounds);

    g.setColour(controlOutlineColour().withAlpha(0.30f));
    g.drawLine(static_cast<float>(controlsCardBounds.getRight()),
               static_cast<float>(headerBounds.getBottom()),
               static_cast<float>(controlsCardBounds.getRight()),
               static_cast<float>(getHeight()),
               1.0f);
    g.drawLine(static_cast<float>(controlsCardBounds.getRight()),
               static_cast<float>(overviewCardBounds.getBottom()),
               static_cast<float>(getWidth()),
               static_cast<float>(overviewCardBounds.getBottom()),
               1.0f);
    g.drawLine(static_cast<float>(0),
               static_cast<float>(headerBounds.getBottom()),
               static_cast<float>(getWidth()),
               static_cast<float>(headerBounds.getBottom()),
               1.0f);

    const auto headerLogoImage = getHeaderLogoImage();
    const auto darkModeLogoBackground = logoBounds.toFloat();

    if(useDarkAppearance()) {
        g.setColour(buttonActiveBackgroundColour());
        g.fillRoundedRectangle(darkModeLogoBackground, 8.0f);
    }

    if(headerLogoImage.isValid()) {
        g.setImageResamplingQuality(juce::Graphics::highResamplingQuality);
        g.drawImageWithin(headerLogoImage,
                          logoBounds.getX(),
                          logoBounds.getY(),
                          logoBounds.getWidth(),
                          logoBounds.getHeight(),
                          juce::RectanglePlacement::centred | juce::RectanglePlacement::onlyReduceInSize,
                          false);
    } else {
        g.setColour(useDarkAppearance() ? raisedSectionColour() : textPrimaryColour());
        g.setFont(24.0f);
        g.drawText("DC", logoBounds, juce::Justification::centred, false);
    }
}

void AudioPluginAudioProcessorEditor::resized()
{
    auto bounds = getLocalBounds();

    headerBounds = bounds.removeFromTop(82);
    controlsCardBounds = bounds.removeFromLeft(324);
    overviewCardBounds = bounds.removeFromTop(236);
    channelSectionBounds = bounds;
    controlsViewport.setBounds(controlsCardBounds.reduced(14, 12));

    auto headerArea = headerBounds.reduced(16, 12);
    auto logoLane = headerArea.removeFromLeft(64);
    logoBounds = juce::Rectangle<int>(logoLane.getCentreX() - 26, logoLane.getCentreY() - 26, 52, 52);
    headerArea.removeFromLeft(12);
    headerSection.setBounds(headerArea);

    const auto visibleChannelCount = getVisibleChannelCount();
    const auto controlsViewportWidth =
        std::max(1, controlsViewport.getWidth() - controlsViewport.getScrollBarThickness() - 2);
    const auto controlsContentHeight =
        std::max(controlsViewport.getHeight(), analysisSection.getPreferredContentHeight());

    analysisSection.setBounds(0, 0, controlsViewportWidth, controlsContentHeight);
    overviewSection.setBounds(overviewCardBounds);
    channelTableSection.setVisibleChannelCount(visibleChannelCount);
    channelTableSection.setBounds(channelSectionBounds);
}

void AudioPluginAudioProcessorEditor::timerCallback()
{
    syncAppearanceFromProcessor();

    const auto visibleChannelCount = getVisibleChannelCount();
    if(visibleChannelCount != lastVisibleChannelCount) {
        lastVisibleChannelCount = visibleChannelCount;
        resized();
    }

    refreshTelemetry();
    refreshHelpText();
    repaint();
    channelTableSection.repaint();
}

void AudioPluginAudioProcessorEditor::mouseUp(const juce::MouseEvent& event)
{
    auto* eventComponent = event.eventComponent;
    if(eventComponent == nullptr) {
        return;
    }

    if(eventComponent == &overviewSection.addedDelayTitleLabel()
       || eventComponent == &overviewSection.addedDelayValueLabel()
       || eventComponent == &overviewSection.outputSkewTitleLabel()
       || eventComponent == &overviewSection.outputSkewValueLabel()) {
        cycleTimeDisplayMode();
    }
}

void AudioPluginAudioProcessorEditor::mouseWheelMove(const juce::MouseEvent& event,
                                                     const juce::MouseWheelDetails& wheel)
{
    auto* eventComponent = event.eventComponent;
    if(eventComponent == nullptr) {
        return;
    }

    if(eventComponent == &analysisSection || analysisSection.isParentOf(eventComponent)) {
        controlsViewport.useMouseWheelMoveIfNeeded(event, wheel);
        return;
    }

    if(eventComponent == &channelTableSection || channelTableSection.isParentOf(eventComponent)) {
        channelTableSection.useMouseWheelMoveIfNeeded(event, wheel);
    }
}

void AudioPluginAudioProcessorEditor::cycleTimeDisplayMode()
{
    timeDisplayModeIndex = (timeDisplayModeIndex + 1) % 3;
    refreshTelemetry();
}

void AudioPluginAudioProcessorEditor::handleChannelTitleChange(int channel,
                                                               juce::Label& titleLabel,
                                                               const juce::String& newTitle)
{
    processorRef.setChannelDisplayName(channel, newTitle);
    refreshReferenceChannelChoices();
    refreshTelemetry();
    titleLabel.setText(processorRef.getChannelDisplayName(channel), juce::dontSendNotification);
}

void AudioPluginAudioProcessorEditor::handleChannelAlignmentToggle(int channel, juce::ToggleButton& alignmentButton)
{
    const auto enabled = alignmentButton.getToggleState();
    const auto inputChannelCount = processorRef.getUiState().inputChannelCount.load(std::memory_order_relaxed);
    const auto selectedReferenceChannel = juce::roundToInt(
        processorRef.getValueTreeState().getRawParameterValue("referenceChannel")->load(std::memory_order_relaxed));
    processorRef.setChannelAlignmentEnabled(channel, enabled);

    if(channel == selectedReferenceChannel && ! enabled) {
        auto replacementChannel = selectedReferenceChannel;
        auto foundReplacement = false;
        for(int candidate = 0; candidate < inputChannelCount; ++candidate) {
            if(candidate != channel && processorRef.isChannelAlignmentEnabled(candidate)) {
                replacementChannel = candidate;
                foundReplacement = true;
                break;
            }
        }

        if(foundReplacement) {
            if(auto* parameter = processorRef.getValueTreeState().getParameter("referenceChannel")) {
                parameter->setValueNotifyingHost(parameter->convertTo0to1(static_cast<float>(replacementChannel)));
            }
        }
    }

    refreshTelemetry();
}

void AudioPluginAudioProcessorEditor::refreshHelpText()
{
    if(hoverHelp.refreshDisplayedText()) {
        analysisSection.setHelpText(hoverHelp.displayedText());
    }
}

auto AudioPluginAudioProcessorEditor::getVisibleChannelCount() const -> int
{
    const auto activeChannelCount = processorRef.getUiState().inputChannelCount.load(std::memory_order_relaxed);
    if(activeChannelCount <= 0) {
        return 2;
    }

    return juce::jlimit(2, channelDisplayCount, activeChannelCount);
}

auto AudioPluginAudioProcessorEditor::getSelectedFramesPerSecond() const -> double
{
    switch(analysisSection.selectedFramesPerSecondId()) {
        case 1:
            return 23.976;
        case 2:
            return 24.0;
        case 3:
            return 25.0;
        case 4:
            return 29.97;
        case 5:
            return 30.0;
        default:
            return 24.0;
    }
}

void AudioPluginAudioProcessorEditor::refreshTelemetry()
{
    const auto framesPerSecond = getSelectedFramesPerSecond();
    const auto presentation = telemetryPresenter.build(processorRef, framesPerSecond, timeDisplayModeIndex);

    analysisSection.setMinimumConfidenceAccent(presentation.confidenceFloorColour);

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        analysisSection.setReferenceChannelEnabled(
            channel + 1, presentation.referenceChannelSelectable[static_cast<size_t>(channel)]);
        channelTableSection.rowAt(channel).setState(presentation.channelRows[static_cast<size_t>(channel)]);
    }

    analysisSection.setMaxRangeText(presentation.maxRangeText);
    overviewSection.setState(presentation.overview);

    repaint();
}

} // namespace didi_compensator
