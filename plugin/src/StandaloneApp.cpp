#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#include <array>
#include <functional>

#if JucePlugin_Build_Standalone && JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP

juce::JUCEApplicationBase* juce_CreateApplication();

namespace didi_compensate::standalone {
namespace {
    enum class LanguageOption { englishUs, spanishPr, frenchCa };

    struct LanguageChoice {
        LanguageOption option;
        const char* code;
        const char* displayName;
        const char* translations;
    };

    constexpr auto languageMenuBaseId = 100;
    constexpr auto minimumOptionsButtonWidth = 72;
    constexpr auto settingsButtonWidth = 116;
    constexpr auto settingsStorageKey = "standaloneLanguage";

    constexpr auto spanishPrTranslations = R"translations(
language: Spanish (Puerto Rico)
countries: pr

"Options" = "Opciones"
"Language" = "Idioma"
"Audio/MIDI Settings..." = "Ajustes de audio/MIDI..."
"Audio/MIDI Settings" = "Ajustes de audio/MIDI"
"Save current state..." = "Guardar estado actual..."
"Load a saved state..." = "Cargar un estado guardado..."
"Reset to default state" = "Restablecer al estado predeterminado"
"Save current state" = "Guardar estado actual"
"Load a saved state" = "Cargar un estado guardado"
"Error whilst saving" = "Error al guardar"
"Couldn't write to the specified file!" = "No se pudo escribir en el archivo especificado."
"Error whilst loading" = "Error al cargar"
"Couldn't read from the specified file!" = "No se pudo leer el archivo especificado."
"Audio input is muted to avoid feedback loop" = "La entrada de audio está silenciada para evitar realimentación."
"Settings..." = "Ajustes..."
"Feedback Loop:" = "Realimentación:"
"Mute audio input" = "Silenciar entrada de audio"
"Show advanced settings..." = "Mostrar ajustes avanzados..."
"Control Panel" = "Panel de control"
"Opens the device's own control panel" = "Abre el panel de control del dispositivo."
"Reset Device" = "Restablecer dispositivo"
"Resets the audio interface - sometimes needed after changing a device's properties in its custom control panel" = "Restablece la interfaz de audio; a veces es necesario después de cambiar propiedades en su panel de control."
"Output:" = "Salida:"
"Device:" = "Dispositivo:"
"Test" = "Probar"
"Plays a test tone" = "Reproduce un tono de prueba."
"Input:" = "Entrada:"
"Sample rate:" = "Frecuencia de muestreo:"
"Audio buffer size:" = "Tamaño del búfer de audio:"
"Audio device type:" = "Tipo de dispositivo de audio:"
"(no audio output channels found)" = "(no se encontraron canales de salida)"
"Active output channels:" = "Canales de salida activos:"
"(no audio input channels found)" = "(no se encontraron canales de entrada)"
"Active input channels:" = "Canales de entrada activos:"
"No MIDI inputs available" = "No hay entradas MIDI disponibles"
"Active MIDI inputs:" = "Entradas MIDI activas:"
"Bluetooth MIDI" = "MIDI por Bluetooth"
"Scan for bluetooth MIDI devices" = "Buscar dispositivos MIDI por Bluetooth."
"MIDI Output:" = "Salida MIDI:"
"none" = "ninguno"
"Error when trying to open audio device!" = "Error al intentar abrir el dispositivo de audio."
"OK" = "Aceptar"
)translations";

    constexpr auto frenchCaTranslations = R"translations(
language: French (Canada)
countries: ca

"Options" = "Options"
"Language" = "Langue"
"Audio/MIDI Settings..." = "Réglages audio/MIDI..."
"Audio/MIDI Settings" = "Réglages audio/MIDI"
"Save current state..." = "Enregistrer l'état actuel..."
"Load a saved state..." = "Charger un état enregistré..."
"Reset to default state" = "Rétablir l'état par défaut"
"Save current state" = "Enregistrer l'état actuel"
"Load a saved state" = "Charger un état enregistré"
"Error whilst saving" = "Erreur pendant l'enregistrement"
"Couldn't write to the specified file!" = "Impossible d'écrire dans le fichier indiqué."
"Error whilst loading" = "Erreur pendant le chargement"
"Couldn't read from the specified file!" = "Impossible de lire le fichier indiqué."
"Audio input is muted to avoid feedback loop" = "L'entrée audio est coupée pour éviter une boucle de rétroaction."
"Settings..." = "Réglages..."
"Feedback Loop:" = "Boucle de rétroaction :"
"Mute audio input" = "Couper l'entrée audio"
"Show advanced settings..." = "Afficher les réglages avancés..."
"Control Panel" = "Panneau de configuration"
"Opens the device's own control panel" = "Ouvre le panneau de configuration du périphérique."
"Reset Device" = "Réinitialiser le périphérique"
"Resets the audio interface - sometimes needed after changing a device's properties in its custom control panel" = "Réinitialise l'interface audio; parfois nécessaire après avoir modifié les propriétés du périphérique."
"Output:" = "Sortie :"
"Device:" = "Périphérique :"
"Test" = "Tester"
"Plays a test tone" = "Fait jouer une tonalité de test."
"Input:" = "Entrée :"
"Sample rate:" = "Taux d'échantillonnage :"
"Audio buffer size:" = "Taille du tampon audio :"
"Audio device type:" = "Type de périphérique audio :"
"(no audio output channels found)" = "(aucun canal de sortie trouvé)"
"Active output channels:" = "Canaux de sortie actifs :"
"(no audio input channels found)" = "(aucun canal d'entrée trouvé)"
"Active input channels:" = "Canaux d'entrée actifs :"
"No MIDI inputs available" = "Aucune entrée MIDI disponible"
"Active MIDI inputs:" = "Entrées MIDI actives :"
"Bluetooth MIDI" = "MIDI Bluetooth"
"Scan for bluetooth MIDI devices" = "Rechercher des appareils MIDI Bluetooth."
"MIDI Output:" = "Sortie MIDI :"
"none" = "aucun"
"Error when trying to open audio device!" = "Erreur lors de l'ouverture du périphérique audio."
"OK" = "OK"
)translations";

    constexpr std::array languageChoices {
        LanguageChoice {LanguageOption::englishUs, "en-US", "English (U.S.)", nullptr},
        LanguageChoice {LanguageOption::spanishPr, "es-PR", "Español (Puerto Rico)", spanishPrTranslations},
        LanguageChoice {LanguageOption::frenchCa, "fr-CA", "Français (Canada)", frenchCaTranslations},
    };

    const LanguageChoice& getLanguageChoice(LanguageOption option) noexcept
    {
        for(const auto& choice : languageChoices) {
            if(choice.option == option) {
                return choice;
            }
        }

        return languageChoices.front();
    }

    LanguageOption parseLanguageCode(const juce::String& code) noexcept
    {
        for(const auto& choice : languageChoices) {
            if(code.equalsIgnoreCase(choice.code)) {
                return choice.option;
            }
        }

        return LanguageOption::englishUs;
    }

    int menuIdForLanguage(LanguageOption option) noexcept
    {
        for(size_t index = 0; index < languageChoices.size(); ++index) {
            if(languageChoices[index].option == option) {
                return languageMenuBaseId + static_cast<int>(index);
            }
        }

        return languageMenuBaseId;
    }

    LanguageOption languageForMenuId(int menuId) noexcept
    {
        const auto index = juce::jlimit(0, static_cast<int>(languageChoices.size()) - 1, menuId - languageMenuBaseId);
        return languageChoices[static_cast<size_t>(index)].option;
    }

    void applyLanguage(LanguageOption option)
    {
        const auto& choice = getLanguageChoice(option);

        if(choice.translations == nullptr) {
            juce::LocalisedStrings::setCurrentMappings(nullptr);
            return;
        }

        juce::LocalisedStrings::setCurrentMappings(new juce::LocalisedStrings(choice.translations, false));
    }

    juce::Array<juce::StandalonePluginHolder::PluginInOuts> getPreferredChannelConfigurations()
    {
    #ifdef JucePlugin_PreferredChannelConfigurations
        juce::StandalonePluginHolder::PluginInOuts channels[] = {JucePlugin_PreferredChannelConfigurations};
        return {channels, juce::numElementsInArray(channels)};
    #else
        return {};
    #endif
    }

    class LocalisedStandaloneWindow : public juce::DocumentWindow, private juce::Button::Listener
    {
    public:
        using PluginInOuts = juce::StandalonePluginHolder::PluginInOuts;

        LocalisedStandaloneWindow(const juce::String& title,
                                  juce::Colour backgroundColour,
                                  juce::PropertySet* settingsToUse,
                                  bool takeOwnershipOfSettings,
                                  LanguageOption language,
                                  std::function<void(LanguageOption)> onLanguageSelectedIn,
                                  const juce::String& preferredDefaultDeviceName = {},
                                  const juce::AudioDeviceManager::AudioDeviceSetup* preferredSetupOptions = nullptr,
                                  const juce::Array<PluginInOuts>& constrainToConfiguration = {},
                                  bool autoOpenMidiDevices = false)
            : juce::DocumentWindow(title,
                                   backgroundColour,
                                   juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton),
              optionsButton(TRANS("Options")),
              currentLanguage(language),
              onLanguageSelected(std::move(onLanguageSelectedIn))
        {
            setConstrainer(&decoratorConstrainer);
            setTitleBarButtonsRequired(juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton, false);

            juce::Component::addAndMakeVisible(optionsButton);
            optionsButton.addListener(this);
            optionsButton.setTriggeredOnMouseDown(true);

            pluginHolder = std::make_unique<juce::StandalonePluginHolder>(settingsToUse,
                                                                          takeOwnershipOfSettings,
                                                                          preferredDefaultDeviceName,
                                                                          preferredSetupOptions,
                                                                          constrainToConfiguration,
                                                                          autoOpenMidiDevices);

            updateContent();

            const auto windowBounds = [this]() -> juce::Rectangle<int> {
                const auto width = getWidth();
                const auto height = getHeight();
                const auto& displays = juce::Desktop::getInstance().getDisplays();

                if(auto* props = pluginHolder->settings.get()) {
                    constexpr auto defaultValue = -100;
                    const auto x = props->getIntValue("windowX", defaultValue);
                    const auto y = props->getIntValue("windowY", defaultValue);

                    if(x != defaultValue && y != defaultValue) {
                        const auto screenLimits = displays.getDisplayForRect({x, y, width, height})->userArea;

                        return {juce::jlimit(screenLimits.getX(),
                                             juce::jmax(screenLimits.getX(), screenLimits.getRight() - width),
                                             x),
                                juce::jlimit(screenLimits.getY(),
                                             juce::jmax(screenLimits.getY(), screenLimits.getBottom() - height),
                                             y),
                                width,
                                height};
                    }
                }

                const auto displayArea = displays.getPrimaryDisplay()->userArea;
                return {displayArea.getCentreX() - (width / 2), displayArea.getCentreY() - (height / 2), width, height};
            }();

            setBoundsConstrained(windowBounds);

            if(auto* processor = getAudioProcessor()) {
                if(auto* editor = processor->getActiveEditor()) {
                    setResizable(editor->isResizable(), false);
                }
            }
        }

        ~LocalisedStandaloneWindow() override
        {
            if(auto* props = pluginHolder->settings.get()) {
                props->setValue("windowX", getX());
                props->setValue("windowY", getY());
            }

            pluginHolder->stopPlaying();
            clearContentComponent();
            pluginHolder = nullptr;
        }

        juce::AudioProcessor* getAudioProcessor() const noexcept
        {
            return pluginHolder->processor.get();
        }
        juce::StandalonePluginHolder* getPluginHolder() const noexcept
        {
            return pluginHolder.get();
        }

        void showAudioSettingsDialog()
        {
            pluginHolder->showAudioSettingsDialog();
        }

        void savePluginState()
        {
            pluginHolder->savePluginState();
        }

        void setLanguage(LanguageOption language)
        {
            currentLanguage = language;
        }

        void refreshTranslations()
        {
            optionsButton.setButtonText(TRANS("Options"));

            if(auto* content = dynamic_cast<MainContentComponent*>(getContentComponent())) {
                content->refreshTranslations();
            }

            resized();
            repaint();
        }

        void resetToDefaultState()
        {
            pluginHolder->stopPlaying();
            clearContentComponent();
            pluginHolder->deletePlugin();

            if(auto* props = pluginHolder->settings.get()) {
                props->removeValue("filterState");
            }

            pluginHolder->createPlugin();
            updateContent();
            pluginHolder->startPlaying();
        }

        void closeButtonPressed() override
        {
            pluginHolder->savePluginState();
            juce::JUCEApplicationBase::quit();
        }

        void resized() override
        {
            juce::DocumentWindow::resized();

            const auto buttonHeight = getTitleBarHeight() - 8;
            optionsButton.changeWidthToFitText(buttonHeight);
            const auto buttonWidth = juce::jmax(minimumOptionsButtonWidth, optionsButton.getWidth() + 18);
            optionsButton.setBounds(8, 6, buttonWidth, buttonHeight);
        }

    private:
        class MainContentComponent final : public juce::Component,
                                           private juce::Value::Listener,
                                           private juce::Button::Listener,
                                           private juce::ComponentListener
        {
        public:
            explicit MainContentComponent(LocalisedStandaloneWindow& filterWindow)
                : owner(filterWindow),
                  notification(this),
                  editor(owner.getAudioProcessor()->hasEditor()
                             ? owner.getAudioProcessor()->createEditorIfNeeded()
                             : new juce::GenericAudioProcessorEditor(*owner.getAudioProcessor()))
            {
                inputMutedValue.referTo(owner.pluginHolder->getMuteInputValue());

                if(editor != nullptr) {
                    editor->addComponentListener(this);
                    handleMovedOrResized();
                    addAndMakeVisible(editor.get());
                }

                addChildComponent(notification);

                if(owner.pluginHolder->getProcessorHasPotentialFeedbackLoop()) {
                    inputMutedValue.addListener(this);
                    shouldShowNotification = inputMutedValue.getValue();
                }

                inputMutedChanged(shouldShowNotification);
            }

            ~MainContentComponent() override
            {
                if(editor != nullptr) {
                    editor->removeComponentListener(this);
                    owner.pluginHolder->processor->editorBeingDeleted(editor.get());
                    editor = nullptr;
                }
            }

            void refreshTranslations()
            {
                notification.refreshTranslations();
            }

            void resized() override
            {
                handleResized();
            }

            juce::ComponentBoundsConstrainer* getEditorConstrainer() const
            {
                if(auto* activeEditor = editor.get()) {
                    return activeEditor->getConstrainer();
                }

                return nullptr;
            }

            juce::BorderSize<int> computeBorder() const
            {
                const auto nativeFrame = [this]() -> juce::BorderSize<int> {
                    if(auto* peer = owner.getPeer()) {
                        if(const auto frameSize = peer->getFrameSizeIfPresent()) {
                            return *frameSize;
                        }
                    }

                    return {};
                }();

                return nativeFrame.addedTo(owner.getContentComponentBorder())
                    .addedTo(juce::BorderSize<int> {shouldShowNotification ? NotificationArea::height : 0, 0, 0, 0});
            }

        private:
            class NotificationArea final : public juce::Component
            {
            public:
                enum { height = 30 };

                explicit NotificationArea(juce::Button::Listener* settingsButtonListener)
                    : notification("notification", {}), settingsButton(TRANS("Settings..."))
                {
                    setOpaque(true);

                    notification.setColour(juce::Label::textColourId, juce::Colours::black);
                    notification.setJustificationType(juce::Justification::centredLeft);

                    settingsButton.addListener(settingsButtonListener);

                    addAndMakeVisible(notification);
                    addAndMakeVisible(settingsButton);
                    refreshTranslations();
                }

                void refreshTranslations()
                {
                    notification.setText(TRANS("Audio input is muted to avoid feedback loop"),
                                         juce::dontSendNotification);
                    settingsButton.setButtonText(TRANS("Settings..."));
                    resized();
                }

                void paint(juce::Graphics& g) override
                {
                    auto bounds = getLocalBounds();

                    g.setColour(juce::Colours::darkgoldenrod);
                    g.fillRect(bounds.removeFromBottom(1));

                    g.setColour(juce::Colours::lightgoldenrodyellow);
                    g.fillRect(bounds);
                }

                void resized() override
                {
                    auto bounds = getLocalBounds().reduced(5);
                    settingsButton.setBounds(bounds.removeFromRight(settingsButtonWidth));
                    notification.setBounds(bounds);
                }

            private:
                juce::Label notification;
                juce::TextButton settingsButton;
            };

            void inputMutedChanged(bool newInputMutedValue)
            {
                shouldShowNotification = newInputMutedValue;
                notification.setVisible(shouldShowNotification);

                if(editor != nullptr) {
                    const auto extraHeight = shouldShowNotification ? NotificationArea::height : 0;
                    const auto rect = getSizeToContainEditor();
                    setSize(rect.getWidth(), rect.getHeight() + extraHeight);
                }
            }

            void valueChanged(juce::Value& value) override
            {
                inputMutedChanged(value.getValue());
            }

            void buttonClicked(juce::Button*) override
            {
                owner.showAudioSettingsDialog();
            }

            void handleResized()
            {
                auto bounds = getLocalBounds();

                if(shouldShowNotification) {
                    notification.setBounds(bounds.removeFromTop(NotificationArea::height));
                }

                if(editor != nullptr) {
                    const auto newPosition =
                        bounds.getTopLeft().toFloat().transformedBy(editor->getTransform().inverted());

                    if(preventResizingEditor) {
                        editor->setTopLeftPosition(newPosition.roundToInt());
                    } else {
                        editor->setBoundsConstrained(
                            editor->getLocalArea(this, bounds.toFloat()).withPosition(newPosition).toNearestInt());
                    }
                }
            }

            void handleMovedOrResized()
            {
                const juce::ScopedValueSetter<bool> resizingScope(preventResizingEditor, true);

                if(editor != nullptr) {
                    const auto rect = getSizeToContainEditor();
                    setSize(rect.getWidth(),
                            rect.getHeight() + (shouldShowNotification ? NotificationArea::height : 0));
                }
            }

            void componentMovedOrResized(juce::Component&, bool, bool) override
            {
                handleMovedOrResized();
            }

            juce::Rectangle<int> getSizeToContainEditor() const
            {
                if(editor != nullptr) {
                    return getLocalArea(editor.get(), editor->getLocalBounds());
                }

                return {};
            }

            LocalisedStandaloneWindow& owner;
            NotificationArea notification;
            std::unique_ptr<juce::AudioProcessorEditor> editor;
            juce::Value inputMutedValue;
            bool shouldShowNotification = false;
            bool preventResizingEditor = false;

            JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MainContentComponent)
        };

        class DecoratorConstrainer final : public juce::BorderedComponentBoundsConstrainer
        {
        public:
            juce::ComponentBoundsConstrainer* getWrappedConstrainer() const override
            {
                return contentComponent != nullptr ? contentComponent->getEditorConstrainer() : nullptr;
            }

            juce::BorderSize<int> getAdditionalBorder() const override
            {
                return contentComponent != nullptr ? contentComponent->computeBorder() : juce::BorderSize<int> {};
            }

            void setMainContentComponent(MainContentComponent* content) noexcept
            {
                contentComponent = content;
            }

        private:
            MainContentComponent* contentComponent = nullptr;
        };

        void updateContent()
        {
            auto* content = new MainContentComponent(*this);
            decoratorConstrainer.setMainContentComponent(content);
            setContentOwned(content, true);
        }

        void buttonClicked(juce::Button*) override
        {
            juce::PopupMenu languageMenu;

            for(const auto& choice : languageChoices) {
                languageMenu.addItem(
                    menuIdForLanguage(choice.option), choice.displayName, true, currentLanguage == choice.option);
            }

            juce::PopupMenu menu;
            menu.addItem(1, TRANS("Audio/MIDI Settings..."));
            menu.addSubMenu(TRANS("Language"), languageMenu);
            menu.addSeparator();
            menu.addItem(2, TRANS("Save current state..."));
            menu.addItem(3, TRANS("Load a saved state..."));
            menu.addSeparator();
            menu.addItem(4, TRANS("Reset to default state"));

            menu.showMenuAsync(juce::PopupMenu::Options(),
                               juce::ModalCallbackFunction::forComponent(menuCallback, this));
        }

        void handleMenuResult(int result)
        {
            if(result >= languageMenuBaseId && result < languageMenuBaseId + static_cast<int>(languageChoices.size())) {
                const auto selectedLanguage = languageForMenuId(result);
                if(selectedLanguage != currentLanguage) {
                    currentLanguage = selectedLanguage;
                    if(onLanguageSelected) {
                        onLanguageSelected(currentLanguage);
                    }
                }
                return;
            }

            switch(result) {
                case 1:
                    showAudioSettingsDialog();
                    break;
                case 2:
                    pluginHolder->askUserToSaveState();
                    break;
                case 3:
                    pluginHolder->askUserToLoadState();
                    break;
                case 4:
                    resetToDefaultState();
                    break;
                default:
                    break;
            }
        }

        static void menuCallback(int result, LocalisedStandaloneWindow* window)
        {
            if(window != nullptr && result != 0) {
                window->handleMenuResult(result);
            }
        }

        juce::TextButton optionsButton;
        DecoratorConstrainer decoratorConstrainer;
        LanguageOption currentLanguage;
        std::function<void(LanguageOption)> onLanguageSelected;
        std::unique_ptr<juce::StandalonePluginHolder> pluginHolder;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LocalisedStandaloneWindow)
    };

    class LocalisedStandaloneApplication final : public juce::JUCEApplication
    {
    public:
        LocalisedStandaloneApplication()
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

            appProperties.setStorageParameters(options);
        }

        const juce::String getApplicationName() override
        {
            return appName;
        }

        const juce::String getApplicationVersion() override
        {
            return JucePlugin_VersionString;
        }

        bool moreThanOneInstanceAllowed() override
        {
            return true;
        }

        void anotherInstanceStarted(const juce::String&) override {}

        void initialise(const juce::String&) override
        {
            currentLanguage = getSavedLanguage();
            applyLanguage(currentLanguage);

            mainWindow.reset(createWindow());
            mainWindow->setVisible(true);
        }

        void shutdown() override
        {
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
        LocalisedStandaloneWindow* createWindow()
        {
            return new LocalisedStandaloneWindow(
                getApplicationName(),
                juce::LookAndFeel::getDefaultLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId),
                appProperties.getUserSettings(),
                false,
                currentLanguage,
                [this](LanguageOption selectedLanguage) { setLanguage(selectedLanguage); },
                {},
                nullptr,
                getPreferredChannelConfigurations());
        }

        LanguageOption getSavedLanguage()
        {
            if(auto* settings = appProperties.getUserSettings()) {
                return parseLanguageCode(
                    settings->getValue(settingsStorageKey, getLanguageChoice(LanguageOption::englishUs).code));
            }

            return LanguageOption::englishUs;
        }

        void setLanguage(LanguageOption language)
        {
            currentLanguage = language;

            if(auto* settings = appProperties.getUserSettings()) {
                settings->setValue(settingsStorageKey, getLanguageChoice(language).code);
            }

            applyLanguage(language);

            if(mainWindow != nullptr) {
                mainWindow->setLanguage(language);
                mainWindow->refreshTranslations();
            }

            appProperties.saveIfNeeded();
        }

        const juce::String appName {juce::CharPointer_UTF8(JucePlugin_Name)};
        juce::ApplicationProperties appProperties;
        std::unique_ptr<LocalisedStandaloneWindow> mainWindow;
        LanguageOption currentLanguage = LanguageOption::englishUs;
    };
} // namespace
} // namespace didi_compensate::standalone

juce::JUCEApplicationBase* juce_CreateApplication()
{
    return new didi_compensate::standalone::LocalisedStandaloneApplication();
}

#endif
