#include "EditorSupport.h"

#include <BinaryData.h>

#include <algorithm>
#include <cmath>

namespace didi_compensator::plugin_editor {
auto createBundledUserGuideFile() -> juce::File
{
    auto destination =
        juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("DidiCompensatorUserGuide.html");

    if(destination.existsAsFile()) {
        const auto existingHash = destination.loadFileAsString().hashCode64();
        const auto bundledHash =
            juce::String::fromUTF8(BinaryData::UserGuide_html, BinaryData::UserGuide_htmlSize).hashCode64();
        if(existingHash == bundledHash) {
            return destination;
        }
    }

    destination.replaceWithText(juce::String::fromUTF8(BinaryData::UserGuide_html, BinaryData::UserGuide_htmlSize));
    return destination;
}
} // namespace didi_compensator::plugin_editor
