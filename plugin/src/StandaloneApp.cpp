#include "DidiCompensator/ProductIdentity.h"
#include "DidiCompensator/PluginEditor.h"
#include "DidiCompensator/standalone/Preferences.h"
#include "DidiCompensator/standalone/Window.h"

#if JucePlugin_Build_Standalone && JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP

auto juce_CreateApplication() -> juce::JUCEApplicationBase*;

namespace didi_compensator::standalone {
namespace {
    class Application final : public juce::JUCEApplication
    {
    public:
        Application()
        {
            juce::PropertiesFile::Options options;
            options.applicationName = appName;
            options.filenameSuffix = ".settings";
            options.osxLibrarySubFolder = "Application Support";
    #if JUCE_LINUX || JUCE_BSD
            options.folderName = "~/.config";
    #else
            options.folderName = "";
    #endif

            auto legacyOptions = options;
            legacyOptions.applicationName = product_identity::legacyName;
            const auto settingsFile = options.getDefaultFile();
            const auto legacyFile = legacyOptions.getDefaultFile();
            if(! settingsFile.existsAsFile() && legacyFile.existsAsFile()) {
                settingsFile.getParentDirectory().createDirectory();
                legacyFile.copyFileTo(settingsFile);
            }
            appProperties.setStorageParameters(options);
        }

        auto getApplicationName() -> const juce::String override
        {
            return appName;
        }

        auto getApplicationVersion() -> const juce::String override
        {
            return JucePlugin_VersionString;
        }

        auto moreThanOneInstanceAllowed() -> bool override
        {
            return true;
        }

        void anotherInstanceStarted(const juce::String&) override {}

        void initialise(const juce::String&) override
        {
            const Preferences preferences(*appProperties.getUserSettings());
            const auto currentLanguage = preferences.language();
            const auto currentAppearance = preferences.appearance();
            Localization::apply(currentLanguage);
            AudioPluginAudioProcessorEditor::setGlobalAppearanceMode(currentAppearance);

            mainWindow = std::make_unique<Window>(
                getApplicationName(),
                *appProperties.getUserSettings(),
                currentLanguage,
                currentAppearance,
                [this](Language language) { setLanguage(language); },
                [this](AppearanceMode appearance) { setAppearance(appearance); });
    #if JUCE_MAC
            juce::MenuBarModel::setMacMainMenu(mainWindow->getMenuBarModel());
    #endif
            mainWindow->setVisible(true);
        }

        void shutdown() override
        {
    #if JUCE_MAC
            juce::MenuBarModel::setMacMainMenu(nullptr);
    #endif
            mainWindow = nullptr;
            appProperties.saveIfNeeded();
            juce::LocalisedStrings::setCurrentMappings(nullptr);
        }

        void systemRequestedQuit() override
        {
            if(mainWindow != nullptr) {
                mainWindow->savePluginState();
            }

            if(juce::ModalComponentManager::getInstance()->cancelAllModalComponents()) {
                juce::Timer::callAfterDelay(100, []() {
                    if(auto* app = juce::JUCEApplicationBase::getInstance()) {
                        app->systemRequestedQuit();
                    }
                });
            } else {
                quit();
            }
        }

    private:
        void setLanguage(Language language)
        {
            Preferences(*appProperties.getUserSettings()).setLanguage(language);
            Localization::apply(language);
            if(mainWindow != nullptr)
                mainWindow->setLanguage(language);
            appProperties.saveIfNeeded();
        }
        void setAppearance(AppearanceMode appearance)
        {
            Preferences(*appProperties.getUserSettings()).setAppearance(appearance);
            if(mainWindow != nullptr)
                mainWindow->setAppearanceMode(appearance);
            appProperties.saveIfNeeded();
        }

        const juce::String appName {juce::CharPointer_UTF8(JucePlugin_Name)};
        juce::ApplicationProperties appProperties;
        std::unique_ptr<Window> mainWindow;
    };

} // namespace
} // namespace didi_compensator::standalone

auto juce_CreateApplication() -> juce::JUCEApplicationBase*
{
    return new didi_compensator::standalone::Application();
}
#endif
