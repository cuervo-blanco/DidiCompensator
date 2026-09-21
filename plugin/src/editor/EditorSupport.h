#pragma once

#include "DidiCompensator/editor/EditorDrawing.h"
#include "DidiCompensator/editor/EditorTheme.h"

namespace didi_compensator::plugin_editor {
[[nodiscard]] auto getInvertChannelPolarityParameterId(int channel) -> juce::String;
[[nodiscard]] auto getChannelPostGainParameterId(int channel) -> juce::String;
[[nodiscard]] auto getDefaultHelpText() -> juce::String;
[[nodiscard]] auto translateHelpKey(const juce::String& key) -> juce::String;
[[nodiscard]] auto createBundledUserGuideFile() -> juce::File;
} // namespace didi_compensator::plugin_editor
