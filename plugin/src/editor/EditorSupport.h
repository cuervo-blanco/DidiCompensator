#pragma once

#include "DidiCompensate/editor/EditorDrawing.h"
#include "DidiCompensate/editor/EditorTheme.h"

namespace didi_compensate::plugin_editor {
[[nodiscard]] juce::String getInvertChannelPolarityParameterId(int channel);
[[nodiscard]] juce::String getChannelPostGainParameterId(int channel);
[[nodiscard]] juce::String getDefaultHelpText();
[[nodiscard]] juce::String translateHelpKey(const juce::String& key);
[[nodiscard]] juce::File createBundledUserGuideFile();
} // namespace didi_compensate::plugin_editor
