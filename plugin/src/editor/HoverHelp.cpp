#include "DidiCompensator/editor/HoverHelp.h"

#include "EditorSupport.h"

namespace didi_compensator::editor {
using namespace plugin_editor;

void HoverHelp::registerTarget(juce::Component& component, juce::String key)
{
    entries.emplace_back(&component, std::move(key));
}

void HoverHelp::resetToDefault()
{
    currentText = getDefaultHelpText();
}

auto HoverHelp::refreshDisplayedText() -> bool
{
    const auto nextText = resolveCurrentText();
    if(nextText == currentText) {
        return false;
    }

    currentText = nextText;
    return true;
}

auto HoverHelp::displayedText() const noexcept -> const juce::String&
{
    return currentText;
}

auto HoverHelp::resolveCurrentText() const -> juce::String
{
    for(auto it = entries.rbegin(); it != entries.rend(); ++it) {
        if(it->first != nullptr && it->first->isShowing() && it->first->isMouseOver(true)) {
            return translateHelpKey(it->second);
        }
    }

    return getDefaultHelpText();
}
} // namespace didi_compensator::editor
