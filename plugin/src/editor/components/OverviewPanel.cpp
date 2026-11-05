#include "DidiCompensator/editor/components/OverviewPanel.h"

#include "DidiCompensator/editor/EditorDrawing.h"
#include "DidiCompensator/editor/EditorTheme.h"

namespace didi_compensator::editor::components {
using namespace plugin_editor;

namespace {
    void configureLabel(juce::Label& label, float fontHeight, bool bold = false)
    {
        auto font = label.getFont().withHeight(fontHeight);
        label.setFont(bold ? font.boldened() : font);
        label.setJustificationType(juce::Justification::centredLeft);
    }
} // namespace

OverviewPanel::OverviewPanel()
{
    setComponentID("overview-panel");
    setOpaque(false);

    addAndMakeVisible(statusTitle);
    addAndMakeVisible(statusValue);
    addAndMakeVisible(addedDelayTitle);
    addAndMakeVisible(addedDelayValue);
    addAndMakeVisible(outputSkewTitle);
    addAndMakeVisible(outputSkewValue);
    addAndMakeVisible(phaseAssistTitle);
    addAndMakeVisible(phaseAssistValue);
    addAndMakeVisible(adaptiveFirTitle);
    addAndMakeVisible(adaptiveFirValue);
    addAndMakeVisible(polaritySummaryTitle);
    addAndMakeVisible(polaritySummaryValue);
    addAndMakeVisible(weakestPathTitle);
    addAndMakeVisible(weakestPathValue);
    addAndMakeVisible(weakestPathDetail);
    addAndMakeVisible(correlationTitle);
    addAndMakeVisible(correlationValue);

    configureLabel(statusTitle, fieldLabelFontHeight, true);
    configureLabel(statusValue, fieldLabelFontHeight, true);
    statusValue.setJustificationType(juce::Justification::centredLeft);

    configureLabel(addedDelayTitle, fieldLabelFontHeight, true);
    configureLabel(addedDelayValue, 19.0f);
    addedDelayValue.setJustificationType(juce::Justification::topLeft);
    addedDelayValue.setMinimumHorizontalScale(0.8f);

    configureLabel(outputSkewTitle, fieldLabelFontHeight, true);
    configureLabel(outputSkewValue, 14.0f);
    outputSkewValue.setJustificationType(juce::Justification::topLeft);
    outputSkewValue.setMinimumHorizontalScale(0.8f);

    configureLabel(phaseAssistTitle, fieldLabelFontHeight, true);
    configureLabel(phaseAssistValue, 13.5f);
    phaseAssistValue.setMinimumHorizontalScale(0.72f);

    configureLabel(adaptiveFirTitle, fieldLabelFontHeight, true);
    configureLabel(adaptiveFirValue, 13.5f);
    adaptiveFirValue.setMinimumHorizontalScale(0.72f);

    configureLabel(polaritySummaryTitle, fieldLabelFontHeight, true);
    configureLabel(polaritySummaryValue, 15.0f);
    polaritySummaryValue.setJustificationType(juce::Justification::topLeft);
    polaritySummaryValue.setMinimumHorizontalScale(0.72f);

    configureLabel(weakestPathTitle, fieldLabelFontHeight, true);
    configureLabel(weakestPathValue, 15.0f);
    weakestPathValue.setJustificationType(juce::Justification::topLeft);
    weakestPathValue.setMinimumHorizontalScale(0.72f);
    configureLabel(weakestPathDetail, 12.5f);
    weakestPathDetail.setJustificationType(juce::Justification::topLeft);
    weakestPathDetail.setMinimumHorizontalScale(0.72f);

    configureLabel(correlationTitle, fieldLabelFontHeight, true);
    configureLabel(correlationValue, 15.0f);
    correlationValue.setJustificationType(juce::Justification::centredRight);
}

void OverviewPanel::applyTheme()
{
    const ScopedTheme theme(*this);
    const auto setPrimary = [](juce::Label& label) { label.setColour(juce::Label::textColourId, textPrimaryColour()); };
    const auto setSecondary = [](juce::Label& label) {
        label.setColour(juce::Label::textColourId, textSecondaryColour());
    };

    setPrimary(statusTitle);
    setPrimary(addedDelayTitle);
    setPrimary(outputSkewTitle);
    setPrimary(phaseAssistTitle);
    setPrimary(adaptiveFirTitle);
    setPrimary(polaritySummaryTitle);
    setPrimary(weakestPathTitle);
    setPrimary(correlationTitle);
    setPrimary(weakestPathValue);
    setSecondary(statusValue);
    setSecondary(addedDelayValue);
    setSecondary(outputSkewValue);
    setSecondary(phaseAssistValue);
    setSecondary(adaptiveFirValue);
    setSecondary(polaritySummaryValue);
    setSecondary(weakestPathDetail);
    setSecondary(correlationValue);
}

void OverviewPanel::refreshStaticText()
{
    statusTitle.setText(TRANS("Status"), juce::dontSendNotification);
    addedDelayTitle.setText(TRANS("Added delay"), juce::dontSendNotification);
    outputSkewTitle.setText(TRANS("Output skew"), juce::dontSendNotification);
    phaseAssistTitle.setText(TRANS("Phase Assist"), juce::dontSendNotification);
    adaptiveFirTitle.setText(TRANS("Adaptive FIR"), juce::dontSendNotification);
    polaritySummaryTitle.setText(TRANS("Polarity summary"), juce::dontSendNotification);
    weakestPathTitle.setText(TRANS("Weakest path"), juce::dontSendNotification);
    correlationTitle.setText(TRANS("Overall correlation (post)"), juce::dontSendNotification);
}

void OverviewPanel::setState(const OverviewPanelState& newState)
{
    const ScopedTheme theme(*this);
    state = newState;
    statusValue.setText(state.statusText, juce::dontSendNotification);
    statusValue.setColour(juce::Label::textColourId, state.statusColour);
    addedDelayValue.setText(state.addedDelayText, juce::dontSendNotification);
    outputSkewValue.setText(state.outputSkewText, juce::dontSendNotification);
    phaseAssistValue.setText({}, juce::dontSendNotification);
    adaptiveFirValue.setText({}, juce::dontSendNotification);
    polaritySummaryValue.setText(state.polaritySummaryText, juce::dontSendNotification);
    polaritySummaryValue.setColour(juce::Label::textColourId, state.polaritySummaryColour);
    weakestPathValue.setText(state.weakestPathValueText, juce::dontSendNotification);
    weakestPathDetail.setText(state.weakestPathDetailText, juce::dontSendNotification);
    correlationValue.setText(state.correlationValueText, juce::dontSendNotification);
    correlationValue.setColour(juce::Label::textColourId, state.correlationValueColour);
    repaint();
}

void OverviewPanel::registerHelpTargets(const HelpRegistrar& registerHelp)
{
    registerHelp(statusValue, "help.compensation");
    registerHelp(statusTitle, "help.compensation");
    registerHelp(phaseAssistTitle, "help.phaseAssist.status");
    registerHelp(phaseAssistValue, "help.phaseAssist.status");
    registerHelp(addedDelayTitle, "help.addedDelay");
    registerHelp(addedDelayValue, "help.addedDelay");
    registerHelp(outputSkewTitle, "help.outputSkew");
    registerHelp(outputSkewValue, "help.outputSkew");
    registerHelp(adaptiveFirTitle, "help.adaptiveFir.status");
    registerHelp(adaptiveFirValue, "help.adaptiveFir.status");
    registerHelp(weakestPathTitle, "help.correlationSummary");
    registerHelp(weakestPathValue, "help.correlationSummary");
    registerHelp(weakestPathDetail, "help.correlationSummary");
    registerHelp(correlationTitle, "help.correlationSummary");
    registerHelp(correlationValue, "help.correlationSummary");
    // Registered last so the titles show the overview explanation.
    registerHelp(statusTitle, "help.overview");
    registerHelp(addedDelayTitle, "help.overview");
    registerHelp(outputSkewTitle, "help.overview");
    registerHelp(polaritySummaryTitle, "help.overview");
    registerHelp(weakestPathTitle, "help.overview");
    registerHelp(correlationTitle, "help.overview");
}

void OverviewPanel::resized()
{
    auto overviewBounds = getLocalBounds().reduced(16, 14);
    auto metricsRowBounds = overviewBounds.removeFromTop(96);
    topMetricBounds = splitHorizontalByWeights(metricsRowBounds, std::array<int, 6> {14, 16, 14, 20, 15, 21});
    overviewBounds.removeFromTop(10);
    stageBounds = splitHorizontalByWeights(overviewBounds, std::array<int, 2> {1, 1});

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

    layoutMetricCell(topMetricBounds[0], statusTitle, statusValue, nullptr, 24, 0, 18);
    layoutMetricCell(topMetricBounds[1], addedDelayTitle, addedDelayValue, nullptr, 44, 0, 18);
    layoutMetricCell(topMetricBounds[2], outputSkewTitle, outputSkewValue, nullptr, 38, 0, 18);
    layoutMetricCell(topMetricBounds[3], polaritySummaryTitle, polaritySummaryValue, nullptr, 38, 0, 18);
    layoutMetricCell(topMetricBounds[4], weakestPathTitle, weakestPathValue, &weakestPathDetail, 20, 18, 18);

    {
        auto cell = topMetricBounds[5].reduced(10, 8);
        auto headerRow = cell.removeFromTop(18);
        correlationValue.setBounds(headerRow.removeFromRight(56));
        headerRow.removeFromRight(8);
        correlationTitle.setBounds(headerRow);
        cell.removeFromTop(12);
        correlationMeterBounds = cell.removeFromTop(6);
    }

    {
        auto stage = stageBounds[0].reduced(10, 8);
        phaseAssistTitle.setBounds(stage.removeFromTop(18));
        stage.removeFromTop(6);
        phaseAssistValue.setBounds(stage.removeFromTop(48));
        stage.removeFromTop(6);
        phaseAssistComparisonBounds = stage.removeFromTop(18);
    }
    {
        auto stage = stageBounds[1].reduced(10, 8);
        adaptiveFirTitle.setBounds(stage.removeFromTop(18));
        stage.removeFromTop(6);
        adaptiveFirValue.setBounds(stage.removeFromTop(48));
        stage.removeFromTop(6);
        adaptiveFirComparisonBounds = stage.removeFromTop(18);
        stage.removeFromTop(8);
        adaptiveFirTelemetryBounds = stage.removeFromTop(24);
    }
}

void OverviewPanel::paint(juce::Graphics& g)
{
    const ScopedTheme theme(*this);
    g.setColour(controlOutlineColour().withAlpha(0.22f));
    for(size_t index = 1; index < topMetricBounds.size(); ++index) {
        const auto x = static_cast<float>(topMetricBounds[index].getX());
        g.drawLine(x,
                   static_cast<float>(topMetricBounds[index].getY()),
                   x,
                   static_cast<float>(topMetricBounds[index].getBottom()),
                   1.0f);
    }
    for(size_t index = 1; index < stageBounds.size(); ++index) {
        const auto x = static_cast<float>(stageBounds[index].getX());
        g.drawLine(x,
                   static_cast<float>(stageBounds[index].getY()),
                   x,
                   static_cast<float>(stageBounds[index].getBottom()),
                   1.0f);
    }

    const auto statusBounds = statusValue.getBounds().toFloat();
    if(statusBounds.getWidth() > 0.0f && statusBounds.getHeight() > 0.0f) {
        const auto circleDiameter = std::min(10.0f, statusBounds.getHeight() - 4.0f);
        const auto circleY = statusBounds.getCentreY() - (circleDiameter * 0.5f);
        const auto circleX = statusBounds.getX() - circleDiameter - 6.0f;
        g.setColour(state.statusColour);
        g.fillEllipse(circleX, circleY, circleDiameter, circleDiameter);
    }

    drawStageComparisonReadout(g,
                               phaseAssistValue.getBounds(),
                               state.phaseAssist.displayedBefore,
                               state.phaseAssist.displayedAfter,
                               state.phaseAssist.available,
                               state.phaseAssist.accentColour);
    drawComparisonLane(g,
                       phaseAssistComparisonBounds,
                       state.phaseAssist.smoothedBefore,
                       state.phaseAssist.smoothedAfter,
                       state.phaseAssist.available,
                       state.phaseAssist.accentColour);
    drawStageComparisonReadout(g,
                               adaptiveFirValue.getBounds(),
                               state.adaptiveFir.displayedBefore,
                               state.adaptiveFir.displayedAfter,
                               state.adaptiveFir.available,
                               state.adaptiveFir.accentColour);
    drawComparisonLane(g,
                       adaptiveFirComparisonBounds,
                       state.adaptiveFir.smoothedBefore,
                       state.adaptiveFir.smoothedAfter,
                       state.adaptiveFir.available,
                       state.adaptiveFir.accentColour);

    if(! adaptiveFirTelemetryBounds.isEmpty()) {
        auto telemetryBounds = adaptiveFirTelemetryBounds;
        constexpr auto gap = 8;
        const auto sectionWidth = std::max(1, (telemetryBounds.getWidth() - gap) / 2);
        auto learningBounds = telemetryBounds.removeFromLeft(sectionWidth);
        telemetryBounds.removeFromLeft(gap);

        drawMetricChip(g,
                       learningBounds,
                       state.adaptiveLearning.label,
                       state.adaptiveLearning.valueText,
                       state.adaptiveLearning.progress,
                       state.adaptiveLearning.accentColour);
        drawMetricChip(g,
                       telemetryBounds,
                       state.adaptiveSettled.label,
                       state.adaptiveSettled.valueText,
                       state.adaptiveSettled.progress,
                       state.adaptiveSettled.accentColour);
    }

    if(! correlationMeterBounds.isEmpty()) {
        auto meterBounds = correlationMeterBounds.reduced(6, 0);
        const auto trackBounds = meterBounds.removeFromTop(24);
        const auto labelBounds = meterBounds;
        drawCorrelationMeter(
            g, trackBounds, state.smoothedCorrelationDisplay, state.correlationAvailable, textPrimaryColour());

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
}

auto OverviewPanel::statusTitleLabel() noexcept -> juce::Label&
{
    return statusTitle;
}
auto OverviewPanel::statusValueLabel() noexcept -> juce::Label&
{
    return statusValue;
}
auto OverviewPanel::addedDelayTitleLabel() noexcept -> juce::Label&
{
    return addedDelayTitle;
}
auto OverviewPanel::addedDelayValueLabel() noexcept -> juce::Label&
{
    return addedDelayValue;
}
auto OverviewPanel::outputSkewTitleLabel() noexcept -> juce::Label&
{
    return outputSkewTitle;
}
auto OverviewPanel::outputSkewValueLabel() noexcept -> juce::Label&
{
    return outputSkewValue;
}
auto OverviewPanel::phaseAssistTitleLabel() noexcept -> juce::Label&
{
    return phaseAssistTitle;
}
auto OverviewPanel::phaseAssistValueLabel() noexcept -> juce::Label&
{
    return phaseAssistValue;
}
auto OverviewPanel::adaptiveFirTitleLabel() noexcept -> juce::Label&
{
    return adaptiveFirTitle;
}
auto OverviewPanel::adaptiveFirValueLabel() noexcept -> juce::Label&
{
    return adaptiveFirValue;
}
auto OverviewPanel::polaritySummaryTitleLabel() noexcept -> juce::Label&
{
    return polaritySummaryTitle;
}
auto OverviewPanel::polaritySummaryValueLabel() noexcept -> juce::Label&
{
    return polaritySummaryValue;
}
auto OverviewPanel::weakestPathTitleLabel() noexcept -> juce::Label&
{
    return weakestPathTitle;
}
auto OverviewPanel::weakestPathValueLabel() noexcept -> juce::Label&
{
    return weakestPathValue;
}
auto OverviewPanel::weakestPathDetailLabel() noexcept -> juce::Label&
{
    return weakestPathDetail;
}
auto OverviewPanel::correlationTitleLabel() noexcept -> juce::Label&
{
    return correlationTitle;
}
auto OverviewPanel::correlationValueLabel() noexcept -> juce::Label&
{
    return correlationValue;
}
} // namespace didi_compensator::editor::components
