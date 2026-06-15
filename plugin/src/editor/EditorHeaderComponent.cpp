#include "DidiCompensate/editor/EditorHeaderComponent.h"

#include <algorithm>

namespace didi_compensate::editor_sections {
EditorHeaderComponent::EditorHeaderComponent()
{
    setComponentID("editor-header");
    setOpaque(false);

    addAndMakeVisible(titleLabel);
    addAndMakeVisible(subtitleLabel);
    addAndMakeVisible(presetBox);
    addAndMakeVisible(presetPreviousButton);
    addAndMakeVisible(presetNextButton);
    addAndMakeVisible(appearanceToggleButton);
}

void EditorHeaderComponent::resized()
{
    auto bounds = getLocalBounds();
    auto titleArea = bounds.removeFromLeft(std::min(424, bounds.getWidth()));
    titleLabel.setBounds(titleArea.removeFromTop(30));
    subtitleLabel.setBounds(titleArea.removeFromTop(18));

    auto presetInner = bounds.reduced(0, 4);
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
}
} // namespace didi_compensate::editor_sections
