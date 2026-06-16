#pragma once

#include "DidiCompensate/editor/EditorDrawing.h"
#include "DidiCompensate/editor/EditorTheme.h"

namespace didi_compensate::plugin_editor {
[[nodiscard]] auto getInvertChannelPolarityParameterId(int channel) -> juce::String;
[[nodiscard]] auto getChannelPostGainParameterId(int channel) -> juce::String;
[[nodiscard]] auto getDefaultHelpText() -> juce::String;
[[nodiscard]] auto translateHelpKey(const juce::String& key) -> juce::String;
[[nodiscard]] auto createBundledUserGuideFile() -> juce::File;
} // namespace didi_compensate::plugin_editor
