#include "DidiCompensate/editor/EditorAnalysisPanelComponent.h"

#include <algorithm>

namespace didi_compensate::editor_sections {
EditorAnalysisPanelComponent::EditorAnalysisPanelComponent()
{
    setComponentID("analysis-panel");
    setOpaque(false);

    addAndMakeVisible(controlsHeaderLabel);
    addAndMakeVisible(compensationToggle);
    addAndMakeVisible(referenceChannelLabel);
    addAndMakeVisible(referenceChannelBox);
    addAndMakeVisible(phaseAssistLabel);
    addAndMakeVisible(phaseAssistBox);
    addAndMakeVisible(adaptiveFirModeLabel);
    addAndMakeVisible(adaptiveFirModeBox);
    addAndMakeVisible(analysisWindowLabel);
    addAndMakeVisible(analysisWindowBox);
    addAndMakeVisible(adaptiveFirTapsLabel);
    addAndMakeVisible(adaptiveFirTapsBox);
    addAndMakeVisible(framesPerSecondLabel);
    addAndMakeVisible(framesPerSecondBox);
    addAndMakeVisible(analysisThresholdLabel);
    addAndMakeVisible(analysisThresholdSlider);
    addAndMakeVisible(minimumConfidenceLabel);
    addAndMakeVisible(minimumConfidenceSlider);
    addAndMakeVisible(adaptiveFirMixLabel);
    addAndMakeVisible(adaptiveFirMixSlider);
    addAndMakeVisible(adaptiveFirIntensityLabel);
    addAndMakeVisible(adaptiveFirIntensitySlider);
    addAndMakeVisible(maxRangeLabel);
    addAndMakeVisible(maxRangeValueLabel);
    addAndMakeVisible(helpHeaderLabel);
    addAndMakeVisible(helpValueLabel);
    addAndMakeVisible(openUserGuideButton);
}

void EditorAnalysisPanelComponent::resized()
{
    auto controlsBounds = getLocalBounds().reduced(4, 2);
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
}

int EditorAnalysisPanelComponent::getPreferredContentHeight() const noexcept
{
    return std::max(minimumContentHeight, openUserGuideButton.getBottom() + 8);
}
} // namespace didi_compensate::editor_sections
