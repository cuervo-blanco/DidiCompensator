#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <utility>
#include <vector>

namespace didi_compensator::editor {
class HoverHelp final
{
public:
    void registerTarget(juce::Component& component, juce::String key);
    void resetToDefault();
    [[nodiscard]] auto refreshDisplayedText() -> bool;
    [[nodiscard]] auto displayedText() const noexcept -> const juce::String&;

private:
    [[nodiscard]] auto resolveCurrentText() const -> juce::String;

    std::vector<std::pair<juce::Component*, juce::String>> entries;
    juce::String currentText;
};
} // namespace didi_compensator::editor
