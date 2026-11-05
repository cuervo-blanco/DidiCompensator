#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include <span>
#include <utility>
#include <vector>

namespace didi_compensator::editor {
struct HelpText {
    const char* key;
    // Untranslated text; translation catalogs use it as their key.
    const char* english;
};

// Every help key the editor can show, including "help.default".
[[nodiscard]] auto helpTexts() noexcept -> std::span<const HelpText>;
// The current translation of a help key's text. Keys not in helpTexts() are translated as given.
[[nodiscard]] auto translateHelpKey(const juce::String& key) -> juce::String;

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
