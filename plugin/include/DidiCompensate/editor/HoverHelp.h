#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <utility>
#include <vector>

namespace didi_compensate::editor {
class HoverHelp final
{
public:
    void registerTarget(juce::Component& component, juce::String key);
    void resetToDefault();
    [[nodiscard]] bool refreshDisplayedText();
    [[nodiscard]] const juce::String& displayedText() const noexcept;

private:
    [[nodiscard]] juce::String resolveCurrentText() const;

    std::vector<std::pair<juce::Component*, juce::String>> entries;
    juce::String currentText;
};
} // namespace didi_compensate::editor
