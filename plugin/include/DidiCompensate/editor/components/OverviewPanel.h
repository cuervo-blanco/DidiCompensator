#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include <array>

namespace didi_compensate::editor::components {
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
    OverviewPanel();

    void applyTheme();
    void refreshStaticText();
    void setState(const OverviewPanelState& newState);

    void resized() override;
    void paint(juce::Graphics& g) override;

    juce::Label& statusTitleLabel() noexcept;
    juce::Label& statusValueLabel() noexcept;
    juce::Label& addedDelayTitleLabel() noexcept;
    juce::Label& addedDelayValueLabel() noexcept;
    juce::Label& outputSkewTitleLabel() noexcept;
    juce::Label& outputSkewValueLabel() noexcept;
    juce::Label& phaseAssistTitleLabel() noexcept;
    juce::Label& phaseAssistValueLabel() noexcept;
    juce::Label& adaptiveFirTitleLabel() noexcept;
    juce::Label& adaptiveFirValueLabel() noexcept;
    juce::Label& polaritySummaryTitleLabel() noexcept;
    juce::Label& polaritySummaryValueLabel() noexcept;
    juce::Label& weakestPathTitleLabel() noexcept;
    juce::Label& weakestPathValueLabel() noexcept;
    juce::Label& weakestPathDetailLabel() noexcept;
    juce::Label& correlationTitleLabel() noexcept;
    juce::Label& correlationValueLabel() noexcept;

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
} // namespace didi_compensate::editor::components
