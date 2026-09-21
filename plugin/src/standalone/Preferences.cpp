#include "DidiCompensator/standalone/Preferences.h"

namespace didi_compensator::standalone {

auto Preferences::language() const -> Language
{
    return Localization::parse(settings.getValue("standaloneLanguage", "en-US"));
}
auto Preferences::appearance() const -> AppearanceMode
{
    const auto code = settings.getValue("standaloneAppearance", "dark");
    if(code.equalsIgnoreCase("system"))
        return AppearanceMode::system;
    if(code.equalsIgnoreCase("light"))
        return AppearanceMode::light;
    return AppearanceMode::dark;
}
void Preferences::setLanguage(Language language)
{
    settings.setValue("standaloneLanguage", Localization::codeFor(language));
}
void Preferences::setAppearance(AppearanceMode appearance)
{
    settings.setValue("standaloneAppearance",
                      appearance == AppearanceMode::system  ? "system"
                      : appearance == AppearanceMode::light ? "light"
                                                            : "dark");
}
} // namespace didi_compensator::standalone
