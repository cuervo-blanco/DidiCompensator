#pragma once

#include "DidiCompensator/editor/EditorDrawing.h"
#include "DidiCompensator/editor/EditorTheme.h"

namespace didi_compensator::plugin_editor {
[[nodiscard]] auto getDefaultHelpText() -> juce::String;
[[nodiscard]] auto translateHelpKey(const juce::String& key) -> juce::String;
[[nodiscard]] auto createBundledUserGuideFile() -> juce::File;
} // namespace didi_compensator::plugin_editor
