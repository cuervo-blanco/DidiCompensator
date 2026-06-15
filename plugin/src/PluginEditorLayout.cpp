#include "DidiCompensate/PluginEditor.h"
#include "editor/PluginEditorInternal.h"

#include <algorithm>
#include <array>

namespace didi_compensate {
using namespace plugin_editor;

void AudioPluginAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(appBackgroundColour());

    drawDashboardCard(g, headerBounds);
    drawDashboardCard(g, controlsCardBounds);
    drawDashboardCard(g, overviewCardBounds);
    drawDashboardCard(g, channelSectionBounds);
    drawDashboardCard(g, channelTableHeaderBounds);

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

    g.setColour(controlOutlineColour().withAlpha(0.22f));
    for(size_t index = 1; index < overviewTopMetricBounds.size(); ++index) {
        const auto x = static_cast<float>(overviewTopMetricBounds[index].getX());
        g.drawLine(x,
                   static_cast<float>(overviewTopMetricBounds[index].getY()),
                   x,
                   static_cast<float>(overviewTopMetricBounds[index].getBottom()),
                   1.0f);
    }
    for(size_t index = 1; index < overviewStageBounds.size(); ++index) {
        const auto x = static_cast<float>(overviewStageBounds[index].getX());
        g.drawLine(x,
                   static_cast<float>(overviewStageBounds[index].getY()),
                   x,
                   static_cast<float>(overviewStageBounds[index].getBottom()),
                   1.0f);
    }

    const auto statusBounds = statusLabel.getBounds().toFloat();
    if(statusBounds.getWidth() > 0.0f && statusBounds.getHeight() > 0.0f) {
        const auto circleDiameter = std::min(10.0f, statusBounds.getHeight() - 4.0f);
        const auto circleY = statusBounds.getCentreY() - (circleDiameter * 0.5f);
        const auto circleX = statusBounds.getX() - circleDiameter - 6.0f;
        g.setColour(statusColour);
        g.fillEllipse(circleX, circleY, circleDiameter, circleDiameter);
    }

    drawStageComparisonReadout(g,
                               analysisStateValueLabel.getBounds(),
                               displayedPhaseAssistBeforeCorrelation,
                               displayedPhaseAssistAfterCorrelation,
                               phaseAssistComparisonAvailable,
                               accentGreenColour());
    drawComparisonLane(g,
                       phaseAssistComparisonBounds,
                       smoothedPhaseAssistBeforeCorrelation,
                       smoothedPhaseAssistAfterCorrelation,
                       phaseAssistComparisonAvailable,
                       accentGreenColour());
    drawStageComparisonReadout(g,
                               sampleRateValueLabel.getBounds(),
                               displayedAdaptiveFirBeforeCorrelation,
                               displayedAdaptiveFirAfterCorrelation,
                               adaptiveFirComparisonAvailable,
                               accentTealColour());
    drawComparisonLane(g,
                       adaptiveFirComparisonBounds,
                       smoothedAdaptiveFirBeforeCorrelation,
                       smoothedAdaptiveFirAfterCorrelation,
                       adaptiveFirComparisonAvailable,
                       accentTealColour());

    if(! adaptiveFirTelemetryBounds.isEmpty()) {
        auto telemetryBounds = adaptiveFirTelemetryBounds;
        constexpr auto gap = 8;
        const auto sectionWidth = std::max(1, (telemetryBounds.getWidth() - gap) / 2);
        auto learningBounds = telemetryBounds.removeFromLeft(sectionWidth);
        telemetryBounds.removeFromLeft(gap);
        auto settledBounds = telemetryBounds;
        const auto adaptiveTelemetryActive = adaptiveFirComparisonAvailable;

        drawMetricChip(g,
                       learningBounds,
                       juce::translate("Armed"),
                       adaptiveTelemetryActive ? juce::String(smoothedAdaptiveFirLearningProgress * 100.0, 0) + "%"
                                               : juce::String("--"),
                       adaptiveTelemetryActive ? smoothedAdaptiveFirLearningProgress : 0.0,
                       adaptiveTelemetryActive ? accentTealColour() : accentNeutralColour());
        drawMetricChip(g,
                       settledBounds,
                       juce::translate("Settled"),
                       adaptiveTelemetryActive ? juce::String(smoothedAdaptiveFirSettledProgress * 100.0, 0) + "%"
                                               : juce::String("--"),
                       adaptiveTelemetryActive ? smoothedAdaptiveFirSettledProgress : 0.0,
                       adaptiveTelemetryActive ? accentGreenColour() : accentNeutralColour());
    }

    if(! correlationMeterBounds.isEmpty()) {
        auto meterBounds = correlationMeterBounds.reduced(6, 0);
        const auto trackBounds = meterBounds.removeFromTop(24);
        const auto labelBounds = meterBounds;
        drawCorrelationMeter(
            g, trackBounds, smoothedCorrelationDisplay, correlationEstimateAvailable, textPrimaryColour());

        g.setColour(textSecondaryColour());
        g.setFont(12.0f);
        g.drawText("-1.0",
                   juce::Rectangle<int>(labelBounds.getX(), labelBounds.getY(), 40, labelBounds.getHeight()),
                   juce::Justification::centredLeft,
                   false);
        g.drawText("0",
                   juce::Rectangle<int>(
                       correlationMeterBounds.getCentreX() - 12, labelBounds.getY(), 24, labelBounds.getHeight()),
                   juce::Justification::centred,
                   false);
        g.drawText("+1.0",
                   juce::Rectangle<int>(labelBounds.getRight() - 44, labelBounds.getY(), 44, labelBounds.getHeight()),
                   juce::Justification::centredRight,
                   false);
    }

    static constexpr std::array<const char*, 11> channelHeaders {"",
                                                                 "Channel",
                                                                 "Gain (post)",
                                                                 "Lag / Status",
                                                                 "Target Comp.",
                                                                 "Applied Comp.",
                                                                 "Input",
                                                                 "Output",
                                                                 "Confidence",
                                                                 "Polarity",
                                                                 "Correlation"};

    g.setColour(textSecondaryColour());
    g.setFont(12.0f);
    for(size_t index = 0; index < channelHeaderColumnBounds.size(); ++index) {
        const auto headerCell = channelHeaderColumnBounds[index];
        if(headerCell.isEmpty()) {
            continue;
        }

        const auto justification = index == 1 ? juce::Justification::centredLeft : juce::Justification::centred;
        g.drawText(juce::translate(channelHeaders[index]), headerCell, justification, false);
    }
}

void AudioPluginAudioProcessorEditor::paintChannelArea(juce::Graphics& g)
{
    static const std::array<juce::String, 4> levelScaleLabels {
        juce::String("0"), juce::String("-24"), juce::String("-48"), juce::String("-96")};
    static const std::array<juce::String, 3> confidenceScaleLabels {
        juce::String("100"), juce::String("50"), juce::String("0")};

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        if(channelCardBounds[static_cast<size_t>(channel)].isEmpty()) {
            continue;
        }

        auto rowBounds = channelCardBounds[static_cast<size_t>(channel)];
        g.setColour(appBackgroundColour());
        g.fillRect(rowBounds);
        auto separatorBounds = channelCardBounds[static_cast<size_t>(channel)].reduced(8, 10);
        auto separatorColumns = splitHorizontalByWeights(separatorBounds, channelColumnWeights);
        g.setColour(controlOutlineColour().withAlpha(0.20f));
        g.drawLine(static_cast<float>(separatorBounds.getX()),
                   static_cast<float>(rowBounds.getBottom() - 1),
                   static_cast<float>(separatorBounds.getRight()),
                   static_cast<float>(rowBounds.getBottom() - 1),
                   1.0f);
        g.setColour(controlOutlineColour().withAlpha(0.20f));
        for(size_t index = 1; index < separatorColumns.size(); ++index) {
            if(index == 1) {
                continue;
            }

            const auto x = static_cast<float>(separatorColumns[index].getX());
            g.drawLine(x,
                       static_cast<float>(separatorBounds.getY() + 6),
                       x,
                       static_cast<float>(separatorBounds.getBottom() - 6),
                       1.0f);
        }

        drawCorrelationMeter(g,
                             channelCorrelationMeterBounds[static_cast<size_t>(channel)],
                             smoothedChannelCorrelations[static_cast<size_t>(channel)],
                             channelCorrelationAvailable[static_cast<size_t>(channel)],
                             channelCorrelationColours[static_cast<size_t>(channel)]);

        const auto drawMeterScale =
            [&](size_t columnIndex, juce::Component* meterComponent, const auto& labels, juce::Colour colour) {
                if(meterComponent == nullptr) {
                    return;
                }

                auto scaleBounds = separatorColumns[columnIndex].reduced(4, 6);
                scaleBounds.removeFromTop(22);
                scaleBounds.setY(meterComponent->getY());
                scaleBounds.setHeight(meterComponent->getHeight());
                scaleBounds.setRight(meterComponent->getX() - 4);
                drawVerticalScaleLabels(g, scaleBounds, labels, colour.withAlpha(0.86f));
            };

        drawMeterScale(6, inputLevelBars[static_cast<size_t>(channel)].get(), levelScaleLabels, textSecondaryColour());
        drawMeterScale(7, outputLevelBars[static_cast<size_t>(channel)].get(), levelScaleLabels, textSecondaryColour());
        drawMeterScale(
            8, confidenceBars[static_cast<size_t>(channel)].get(), confidenceScaleLabels, textSecondaryColour());
    }
}

void AudioPluginAudioProcessorEditor::resized()
{
    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        if(inputLevelBars[static_cast<size_t>(channel)] == nullptr
           || outputLevelBars[static_cast<size_t>(channel)] == nullptr
           || confidenceBars[static_cast<size_t>(channel)] == nullptr) {
            return;
        }
    }

    auto bounds = getLocalBounds();
    phaseAssistComparisonBounds = {};
    adaptiveFirComparisonBounds = {};
    adaptiveFirTelemetryBounds = {};
    correlationMeterBounds = {};
    channelSectionBounds = {};
    channelTableHeaderBounds = {};
    overviewTopMetricBounds.fill({});
    overviewStageBounds.fill({});
    channelHeaderColumnBounds.fill({});

    headerBounds = bounds.removeFromTop(82);
    controlsCardBounds = bounds.removeFromLeft(324);
    overviewCardBounds = bounds.removeFromTop(236);
    channelSectionBounds = bounds;
    channelTableHeaderBounds = channelSectionBounds.removeFromTop(34);
    controlsViewport.setBounds(controlsCardBounds.reduced(14, 12));
    channelViewport.setBounds(channelSectionBounds);

    auto headerArea = headerBounds.reduced(16, 12);
    auto logoLane = headerArea.removeFromLeft(64);
    logoBounds = juce::Rectangle<int>(logoLane.getCentreX() - 26, logoLane.getCentreY() - 26, 52, 52);
    headerArea.removeFromLeft(12);
    auto titleArea = headerArea.removeFromLeft(std::min(424, headerArea.getWidth()));
    titleLabel.setBounds(titleArea.removeFromTop(30));
    subtitleLabel.setBounds(titleArea.removeFromTop(18));

    presetAreaBounds = headerArea;
    auto presetInner = presetAreaBounds.reduced(0, 4);
    presetHeaderLabel.setBounds({});
    auto presetRow = juce::Rectangle<int>(presetInner.getRight() - 368, presetInner.getCentreY() - 14, 368, 28)
                         .withTrimmedLeft(std::max(0, 368 - presetInner.getWidth()));
    appearanceToggleButton.setBounds(presetRow.removeFromRight(64));
    presetRow.removeFromRight(8);
    presetNextButton.setBounds(presetRow.removeFromRight(28));
    presetRow.removeFromRight(6);
    presetPreviousButton.setBounds(presetRow.removeFromRight(28));
    presetRow.removeFromRight(6);
    presetBox.setBounds(presetRow);

    const auto visibleChannelCount = getVisibleChannelCount();

    for(auto& channelBounds : channelCardBounds) {
        channelBounds = {};
    }
    for(auto& meterBounds : channelCorrelationMeterBounds) {
        meterBounds = {};
    }

    const auto controlsViewportWidth =
        std::max(1, controlsViewport.getWidth() - controlsViewport.getScrollBarThickness() - 2);
    auto controlsBounds = juce::Rectangle<int>(0, 0, controlsViewportWidth, 700).reduced(4, 2);
    const auto layoutStackedRow = [&controlsBounds](juce::Label& label, juce::Component& component, int controlHeight) {
        auto row = controlsBounds.removeFromTop(42);
        label.setBounds(row.removeFromTop(16));
        row.removeFromTop(4);
        component.setBounds(row.removeFromTop(controlHeight));
        controlsBounds.removeFromTop(4);
    };
    const auto layoutInlineRow =
        [&controlsBounds](juce::Label& label, juce::Component& component, int controlWidth, int rowHeight = 46) {
            auto row = controlsBounds.removeFromTop(rowHeight);
            auto controlBounds = row.removeFromRight(std::min(controlWidth, row.getWidth()));
            row.removeFromRight(8);
            label.setBounds(row);
            component.setBounds(controlBounds);
            controlsBounds.removeFromTop(4);
        };

    controlsHeaderLabel.setBounds(controlsBounds.removeFromTop(26));
    controlsBounds.removeFromTop(8);
    compensationToggle.setBounds(controlsBounds.removeFromTop(24));
    controlsBounds.removeFromTop(8);
    layoutStackedRow(referenceChannelLabel, referenceChannelBox, 28);
    layoutStackedRow(analysisWindowLabel, analysisWindowBox, 28);
    layoutStackedRow(maxRangeLabel, maxRangeValueLabel, 26);
    layoutInlineRow(analysisThresholdLabel, analysisThresholdSlider, 182, 46);
    layoutInlineRow(minimumConfidenceLabel, minimumConfidenceSlider, 182, 46);
    minimumConfidenceGuideLabel.setBounds({});
    layoutInlineRow(framesPerSecondLabel, framesPerSecondBox, 168, 28);
    layoutInlineRow(phaseAssistLabel, phaseAssistBox, 168, 28);
    layoutInlineRow(adaptiveFirModeLabel, adaptiveFirModeBox, 168, 28);
    layoutInlineRow(adaptiveFirTapsLabel, adaptiveFirTapsBox, 168, 28);
    layoutInlineRow(adaptiveFirMixLabel, adaptiveFirMixSlider, 182, 46);
    layoutInlineRow(adaptiveFirIntensityLabel, adaptiveFirIntensitySlider, 182, 46);
    controlsBounds.removeFromTop(4);
    helpHeaderLabel.setBounds(controlsBounds.removeFromTop(16));
    controlsBounds.removeFromTop(4);
    helpValueLabel.setBounds(controlsBounds.removeFromTop(94));
    controlsBounds.removeFromTop(6);
    openUserGuideButton.setBounds(controlsBounds.removeFromTop(30));

    const auto controlsContentHeight = std::max(controlsViewport.getHeight(), openUserGuideButton.getBottom() + 8);
    if(controlsViewportContent != nullptr) {
        controlsViewportContent->setBounds(0, 0, controlsViewportWidth, controlsContentHeight);
    }

    auto overviewBounds = overviewCardBounds.reduced(16, 14);
    overviewHeaderLabel.setBounds({});

    auto metricsRowBounds = overviewBounds.removeFromTop(96);
    overviewTopMetricBounds = splitHorizontalByWeights(metricsRowBounds, std::array<int, 6> {14, 16, 14, 20, 15, 21});
    overviewBounds.removeFromTop(10);
    overviewStageBounds = splitHorizontalByWeights(overviewBounds, std::array<int, 2> {1, 1});

    const auto layoutMetricCell = [](juce::Rectangle<int> cell,
                                     juce::Label& metricTitleLabel,
                                     juce::Component& primaryValue,
                                     juce::Component* secondaryValue = nullptr,
                                     int primaryHeight = 24,
                                     int secondaryHeight = 18,
                                     int leftInset = 0) {
        auto content = cell.reduced(10, 8);
        metricTitleLabel.setBounds(content.removeFromTop(18));
        content.removeFromTop(6);
        auto valueBounds = content.removeFromTop(primaryHeight);
        primaryValue.setBounds(valueBounds.withTrimmedLeft(leftInset));

        if(secondaryValue != nullptr) {
            content.removeFromTop(2);
            secondaryValue->setBounds(content.removeFromTop(secondaryHeight).withTrimmedLeft(leftInset));
        }
    };

    layoutMetricCell(overviewTopMetricBounds[0], statusTitleLabel, statusLabel, nullptr, 24, 0, 18);
    layoutMetricCell(overviewTopMetricBounds[1], addedDelayTitleLabel, addedDelayValueLabel, nullptr, 44, 0, 18);
    layoutMetricCell(overviewTopMetricBounds[2], outputSkewTitleLabel, outputSkewValueLabel, nullptr, 38, 0, 18);
    layoutMetricCell(overviewTopMetricBounds[3], polarityStateTitleLabel, polarityStateValueLabel, nullptr, 38, 0, 18);
    layoutMetricCell(
        overviewTopMetricBounds[4], weakestPathTitleLabel, weakestPathValueLabel, &weakestPathDetailLabel, 20, 18, 18);

    {
        auto cell = overviewTopMetricBounds[5].reduced(10, 8);
        auto headerRow = cell.removeFromTop(18);
        correlationValueLabel.setBounds(headerRow.removeFromRight(56));
        headerRow.removeFromRight(8);
        correlationTitleLabel.setBounds(headerRow);
        cell.removeFromTop(12);
        correlationMeterBounds = cell.removeFromTop(6);
    }

    {
        auto stage = overviewStageBounds[0].reduced(10, 8);
        analysisStateTitleLabel.setBounds(stage.removeFromTop(18));
        stage.removeFromTop(6);
        analysisStateValueLabel.setBounds(stage.removeFromTop(48));
        stage.removeFromTop(6);
        phaseAssistComparisonBounds = stage.removeFromTop(18);
    }
    {
        auto stage = overviewStageBounds[1].reduced(10, 8);
        sampleRateTitleLabel.setBounds(stage.removeFromTop(18));
        stage.removeFromTop(6);
        sampleRateValueLabel.setBounds(stage.removeFromTop(48));
        stage.removeFromTop(6);
        adaptiveFirComparisonBounds = stage.removeFromTop(18);
        stage.removeFromTop(8);
        adaptiveFirTelemetryBounds = stage.removeFromTop(24);
    }

    const auto channelHeaderInner = channelTableHeaderBounds.reduced(10, 6);
    channelHeaderColumnBounds = splitHorizontalByWeights(channelHeaderInner, channelColumnWeights);

    constexpr int channelGap = 0;
    constexpr int channelCardHeight = 120;
    const auto channelViewportWidth =
        std::max(1, channelViewport.getWidth() - channelViewport.getScrollBarThickness() - 2);
    auto nextChannelY = 0;

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        const auto isVisible = channel < visibleChannelCount;
        setChannelCardVisible(channel, isVisible);

        if(! isVisible) {
            continue;
        }

        channelCardBounds[static_cast<size_t>(channel)] =
            juce::Rectangle<int>(0, nextChannelY, channelViewportWidth, channelCardHeight);
        nextChannelY += channelCardHeight + channelGap;
    }

    const auto channelContentHeight = std::max(channelViewport.getHeight(), std::max(0, nextChannelY - channelGap));
    if(channelViewportContent != nullptr) {
        channelViewportContent->setBounds(0, 0, channelViewportWidth, channelContentHeight);
    }

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        channelCorrelationMeterBounds[static_cast<size_t>(channel)] = {};

        if(channel >= visibleChannelCount || channelCardBounds[static_cast<size_t>(channel)].isEmpty()) {
            continue;
        }

        auto rowBounds = channelCardBounds[static_cast<size_t>(channel)].reduced(8, 8);
        auto columns = splitHorizontalByWeights(rowBounds, channelColumnWeights);

        channelNumberLabels[static_cast<size_t>(channel)].setBounds(columns[0].reduced(2, 4));

        auto channelBounds = columns[1].reduced(4, 6);
        auto channelHeaderRow = channelBounds.removeFromTop(22);
        channelTitleLabels[static_cast<size_t>(channel)].setBounds(channelHeaderRow);
        channelBounds.removeFromTop(3);
        channelRoleLabels[static_cast<size_t>(channel)].setBounds(channelBounds.removeFromTop(16));
        channelBounds.removeFromTop(4);
        auto alignBounds = channelBounds.removeFromTop(20);
        channelAlignmentButtons[static_cast<size_t>(channel)].setBounds(
            alignBounds.removeFromLeft(std::min(114, alignBounds.getWidth())));

        auto gainBounds = columns[2].reduced(2, 6);
        channelGainLabels[static_cast<size_t>(channel)].setBounds({});
        const auto gainKnobSize = std::min({gainBounds.getWidth(), gainBounds.getHeight() - 16, 46});
        channelGainSliders[static_cast<size_t>(channel)].setBounds(juce::Rectangle<int>(
            gainBounds.getCentreX() - (gainKnobSize / 2), gainBounds.getY(), gainKnobSize, gainKnobSize + 16));

        lagValueLabels[static_cast<size_t>(channel)].setBounds(columns[3].reduced(6, 8));
        targetDelayValueLabels[static_cast<size_t>(channel)].setBounds(columns[4].reduced(6, 10));
        appliedDelayValueLabels[static_cast<size_t>(channel)].setBounds(columns[5].reduced(6, 10));

        auto inputBounds = columns[6].reduced(6, 6);
        inputLevelValueLabels[static_cast<size_t>(channel)].setBounds(inputBounds.removeFromTop(16));
        inputBounds.removeFromTop(6);
        const auto inputMeterWidth = std::min(channelMeterWidth, inputBounds.getWidth());
        inputLevelBars[static_cast<size_t>(channel)]->setBounds(
            juce::Rectangle<int>(inputBounds.getRight() - inputMeterWidth,
                                 inputBounds.getY(),
                                 inputMeterWidth,
                                 std::max(24, inputBounds.getHeight())));

        auto outputBounds = columns[7].reduced(6, 6);
        outputLevelValueLabels[static_cast<size_t>(channel)].setBounds(outputBounds.removeFromTop(16));
        outputBounds.removeFromTop(6);
        const auto outputMeterWidth = std::min(channelMeterWidth, outputBounds.getWidth());
        outputLevelBars[static_cast<size_t>(channel)]->setBounds(
            juce::Rectangle<int>(outputBounds.getRight() - outputMeterWidth,
                                 outputBounds.getY(),
                                 outputMeterWidth,
                                 std::max(24, outputBounds.getHeight())));

        auto confidenceBounds = columns[8].reduced(6, 6);
        confidenceValueLabels[static_cast<size_t>(channel)].setBounds(confidenceBounds.removeFromTop(16));
        confidenceBounds.removeFromTop(6);
        const auto confidenceMeterWidth = std::min(channelMeterWidth, confidenceBounds.getWidth());
        confidenceBars[static_cast<size_t>(channel)]->setBounds(
            juce::Rectangle<int>(confidenceBounds.getRight() - confidenceMeterWidth,
                                 confidenceBounds.getY(),
                                 confidenceMeterWidth,
                                 std::max(24, confidenceBounds.getHeight())));

        auto polarityBounds = columns[9].reduced(6, 6);
        polarityValueLabels[static_cast<size_t>(channel)].setBounds(polarityBounds.removeFromTop(16));
        polarityBounds.removeFromTop(8);
        const auto polarityButtonSize =
            std::min(channelPolarityButtonSize, std::min(polarityBounds.getWidth(), polarityBounds.getHeight()));
        polarityInvertButtons[static_cast<size_t>(channel)].setBounds(
            juce::Rectangle<int>(polarityBounds.getCentreX() - (polarityButtonSize / 2),
                                 polarityBounds.getY(),
                                 polarityButtonSize,
                                 polarityButtonSize));

        auto correlationBounds = columns[10].reduced(6, 6);
        channelCorrelationValueLabels[static_cast<size_t>(channel)].setBounds(correlationBounds.removeFromTop(16));
        correlationBounds.removeFromTop(8);
        channelCorrelationMeterBounds[static_cast<size_t>(channel)] = correlationBounds.removeFromTop(5);
    }

    if(channelViewportContent != nullptr) {
        channelViewportContent->repaint();
    }
}

} // namespace didi_compensate
