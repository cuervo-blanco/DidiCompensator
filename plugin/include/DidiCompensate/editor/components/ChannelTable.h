#pragma once

#include "DidiCompensate/editor/components/ChannelRow.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <array>
#include <memory>

namespace didi_compensate::editor::components {
class ChannelTable final : public juce::Component
{
public:
    static constexpr int channelDisplayCount = 8;

    ChannelTable();

    void applyTheme();
    void refreshStaticText();
    void registerHelpTargets(const ChannelRow::HelpRegistrar& registerHelp);
    void setVisibleChannelCount(int count);
    [[nodiscard]] bool isVerticallyScrollable() const noexcept;
    void useMouseWheelMoveIfNeeded(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel);

    [[nodiscard]] ChannelRow& rowAt(int channel);
    [[nodiscard]] const ChannelRow& rowAt(int channel) const;

    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    juce::Viewport bodyViewport;
    std::unique_ptr<juce::Component> bodyContent;
    std::array<std::unique_ptr<ChannelRow>, channelDisplayCount> rows;
    std::array<juce::Rectangle<int>, 11> headerColumnBounds {};
    int visibleChannelCount {2};
};
} // namespace didi_compensate::editor::components
