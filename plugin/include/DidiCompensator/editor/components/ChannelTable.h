#pragma once

#include "DidiCompensator/editor/components/ChannelRow.h"
#include "DidiCompensator/processing/Options.h"

#include <juce_gui_extra/juce_gui_extra.h>

#include <array>
#include <memory>

namespace didi_compensator::editor::components {
class ChannelTable final : public juce::Component
{
public:
    static constexpr int channelDisplayCount = processing::maximumSupportedChannelCount;

    ChannelTable();

    void applyTheme();
    void refreshStaticText();
    void registerHelpTargets(const ChannelRow::HelpRegistrar& registerHelp);
    void setVisibleChannelCount(int count);
    [[nodiscard]] auto isVerticallyScrollable() const noexcept -> bool;
    void useMouseWheelMoveIfNeeded(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel);

    [[nodiscard]] auto rowAt(int channel) -> ChannelRow&;
    [[nodiscard]] auto rowAt(int channel) const -> const ChannelRow&;

    void resized() override;
    void paint(juce::Graphics& g) override;

private:
    juce::Viewport bodyViewport;
    std::unique_ptr<juce::Component> bodyContent;
    std::array<std::unique_ptr<ChannelRow>, channelDisplayCount> rows;
    std::array<juce::Rectangle<int>, 11> headerColumnBounds {};
    int visibleChannelCount {2};
};
} // namespace didi_compensator::editor::components
