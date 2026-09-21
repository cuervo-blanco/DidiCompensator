#pragma once
#include "DidiCompensator/AppearanceMode.h"
#include "Localization.h"

namespace didi_compensator::standalone {

// Borrows application settings; never touches host/plugin state or opens a file.
class Preferences
{
public:
    explicit Preferences(juce::PropertySet& storage) : settings(storage) {}
    auto language() const -> Language;
    auto appearance() const -> AppearanceMode;
    void setLanguage(Language language);
    void setAppearance(AppearanceMode appearance);

private:
    juce::PropertySet& settings;
};
} // namespace didi_compensator::standalone
