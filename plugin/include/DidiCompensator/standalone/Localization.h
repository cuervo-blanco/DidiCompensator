#pragma once
#include <juce_core/juce_core.h>
#include <span>

namespace didi_compensator::standalone {

enum class Language { englishUs, spanishPr, frenchCa };

class Localization
{
public:
    struct Choice {
        Language language;
        const char* code;
        const char* displayName;
    };
    static auto choices() noexcept -> std::span<const Choice>;
    static auto parse(const juce::String& code) noexcept -> Language;
    static auto codeFor(Language language) noexcept -> const char*;
    // JUCE mappings are process-wide. Only the standalone application installs them.
    static void apply(Language language);
};
} // namespace didi_compensator::standalone
