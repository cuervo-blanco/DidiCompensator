#include "DidiCompensator/editor/components/ChannelTable.h"

#include "DidiCompensator/editor/EditorDrawing.h"
#include "DidiCompensator/editor/EditorTheme.h"

#include <algorithm>
#include <array>

namespace didi_compensator::editor::components {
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

ChannelTable::ChannelTable()
{
    setOpaque(false);
    setComponentID("channel-table");

    bodyContent = std::make_unique<juce::Component>();
    bodyContent->setOpaque(false);

    bodyViewport.setComponentID("channel-viewport");
    bodyViewport.setViewedComponent(bodyContent.get(), false);
    configureViewport(bodyViewport);
    addAndMakeVisible(bodyViewport);

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        auto row = std::make_unique<ChannelRow>(channel);
        bodyContent->addAndMakeVisible(*row);
        rows[static_cast<size_t>(channel)] = std::move(row);
    }
}

void ChannelTable::applyTheme()
{
    const ScopedTheme theme(*this);
    configureViewport(bodyViewport);
    for(auto& row : rows) {
        row->applyTheme();
    }

    repaint();
}

void ChannelTable::refreshStaticText()
{
    for(auto& row : rows) {
        row->refreshStaticText();
    }

    repaint();
}

void ChannelTable::registerHelpTargets(const ChannelRow::HelpRegistrar& registerHelp)
{
    for(auto& row : rows) {
        row->registerHelpTargets(registerHelp);
    }
}

void ChannelTable::setVisibleChannelCount(int count)
{
    visibleChannelCount = juce::jlimit(0, channelDisplayCount, count);

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        rows[static_cast<size_t>(channel)]->setVisible(channel < visibleChannelCount);
    }

    resized();
}

auto ChannelTable::isVerticallyScrollable() const noexcept -> bool
{
    return bodyContent != nullptr && bodyContent->getHeight() > bodyViewport.getHeight();
}

void ChannelTable::useMouseWheelMoveIfNeeded(const juce::MouseEvent& event, const juce::MouseWheelDetails& wheel)
{
    bodyViewport.useMouseWheelMoveIfNeeded(event, wheel);
}

auto ChannelTable::rowAt(int channel) -> ChannelRow&
{
    return *rows.at(static_cast<size_t>(channel));
}

auto ChannelTable::rowAt(int channel) const -> const ChannelRow&
{
    return *rows.at(static_cast<size_t>(channel));
}

void ChannelTable::resized()
{
    auto bounds = getLocalBounds();
    auto headerBounds = bounds.removeFromTop(34);
    bodyViewport.setBounds(bounds);

    const auto headerInner = headerBounds.reduced(10, 6);
    headerColumnBounds = splitHorizontalByWeights(headerInner, channelColumnWeights);

    constexpr int channelGap = 0;
    constexpr int channelCardHeight = 120;
    const auto viewportWidth = std::max(1, bodyViewport.getWidth() - bodyViewport.getScrollBarThickness() - 2);
    auto nextY = 0;

    for(int channel = 0; channel < channelDisplayCount; ++channel) {
        auto* row = rows[static_cast<size_t>(channel)].get();
        if(channel >= visibleChannelCount) {
            row->setBounds({});
            continue;
        }

        row->setBounds(0, nextY, viewportWidth, channelCardHeight);
        nextY += channelCardHeight + channelGap;
    }

    const auto contentHeight = std::max(bodyViewport.getHeight(), std::max(0, nextY - channelGap));
    bodyContent->setBounds(0, 0, viewportWidth, contentHeight);
}

void ChannelTable::paint(juce::Graphics& g)
{
    const ScopedTheme theme(*this);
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
    for(size_t index = 0; index < headerColumnBounds.size(); ++index) {
        const auto headerCell = headerColumnBounds[index];
        if(headerCell.isEmpty()) {
            continue;
        }

        const auto justification = index == 1 ? juce::Justification::centredLeft : juce::Justification::centred;
        g.drawText(juce::translate(channelHeaders[index]), headerCell, justification, false);
    }
}
} // namespace didi_compensator::editor::components
