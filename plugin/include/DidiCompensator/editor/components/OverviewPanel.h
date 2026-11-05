#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include <array>
#include <functional>

namespace didi_compensator::editor::components {
struct StageComparisonState {
    bool available {false};
    float smoothedBefore {0.0f};
    float smoothedAfter {0.0f};
    float displayedBefore {0.0f};
    float displayedAfter {0.0f};
    juce::Colour accentColour;
};

struct MetricChipState {
    juce::String label;
    juce::String valueText;
    double progress {0.0};
    juce::Colour accentColour;
};

struct OverviewPanelState {
    juce::String statusText;
    juce::Colour statusColour;
    juce::String addedDelayText;
    juce::String outputSkewText;
    juce::String polaritySummaryText;
    juce::Colour polaritySummaryColour;
    juce::String weakestPathValueText;
    juce::String weakestPathDetailText;
    juce::String correlationValueText;
    juce::Colour correlationValueColour;
    bool correlationAvailable {false};
    float smoothedCorrelationDisplay {0.0f};
    StageComparisonState phaseAssist;
    StageComparisonState adaptiveFir;
    MetricChipState adaptiveLearning;
    MetricChipState adaptiveSettled;
};

class OverviewPanel final : public juce::Component
{
public:
    using HelpRegistrar = std::function<void(juce::Component&, const juce::String&)>;

    OverviewPanel();

    void applyTheme();
    void refreshStaticText();
    void setState(const OverviewPanelState& newState);
    void registerHelpTargets(const HelpRegistrar& registerHelp);

    void resized() override;
    void paint(juce::Graphics& g) override;

    auto statusTitleLabel() noexcept -> juce::Label&;
    auto statusValueLabel() noexcept -> juce::Label&;
    auto addedDelayTitleLabel() noexcept -> juce::Label&;
    auto addedDelayValueLabel() noexcept -> juce::Label&;
    auto outputSkewTitleLabel() noexcept -> juce::Label&;
    auto outputSkewValueLabel() noexcept -> juce::Label&;
    auto phaseAssistTitleLabel() noexcept -> juce::Label&;
    auto phaseAssistValueLabel() noexcept -> juce::Label&;
    auto adaptiveFirTitleLabel() noexcept -> juce::Label&;
    auto adaptiveFirValueLabel() noexcept -> juce::Label&;
    auto polaritySummaryTitleLabel() noexcept -> juce::Label&;
    auto polaritySummaryValueLabel() noexcept -> juce::Label&;
    auto weakestPathTitleLabel() noexcept -> juce::Label&;
    auto weakestPathValueLabel() noexcept -> juce::Label&;
    auto weakestPathDetailLabel() noexcept -> juce::Label&;
    auto correlationTitleLabel() noexcept -> juce::Label&;
    auto correlationValueLabel() noexcept -> juce::Label&;

private:
    juce::Label statusTitle;
    juce::Label statusValue;
    juce::Label addedDelayTitle;
    juce::Label addedDelayValue;
    juce::Label outputSkewTitle;
    juce::Label outputSkewValue;
    juce::Label phaseAssistTitle;
    juce::Label phaseAssistValue;
    juce::Label adaptiveFirTitle;
    juce::Label adaptiveFirValue;
    juce::Label polaritySummaryTitle;
    juce::Label polaritySummaryValue;
    juce::Label weakestPathTitle;
    juce::Label weakestPathValue;
    juce::Label weakestPathDetail;
    juce::Label correlationTitle;
    juce::Label correlationValue;

    OverviewPanelState state;
    std::array<juce::Rectangle<int>, 6> topMetricBounds {};
    std::array<juce::Rectangle<int>, 2> stageBounds {};
    juce::Rectangle<int> correlationMeterBounds;
    juce::Rectangle<int> phaseAssistComparisonBounds;
    juce::Rectangle<int> adaptiveFirComparisonBounds;
    juce::Rectangle<int> adaptiveFirTelemetryBounds;
};
} // namespace didi_compensator::editor::components
