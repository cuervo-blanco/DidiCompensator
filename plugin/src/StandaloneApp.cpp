#include "DidiCompensate/PluginEditor.h"
#include "DidiCompensate/PluginProcessor.h"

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
    constexpr auto appearanceMenuBaseId = 150;
    constexpr auto windowSizeMenuBaseId = 200;
    #if ! JUCE_MAC
    constexpr auto minimumOptionsButtonWidth = 72;
    #endif
    constexpr auto settingsButtonWidth = 116;
    constexpr auto settingsStorageKey = "standaloneLanguage";
    constexpr auto appearanceStorageKey = "standaloneAppearance";
    constexpr int standaloneMaximumChannelCount = AudioPluginAudioProcessor::maximumSupportedChannelCount;
    constexpr auto pluginStateStorageKey = "filterState";

    struct WindowSizeChoice {
        int menuId;
        const char* label;
        int width;
        int height;
    };

    struct AppearanceChoice {
        AppearanceMode mode;
        const char* storageCode;
        const char* displayName;
    };

    constexpr std::array windowSizeChoices {
        WindowSizeChoice {windowSizeMenuBaseId + 0, "75%  (825 x 488)", 825, 488},
        WindowSizeChoice {windowSizeMenuBaseId + 1, "90%  (990 x 585)", 990, 585},
        WindowSizeChoice {windowSizeMenuBaseId + 2, "100% (1100 x 650)", 1100, 650},
        WindowSizeChoice {windowSizeMenuBaseId + 3, "125% (1375 x 813)", 1375, 813},
        WindowSizeChoice {windowSizeMenuBaseId + 4, "150% (1650 x 975)", 1650, 975},
        WindowSizeChoice {windowSizeMenuBaseId + 5, "200% (2200 x 1300)", 2200, 1300},
    };

    constexpr auto spanishPrTranslations = R"translations(
language: Spanish (Puerto Rico)
countries: pr

"Options" = "Opciones"
"File" = "Archivo"
"Audio" = "Audio"
"Window" = "Ventana"
"Help" = "Ayuda"
"Resize" = "Redimensionar"
"Appearance" = "Apariencia"
"System" = "Sistema"
"Dark" = "Oscuro"
"Light" = "Claro"
"Language" = "Idioma"
"Open user guide" = "Abrir guia del usuario"
"Audio Settings..." = "Ajustes de audio..."
"Audio Settings" = "Ajustes de audio"
"Audio/MIDI Settings..." = "Ajustes de audio/MIDI..."
"Audio/MIDI Settings" = "Ajustes de audio/MIDI"
"Save current state..." = "Guardar estado actual..."
"Load a saved state..." = "Cargar un estado guardado..."
"Save preset..." = "Guardar preset..."
"Load preset..." = "Cargar preset..."
"Reset to default state" = "Restablecer al estado predeterminado"
"Save current state" = "Guardar estado actual"
"Load a saved state" = "Cargar un estado guardado"
"Save preset" = "Guardar preset"
"Load a preset" = "Cargar un preset"
"Untitled" = "Sin nombre"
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

"GCC-PHAT stereo and quad alignment dashboard" = "Panel de alineacion GCC-PHAT para estereo y quad"
"Controls" = "Controles"
"Enable compensation" = "Activar compensacion"
"Adaptive FIR match" = "Ajuste FIR adaptativo"
"Reference channel" = "Canal de referencia"
"Phase assist" = "Asistencia de fase"
"Adaptive mode" = "Modo adaptativo"
"Adaptive taps" = "Taps adaptativos"
"Analysis window" = "Ventana de analisis"
"Frame rate" = "Frecuencia de cuadros"
"Signal threshold" = "Umbral de senal"
"Confidence floor" = "Piso de confianza"
"Reacts sooner  <->  Waits longer" = "Reacciona antes  <->  Espera mas"
"Adaptive mix" = "Mezcla adaptativa"
"Adaptive strength" = "Fuerza adaptativa"
"Compensation range" = "Rango de compensacion"
"Quick guide" = "Guia rapida"
"Alignment Overview" = "Resumen de alineacion"
"Added delay" = "Retardo agregado"
"Output skew" = "Desfase de salida"
"Analyzer" = "Analizador"
"Phase Assist" = "Asistencia de fase"
"Adaptive FIR" = "FIR adaptativo"
"Polarity summary" = "Resumen de polaridad"
"Worst correlation (post)" = "Peor correlacion (post)"
"samples" = "muestras"
"taps" = "taps"
"fps" = "fps"
"Off" = "Apagado"
"Auto" = "Auto"
"Broad" = "Amplio"
"Cascade" = "Cascada"
"Learn" = "Aprender"
"Freeze" = "Congelar"
"Channel" = "Canal"
"Unavailable" = "No disponible"
"Not active in current layout" = "No esta activo en el formato actual"
"Target compensation" = "Compensacion objetivo"
"Applied compensation" = "Compensacion aplicada"
"Input" = "Entrada"
"Output" = "Salida"
"Confidence" = "Confianza"
"Polarity" = "Polaridad"
"Correlation" = "Correlacion"
"Reference path" = "Ruta de referencia"
"Measured path" = "Ruta medida"
"Reference lane" = "Canal de referencia"
"Waiting for estimate" = "Esperando estimacion"
"Filling analysis window" = "Llenando ventana de analisis"
"Signal below threshold" = "Senal por debajo del umbral"
"Lag estimate is ambiguous" = "La estimacion del retardo es ambigua"
"Late by" = "Llega tarde por"
"Early by" = "Llega temprano por"
"reference inverted" = "referencia invertida"
"reference path" = "ruta de referencia"
"waiting for history" = "esperando historial"
"need signal" = "necesita senal"
"need stable lag" = "necesita retardo estable"
"inverse corrected" = "inversion corregida"
"potential inverse" = "posible inversion"
"manual invert" = "inversion manual"
"normal" = "normal"
"anchor path" = "ruta ancla"
"Need measured path" = "Necesita una ruta medida"
"Waiting for history" = "Esperando historial"
"Potential inverse on" = "Posible inversion en"
"path" = "ruta"
"paths" = "rutas"
"Inverse corrected on" = "Inversion corregida en"
"Manual invert on" = "Inversion manual en"
"No measured signal" = "No hay senal medida"
"Waiting for stable lag" = "Esperando retardo estable"
"No inverse warnings" = "Sin advertencias de inversion"
"Bypassed" = "En bypass"
"Listening" = "Escuchando"
"Need signal" = "Necesita senal"
"Ambiguous" = "Ambiguo"
"Locked" = "Fijado"
"Adjusting" = "Ajustando"
"Learning" = "Aprendiendo"
"Ready" = "Listo"
"Armed" = "Armado"
"Settled" = "Estable"
"Pre" = "Antes"
"Post" = "Despues"
"Idle" = "Inactivo"
"Hold" = "Retenido"
"Frozen" = "Congelado"
"Freeze ready" = "Listo para congelar"
"Frozen idle" = "Congelado en reposo"
"Gathering history" = "Reuniendo historial"
"floor" = "piso"
"phase off" = "fase apagada"
"phase" = "fase"
"Need stable signal" = "Necesita senal estable"
"Before FIR" = "Antes del FIR"
"After FIR" = "Despues del FIR"
"Before assist" = "Antes de la asistencia"
"After assist" = "Despues de la asistencia"
"phase broad armed" = "fase amplia armada"
"phase cascade armed" = "fase cascada armada"
"Hover any control or readout to see what it means. Lower output skew is better, while added delay shows the latency introduced to align the paths." = "Pasa el cursor sobre cualquier control o lectura para ver que significa. Un menor desfase de salida es mejor, y el retardo agregado muestra la latencia introducida para alinear las rutas."
"This card shows one input path. The reference path is the timing anchor, and every other path is delay-compensated against it." = "Esta tarjeta muestra una ruta de entrada. La ruta de referencia es el ancla temporal, y toda otra ruta se compensa en retardo contra ella."
"Reference path means this lane is the timing anchor. Measured path means this lane is being compensated against the reference." = "Ruta de referencia significa que este carril es el ancla temporal. Ruta medida significa que este carril se compensa contra la referencia."
"Measured lag before compensation. If the measured path is late, the plugin delays the earlier path to meet it." = "Retardo medido antes de compensar. Si la ruta medida llega tarde, el plugin retrasa la ruta mas temprana para juntarlas."
"The compensation the analyzer currently wants for this path, based on the latest accepted lag estimate." = "La compensacion que el analizador quiere ahora para esta ruta, segun la ultima estimacion de retardo aceptada."
"The delay that is actually being applied right now. This can briefly trail the target while the plugin smooths the transition." = "El retardo que realmente se esta aplicando ahora. Puede quedarse brevemente detras del objetivo mientras el plugin suaviza la transicion."
"Input level for this path over the current input block. If the signal stays below the threshold, the analyzer will not trust it." = "Nivel de entrada de esta ruta en el bloque actual. Si la senal se mantiene por debajo del umbral, el analizador no la tomara como confiable."
"Output level for this path after compensation, phase assist, adaptive FIR, and any manual polarity inversion." = "Nivel de salida de esta ruta despues de compensacion, asistencia de fase, FIR adaptativo e inversion manual de polaridad."
"How sure the analyzer is that the detected lag is reliable. Higher is better." = "Que tan seguro esta el analizador de que el retardo detectado es confiable. Mas alto es mejor."
"Output level for this path after all active processing." = "Nivel de salida de esta ruta despues de todo el procesamiento activo."
"Applied compensation for this path, shown relative to the current compensation range." = "Compensacion aplicada para esta ruta, mostrada en relacion con el rango actual de compensacion."
"Polarity status for this path relative to the reference after the analyzer has aligned the lag. It warns when the path may be inverted." = "Estado de polaridad de esta ruta con respecto a la referencia despues de que el analizador alineo el retardo. Advierte cuando la ruta puede estar invertida."
"Post-compensation similarity between this path and the reference at zero lag. Closer to +1 means they are lining up well." = "Similitud entre esta ruta y la referencia despues de compensar, a retardo cero. Mientras mas cerca de +1, mejor se alinean."
"Manually invert this path's polarity. This is applied after delay compensation so you can correct an obviously inverted mic without disturbing the lag estimate." = "Invierte manualmente la polaridad de esta ruta. Se aplica despues de la compensacion de retardo para corregir un microfono claramente invertido sin alterar la estimacion del retardo."
"Turns delay compensation on or off. When bypassed, the plugin still analyzes but stops adding alignment delay." = "Activa o desactiva la compensacion de retardo. En bypass, el plugin sigue analizando pero deja de agregar retardo de alineacion."
"The analyzer always runs in the reverb-robust tracking mode now. It favors the direct sound and tries not to jump toward strong reflections or wet tails." = "El analizador ahora siempre corre en modo robusto a la reverb. Favorece el sonido directo y trata de no saltar hacia reflexiones fuertes o colas humedas."
"Phase Assist is the optional post-delay phase correction stage. Broad uses one gentle all-pass section, while Cascade uses a two-band all-pass chain that can follow more complex residual phase mismatch. Off leaves the signal untouched after delay alignment." = "Asistencia de fase es la etapa opcional de correccion de fase despues del retardo. Amplio usa una seccion all-pass suave, mientras Cascada usa una cadena all-pass de dos bandas que puede seguir desajustes residuales de fase mas complejos. Apagado deja la senal intacta despues de alinear el retardo."
"Enables the optional post-alignment adaptive FIR matcher. The Adaptive FIR tile compares correlation before this stage and after it, so you can judge whether the FIR is helping." = "Activa el ajuste FIR adaptativo opcional despues de la alineacion. La seccion Adaptive FIR compara la correlacion antes de esta etapa y despues de ella para que puedas juzgar si el FIR esta ayudando."
"Selects which input path acts as the timing anchor. All other paths are delay-compensated against this one." = "Selecciona que ruta de entrada actua como ancla temporal. Todas las demas rutas se compensan en retardo contra esta."
"Off bypasses the adaptive FIR stage. Auto learns only during stable, high-confidence sections and keeps updating the match. Hold stops learning and keeps the current filter shape." = "Apagado evita la etapa FIR adaptativa. Auto aprende solo durante secciones estables y de alta confianza y sigue actualizando el ajuste. Retenido detiene el aprendizaje y mantiene la forma actual del filtro."
"How much audio the analyzer uses at once. Larger windows are more robust and allow larger delay corrections, while smaller windows react faster but reduce the range." = "Cuanto audio usa el analizador a la vez. Ventanas mas grandes son mas robustas y permiten correcciones de retardo mayores, mientras ventanas mas pequenas reaccionan mas rapido pero reducen el rango."
"How long the adaptive FIR is allowed to be. More taps can match more complex mic or room coloration, but they also use more CPU and can be easier to overfit." = "Que tan largo se permite ser al FIR adaptativo. Mas taps pueden igualar coloraciones mas complejas de microfono o sala, pero tambien usan mas CPU y pueden sobreajustarse con mas facilidad."
"Used to convert added delay into film frames. It does not affect the DSP, only the displayed frame readout." = "Se usa para convertir el retardo agregado en cuadros de cine. No afecta el DSP, solo la lectura mostrada en cuadros."
"Minimum input level in dBFS needed before the analyzer trusts the material. Raise it to ignore weak noise; lower it if the plugin is refusing soft dialogue." = "Nivel minimo de entrada en dBFS necesario para que el analizador confie en el material. Subelo para ignorar ruido debil; bajalo si el plugin esta rechazando dialogo suave."
"Minimum certainty required before a lag estimate is accepted. Move left to let the delay update faster. Move right to hold steadier and reject shaky guesses more often." = "Certeza minima necesaria antes de aceptar una estimacion de retardo. Muevelo a la izquierda para que el retardo se actualice mas rapido. Muevelo a la derecha para mantenerlo mas estable y rechazar mas a menudo estimaciones dudosas."
"Wet/dry balance for the adaptive FIR stage. Lower values keep the correction subtle, while higher values make the learned match more audible." = "Balance wet/dry para la etapa FIR adaptativa. Valores mas bajos mantienen la correccion sutil, mientras valores mas altos hacen mas audible el ajuste aprendido."
"Controls how hard the adaptive FIR is allowed to learn. Softer settings learn more gently and stay closer to the original mic, while more aggressive settings learn faster and allow stronger correction." = "Controla cuan fuerte se permite aprender al FIR adaptativo. Ajustes mas suaves aprenden con mas delicadeza y se mantienen mas cerca del microfono original, mientras que ajustes mas agresivos aprenden mas rapido y permiten una correccion mas fuerte."
"The largest delay the plugin can correct with the current analysis window. Smaller analysis windows reduce this range." = "El mayor retardo que el plugin puede corregir con la ventana de analisis actual. Ventanas mas pequenas reducen este rango."
"Extra latency currently being added to align the active paths. This is the number to watch if you care about monitoring delay or frame offset to picture." = "Latencia extra que se agrega ahora para alinear las rutas activas. Este es el numero que debes mirar si te importa el retardo de monitoreo o el desplazamiento en cuadros con respecto a la imagen."
"Residual mismatch after processing. Lower is better. If compensation is working well, this should settle near zero." = "Desajuste residual despues del procesamiento. Mas bajo es mejor. Si la compensacion esta funcionando bien, esto debe asentarse cerca de cero."
"Adaptive FIR compares correlation before the FIR stage and after it. Armed shows how close Auto mode is to having enough stable material to learn, and Settled shows how close the filter is to stopping its movement so Hold can safely keep it there." = "Adaptive FIR compara la correlacion antes de la etapa FIR y despues de ella. Armado muestra cuan cerca esta el modo Auto de tener suficiente material estable para aprender, y Estable muestra cuan cerca esta el filtro de detener su movimiento para que Retenido pueda mantenerlo ahi con seguridad."
"Adaptive FIR status. Warmup shows how close the learner is to engaging, shape shows how far the current filter has moved away from dry passthrough, and move shows how much the learned filter is still changing before it settles enough to freeze." = "Estado del FIR adaptativo. Se muestra la correlacion antes de la etapa FIR y despues de ella. Listo muestra cuan cerca esta el aprendiz de activarse, y Estable muestra cuan cerca esta el filtro de detener su movimiento para que sea seguro congelarlo."
"Phase Assist compares correlation before this stage and after this stage. The grey marker is before the all-pass correction, and the colored marker is after it. If the colored marker moves to the right, Phase Assist helped." = "Asistencia de fase compara la correlacion antes de esta etapa y despues de esta etapa. El marcador gris esta antes de la correccion all-pass, y el marcador de color esta despues. Si el marcador de color se mueve hacia la derecha, la asistencia de fase ayudo."
"Shows the weakest post-compensation correlation across all measured paths. Closer to +1 means the worst remaining path is still lining up well with the reference." = "Muestra la correlacion post-compensacion mas debil entre todas las rutas medidas. Mientras mas cerca de +1, mejor sigue alineandose con la referencia la peor ruta restante."
"This overview summarizes all measured paths together: analyzer state, total added delay, residual skew, polarity warnings, and the weakest post-compensation correlation." = "Este resumen junta todas las rutas medidas: estado del analizador, retardo total agregado, desfase residual, advertencias de polaridad y la correlacion post-compensacion mas debil."
)translations";

    constexpr auto frenchCaTranslations = R"translations(
language: French (Canada)
countries: ca

"Options" = "Options"
"File" = "Fichier"
"Audio" = "Audio"
"Window" = "Fenetre"
"Help" = "Aide"
"Resize" = "Redimensionner"
"Appearance" = "Apparence"
"System" = "Systeme"
"Dark" = "Sombre"
"Light" = "Clair"
"Language" = "Langue"
"Open user guide" = "Ouvrir le guide utilisateur"
"Audio Settings..." = "Réglages audio..."
"Audio Settings" = "Réglages audio"
"Audio/MIDI Settings..." = "Réglages audio/MIDI..."
"Audio/MIDI Settings" = "Réglages audio/MIDI"
"Save current state..." = "Enregistrer l'état actuel..."
"Load a saved state..." = "Charger un état enregistré..."
"Save preset..." = "Enregistrer le preset..."
"Load preset..." = "Charger le preset..."
"Reset to default state" = "Rétablir l'état par défaut"
"Save current state" = "Enregistrer l'état actuel"
"Load a saved state" = "Charger un état enregistré"
"Save preset" = "Enregistrer le preset"
"Load a preset" = "Charger un preset"
"Untitled" = "Sans titre"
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

"GCC-PHAT stereo and quad alignment dashboard" = "Tableau d'alignement GCC-PHAT stereo et quad"
"Controls" = "Commandes"
"Enable compensation" = "Activer la compensation"
"Adaptive FIR match" = "Correspondance FIR adaptative"
"Reference channel" = "Canal de reference"
"Phase assist" = "Assistance de phase"
"Adaptive mode" = "Mode adaptatif"
"Adaptive taps" = "Taps adaptatifs"
"Analysis window" = "Fenetre d'analyse"
"Frame rate" = "Cadence d'image"
"Signal threshold" = "Seuil du signal"
"Confidence floor" = "Seuil de confiance"
"Reacts sooner  <->  Waits longer" = "Reagit plus vite  <->  Attend plus longtemps"
"Adaptive mix" = "Melange adaptatif"
"Adaptive strength" = "Force adaptative"
"Compensation range" = "Plage de compensation"
"Quick guide" = "Guide rapide"
"Alignment Overview" = "Vue d'ensemble de l'alignement"
"Added delay" = "Retard ajoute"
"Output skew" = "Decalage de sortie"
"Analyzer" = "Analyseur"
"Phase Assist" = "Assistance de phase"
"Adaptive FIR" = "FIR adaptatif"
"Polarity summary" = "Resume de polarite"
"Worst correlation (post)" = "Pire correlation (post)"
"samples" = "echantillons"
"taps" = "taps"
"fps" = "ips"
"Off" = "Desactive"
"Auto" = "Auto"
"Broad" = "Large"
"Cascade" = "Cascade"
"Learn" = "Apprendre"
"Freeze" = "Geler"
"Channel" = "Canal"
"Unavailable" = "Indisponible"
"Not active in current layout" = "Inactif dans la configuration actuelle"
"Target compensation" = "Compensation cible"
"Applied compensation" = "Compensation appliquee"
"Input" = "Entree"
"Output" = "Sortie"
"Confidence" = "Confiance"
"Polarity" = "Polarite"
"Correlation" = "Correlation"
"Reference path" = "Chemin de reference"
"Measured path" = "Chemin mesure"
"Reference lane" = "Voie de reference"
"Waiting for estimate" = "Attente d'une estimation"
"Filling analysis window" = "Remplissage de la fenetre d'analyse"
"Signal below threshold" = "Signal sous le seuil"
"Lag estimate is ambiguous" = "L'estimation du retard est ambigue"
"Late by" = "En retard de"
"Early by" = "En avance de"
"reference inverted" = "reference inversee"
"reference path" = "chemin de reference"
"waiting for history" = "attente de l'historique"
"need signal" = "signal requis"
"need stable lag" = "retard stable requis"
"inverse corrected" = "inversion corrigee"
"potential inverse" = "inversion possible"
"manual invert" = "inversion manuelle"
"normal" = "normal"
"anchor path" = "chemin d'ancrage"
"Need measured path" = "Chemin mesure requis"
"Waiting for history" = "Attente de l'historique"
"Potential inverse on" = "Inversion possible sur"
"path" = "chemin"
"paths" = "chemins"
"Inverse corrected on" = "Inversion corrigee sur"
"Manual invert on" = "Inversion manuelle sur"
"No measured signal" = "Aucun signal mesure"
"Waiting for stable lag" = "Attente d'un retard stable"
"No inverse warnings" = "Aucun avertissement d'inversion"
"Bypassed" = "Contourne"
"Listening" = "Ecoute"
"Need signal" = "Signal requis"
"Ambiguous" = "Ambigu"
"Locked" = "Verrouille"
"Adjusting" = "Ajustement"
"Learning" = "Apprentissage"
"Ready" = "Pret"
"Armed" = "Arme"
"Settled" = "Stabilise"
"Pre" = "Avant"
"Post" = "Apres"
"Idle" = "Au repos"
"Hold" = "Maintien"
"Frozen" = "Gele"
"Freeze ready" = "Pret a geler"
"Frozen idle" = "Gele au repos"
"Gathering history" = "Collecte de l'historique"
"floor" = "seuil"
"phase off" = "phase desactivee"
"phase" = "phase"
"Need stable signal" = "Signal stable requis"
"Before FIR" = "Avant le FIR"
"After FIR" = "Apres le FIR"
"Before assist" = "Avant l'assistance"
"After assist" = "Apres l'assistance"
"phase broad armed" = "phase large prete"
"phase cascade armed" = "phase cascade prete"
"Hover any control or readout to see what it means. Lower output skew is better, while added delay shows the latency introduced to align the paths." = "Survolez n'importe quel controle ou affichage pour voir sa signification. Un decalage de sortie plus faible est preferable, tandis que le retard ajoute montre la latence introduite pour aligner les chemins."
"This card shows one input path. The reference path is the timing anchor, and every other path is delay-compensated against it." = "Cette carte montre un chemin d'entree. Le chemin de reference sert d'ancre temporelle, et tous les autres chemins sont compenses en retard par rapport a lui."
"Reference path means this lane is the timing anchor. Measured path means this lane is being compensated against the reference." = "Chemin de reference signifie que cette voie sert d'ancre temporelle. Chemin mesure signifie que cette voie est compensee par rapport a la reference."
"Measured lag before compensation. If the measured path is late, the plugin delays the earlier path to meet it." = "Retard mesure avant compensation. Si le chemin mesure arrive en retard, le plugin retarde le chemin plus tot pour les faire se rejoindre."
"The compensation the analyzer currently wants for this path, based on the latest accepted lag estimate." = "La compensation que l'analyseur veut actuellement pour ce chemin, selon la derniere estimation de retard acceptee."
"The delay that is actually being applied right now. This can briefly trail the target while the plugin smooths the transition." = "Le retard qui est reellement applique en ce moment. Il peut rester brievement derriere la cible pendant que le plugin lisse la transition."
"Input level for this path over the current input block. If the signal stays below the threshold, the analyzer will not trust it." = "Niveau d'entree de ce chemin sur le bloc actuel. Si le signal reste sous le seuil, l'analyseur ne lui fera pas confiance."
"Output level for this path after compensation, phase assist, adaptive FIR, and any manual polarity inversion." = "Niveau de sortie de ce chemin apres compensation, assistance de phase, FIR adaptatif et inversion manuelle de polarite."
"How sure the analyzer is that the detected lag is reliable. Higher is better." = "A quel point l'analyseur est sur que le retard detecte est fiable. Plus eleve est mieux."
"Output level for this path after all active processing." = "Niveau de sortie de ce chemin apres tout le traitement actif."
"Applied compensation for this path, shown relative to the current compensation range." = "Compensation appliquee pour ce chemin, affichee par rapport a la plage actuelle de compensation."
"Polarity status for this path relative to the reference after the analyzer has aligned the lag. It warns when the path may be inverted." = "Etat de polarite de ce chemin par rapport a la reference apres l'alignement du retard. Il avertit lorsque le chemin peut etre inverse."
"Post-compensation similarity between this path and the reference at zero lag. Closer to +1 means they are lining up well." = "Similarite entre ce chemin et la reference apres compensation a retard nul. Plus pres de +1 signifie qu'ils s'alignent bien."
"Manually invert this path's polarity. This is applied after delay compensation so you can correct an obviously inverted mic without disturbing the lag estimate." = "Inverse manuellement la polarite de ce chemin. Ceci s'applique apres la compensation de retard pour corriger un micro clairement inverse sans perturber l'estimation du retard."
"Turns delay compensation on or off. When bypassed, the plugin still analyzes but stops adding alignment delay." = "Active ou desactive la compensation de retard. En mode contourne, le plugin continue d'analyser mais cesse d'ajouter du retard d'alignement."
"The analyzer always runs in the reverb-robust tracking mode now. It favors the direct sound and tries not to jump toward strong reflections or wet tails." = "L'analyseur fonctionne maintenant toujours en mode de suivi robuste a la reverb. Il privilegie le son direct et essaie d'eviter les sauts vers les fortes reflexions ou les queues humides."
"Phase Assist is the optional post-delay phase correction stage. Broad uses one gentle all-pass section, while Cascade uses a two-band all-pass chain that can follow more complex residual phase mismatch. Off leaves the signal untouched after delay alignment." = "Phase Assist est l'etage optionnel de correction de phase apres le retard. Large utilise une section all-pass douce, tandis que Cascade utilise une chaine all-pass a deux bandes pouvant suivre un desaccord residuel de phase plus complexe. Desactive laisse le signal intact apres l'alignement du retard."
"Enables the optional post-alignment adaptive FIR matcher. The Adaptive FIR tile compares correlation before this stage and after it, so you can judge whether the FIR is helping." = "Active l'ajustement FIR adaptatif optionnel apres alignement. La tuile Adaptive FIR compare la correlation avant cette etape et apres celle-ci afin que vous puissiez juger si le FIR aide."
"Selects which input path acts as the timing anchor. All other paths are delay-compensated against this one." = "Selectionne le chemin d'entree qui agit comme ancre temporelle. Tous les autres chemins sont compenses en retard par rapport a celui-ci."
"Off bypasses the adaptive FIR stage. Auto learns only during stable, high-confidence sections and keeps updating the match. Hold stops learning and keeps the current filter shape." = "Desactive contourne l'etage FIR adaptatif. Auto apprend seulement pendant des sections stables et de forte confiance et continue d'actualiser l'ajustement. Maintien arrete l'apprentissage et conserve la forme actuelle du filtre."
"How much audio the analyzer uses at once. Larger windows are more robust and allow larger delay corrections, while smaller windows react faster but reduce the range." = "Quantite d'audio utilisee par l'analyseur a la fois. De plus grandes fenetres sont plus robustes et permettent des corrections de retard plus importantes, tandis que de plus petites fenetres reagissent plus vite mais reduisent la plage."
"How long the adaptive FIR is allowed to be. More taps can match more complex mic or room coloration, but they also use more CPU and can be easier to overfit." = "Quelle longueur le FIR adaptatif peut utiliser. Davantage de taps peuvent mieux suivre une coloration plus complexe de micro ou de piece, mais ils utilisent aussi plus de CPU et peuvent plus facilement surajuster."
"Used to convert added delay into film frames. It does not affect the DSP, only the displayed frame readout." = "Utilise pour convertir le retard ajoute en images film. Cela n'affecte pas le DSP, seulement l'affichage en images."
"Minimum input level in dBFS needed before the analyzer trusts the material. Raise it to ignore weak noise; lower it if the plugin is refusing soft dialogue." = "Niveau d'entree minimal en dBFS necessaire avant que l'analyseur fasse confiance au materiel. Augmentez-le pour ignorer un bruit faible; baissez-le si le plugin refuse un dialogue doux."
"Minimum certainty required before a lag estimate is accepted. Move left to let the delay update faster. Move right to hold steadier and reject shaky guesses more often." = "Certitude minimale requise avant qu'une estimation de retard soit acceptee. Deplacez a gauche pour que le retard se mette a jour plus vite. Deplacez a droite pour le maintenir plus stable et rejeter plus souvent les suppositions incertaines."
"Wet/dry balance for the adaptive FIR stage. Lower values keep the correction subtle, while higher values make the learned match more audible." = "Balance wet/dry pour l'etage FIR adaptatif. Des valeurs plus faibles gardent la correction subtile, tandis que des valeurs plus elevees rendent l'ajustement appris plus audible."
"Controls how hard the adaptive FIR is allowed to learn. Softer settings learn more gently and stay closer to the original mic, while more aggressive settings learn faster and allow stronger correction." = "Controle a quel point le FIR adaptatif peut apprendre fortement. Des reglages plus doux apprennent plus delicatement et restent plus proches du micro original, tandis que des reglages plus agressifs apprennent plus vite et permettent une correction plus forte."
"The largest delay the plugin can correct with the current analysis window. Smaller analysis windows reduce this range." = "Le plus grand retard que le plugin peut corriger avec la fenetre d'analyse actuelle. De plus petites fenetres reduisent cette plage."
"Extra latency currently being added to align the active paths. This is the number to watch if you care about monitoring delay or frame offset to picture." = "Latence supplementaire actuellement ajoutee pour aligner les chemins actifs. C'est le nombre a surveiller si le retard de monitoring ou le decalage en images par rapport a l'image comptent pour vous."
"Residual mismatch after processing. Lower is better. If compensation is working well, this should settle near zero." = "Desaccord residuel apres traitement. Plus faible est mieux. Si la compensation fonctionne bien, ceci devrait se stabiliser pres de zero."
"Adaptive FIR compares correlation before the FIR stage and after it. Armed shows how close Auto mode is to having enough stable material to learn, and Settled shows how close the filter is to stopping its movement so Hold can safely keep it there." = "Le FIR adaptatif compare la correlation avant l'etage FIR et apres celui-ci. Arme montre a quel point le mode Auto est proche d'avoir assez de matiere stable pour apprendre, et Stabilise montre a quel point le filtre est proche d'arreter son mouvement afin que Maintien puisse le conserver en securite."
"Adaptive FIR status. Warmup shows how close the learner is to engaging, shape shows how far the current filter has moved away from dry passthrough, and move shows how much the learned filter is still changing before it settles enough to freeze." = "Etat du FIR adaptatif. La correlation est comparee avant l'etage FIR et apres celui-ci. Pret montre a quel point l'apprenant est proche de s'activer, et Stabilise montre a quel point le filtre est proche d'arreter son mouvement afin qu'il soit sur de le geler."
"Phase Assist compares correlation before this stage and after this stage. The grey marker is before the all-pass correction, and the colored marker is after it. If the colored marker moves to the right, Phase Assist helped." = "Phase Assist compare la correlation avant cette etape et apres cette etape. Le marqueur gris est avant la correction all-pass, et le marqueur colore est apres celle-ci. Si le marqueur colore se deplace vers la droite, Phase Assist a aide."
"Shows the weakest post-compensation correlation across all measured paths. Closer to +1 means the worst remaining path is still lining up well with the reference." = "Montre la correlation post-compensation la plus faible parmi tous les chemins mesures. Plus pres de +1 signifie que le pire chemin restant s'aligne encore bien avec la reference."
"This overview summarizes all measured paths together: analyzer state, total added delay, residual skew, polarity warnings, and the weakest post-compensation correlation." = "Cette vue d'ensemble resume tous les chemins mesures: etat de l'analyseur, retard ajoute total, decalage residuel, avertissements de polarite et correlation post-compensation la plus faible."
)translations";

    constexpr std::array languageChoices {
        LanguageChoice {LanguageOption::englishUs, "en-US", "English (U.S.)", nullptr},
        LanguageChoice {LanguageOption::spanishPr, "es-PR", "Español (Puerto Rico)", spanishPrTranslations},
        LanguageChoice {LanguageOption::frenchCa, "fr-CA", "Français (Canada)", frenchCaTranslations},
    };

    constexpr std::array appearanceChoices {
        AppearanceChoice {AppearanceMode::system, "system", "System"},
        AppearanceChoice {AppearanceMode::dark, "dark", "Dark"},
        AppearanceChoice {AppearanceMode::light, "light", "Light"},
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

    int menuIdForAppearance(AppearanceMode mode) noexcept
    {
        for(size_t index = 0; index < appearanceChoices.size(); ++index) {
            if(appearanceChoices[index].mode == mode) {
                return appearanceMenuBaseId + static_cast<int>(index);
            }
        }

        return appearanceMenuBaseId;
    }

    LanguageOption languageForMenuId(int menuId) noexcept
    {
        const auto index = juce::jlimit(0, static_cast<int>(languageChoices.size()) - 1, menuId - languageMenuBaseId);
        return languageChoices[static_cast<size_t>(index)].option;
    }

    AppearanceMode appearanceForMenuId(int menuId) noexcept
    {
        const auto index =
            juce::jlimit(0, static_cast<int>(appearanceChoices.size()) - 1, menuId - appearanceMenuBaseId);
        return appearanceChoices[static_cast<size_t>(index)].mode;
    }

    AppearanceMode parseAppearanceCode(const juce::String& code) noexcept
    {
        for(const auto& choice : appearanceChoices) {
            if(code.equalsIgnoreCase(choice.storageCode)) {
                return choice.mode;
            }
        }

        return AppearanceMode::dark;
    }

    const AppearanceChoice& getAppearanceChoice(AppearanceMode mode) noexcept
    {
        for(const auto& choice : appearanceChoices) {
            if(choice.mode == mode) {
                return choice;
            }
        }

        return appearanceChoices[1];
    }

    bool standaloneUsesDarkAppearance() noexcept
    {
        switch(AudioPluginAudioProcessorEditor::getGlobalAppearanceMode()) {
            case AppearanceMode::system:
                return juce::Desktop::getInstance().isDarkModeActive();
            case AppearanceMode::light:
                return false;
            case AppearanceMode::dark:
            default:
                return true;
        }
    }

    juce::Colour standaloneBackgroundColour() noexcept
    {
        return standaloneUsesDarkAppearance() ? juce::Colour::fromRGB(0x12, 0x15, 0x17)
                                              : juce::Colour::fromRGB(0xF4, 0xF6, 0xF6);
    }

    class StandaloneLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        StandaloneLookAndFeel()
        {
            setColour(juce::PopupMenu::backgroundColourId, juce::Colour::fromRGB(0x15, 0x19, 0x1B));
            setColour(juce::PopupMenu::textColourId, juce::Colour::fromRGB(0xE1, 0xE5, 0xE5));
            setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour::fromRGB(0x34, 0x30, 0x4A));
            setColour(juce::PopupMenu::highlightedTextColourId, juce::Colour::fromRGB(0xF0, 0xF5, 0xF5));
        }
    };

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
        juce::Array<juce::StandalonePluginHolder::PluginInOuts> channels;

        for(int channelCount = standaloneMaximumChannelCount; channelCount >= 2; --channelCount) {
            channels.add({static_cast<short>(channelCount), static_cast<short>(channelCount)});
        }

        return channels;
    }

    class StandaloneAudioSettingsComponent final : public juce::Component
    {
    public:
        StandaloneAudioSettingsComponent(juce::StandalonePluginHolder& pluginHolder,
                                         juce::AudioDeviceManager& deviceManagerToUse,
                                         int maxAudioInputChannels,
                                         int maxAudioOutputChannels)
            : owner(pluginHolder),
              deviceSelector(deviceManagerToUse,
                             0,
                             maxAudioInputChannels,
                             0,
                             maxAudioOutputChannels,
                             false,
                             false,
                             true,
                             false),
              shouldMuteLabel({}, TRANS("Feedback Loop:")),
              shouldMuteButton(TRANS("Mute audio input"))
        {
            setOpaque(true);

            shouldMuteButton.setClickingTogglesState(true);
            shouldMuteButton.getToggleStateValue().referTo(owner.getMuteInputValue());

            addAndMakeVisible(deviceSelector);

            if(owner.getProcessorHasPotentialFeedbackLoop()) {
                addAndMakeVisible(shouldMuteButton);
                addAndMakeVisible(shouldMuteLabel);
                shouldMuteLabel.attachToComponent(&shouldMuteButton, true);
            }
        }

        void paint(juce::Graphics& g) override
        {
            g.fillAll(standaloneBackgroundColour());
        }

        void resized() override
        {
            const juce::ScopedValueSetter<bool> scope(isResizing, true);

            auto bounds = getLocalBounds();

            if(owner.getProcessorHasPotentialFeedbackLoop()) {
                const auto itemHeight = deviceSelector.getItemHeight();
                auto extra = bounds.removeFromTop(itemHeight);
                const auto separatorHeight = itemHeight >> 1;

                shouldMuteButton.setBounds(juce::Rectangle<int>(
                    extra.proportionOfWidth(0.35f), separatorHeight, extra.proportionOfWidth(0.60f), itemHeight));
                bounds.removeFromTop(separatorHeight);
            }

            deviceSelector.setBounds(bounds);
        }

        void childBoundsChanged(juce::Component* childComp) override
        {
            if(! isResizing && childComp == &deviceSelector) {
                setToRecommendedSize();
            }
        }

        void setToRecommendedSize()
        {
            const auto extraHeight = [&] {
                if(! owner.getProcessorHasPotentialFeedbackLoop()) {
                    return 0;
                }

                const auto itemHeight = deviceSelector.getItemHeight();
                return itemHeight + (itemHeight >> 1);
            }();

            setSize(getWidth(), deviceSelector.getHeight() + extraHeight);
        }

    private:
        juce::StandalonePluginHolder& owner;
        juce::AudioDeviceSelectorComponent deviceSelector;
        juce::Label shouldMuteLabel;
        juce::ToggleButton shouldMuteButton;
        bool isResizing = false;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StandaloneAudioSettingsComponent)
    };

    class LocalisedStandaloneWindow : public juce::DocumentWindow,
                                      private juce::Button::Listener,
                                      private juce::MenuBarModel
    {
    public:
        using PluginInOuts = juce::StandalonePluginHolder::PluginInOuts;

        LocalisedStandaloneWindow(const juce::String& title,
                                  juce::Colour backgroundColour,
                                  juce::PropertySet* settingsToUse,
                                  bool takeOwnershipOfSettings,
                                  LanguageOption language,
                                  std::function<void(LanguageOption)> onLanguageSelectedIn,
                                  AppearanceMode appearance,
                                  std::function<void(AppearanceMode)> onAppearanceSelectedIn,
                                  const juce::String& preferredDefaultDeviceName = {},
                                  const juce::AudioDeviceManager::AudioDeviceSetup* preferredSetupOptions = nullptr,
                                  const juce::Array<PluginInOuts>& constrainToConfiguration = {},
                                  bool autoOpenMidiDevices = false)
            : juce::DocumentWindow(title,
                                   backgroundColour,
                                   juce::DocumentWindow::closeButton | juce::DocumentWindow::minimiseButton
                                       | juce::DocumentWindow::maximiseButton),
              optionsButton(TRANS("Options")),
              currentLanguage(language),
              onLanguageSelected(std::move(onLanguageSelectedIn)),
              currentAppearance(appearance),
              onAppearanceSelected(std::move(onAppearanceSelectedIn))
        {
            const auto hasSavedPluginState =
                settingsToUse != nullptr && settingsToUse->containsKey(pluginStateStorageKey);
            setLookAndFeel(&standaloneLookAndFeel);
            setConstrainer(&decoratorConstrainer);
    #if JUCE_MAC
            setUsingNativeTitleBar(true);
            setTitleBarButtonsRequired(juce::DocumentWindow::allButtons, true);
            setTitleBarTextCentred(true);
    #else
            setTitleBarButtonsRequired(juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton, false);
    #endif

    #if ! JUCE_MAC
            juce::Component::addAndMakeVisible(optionsButton);
            optionsButton.addListener(this);
            optionsButton.setTriggeredOnMouseDown(true);
    #endif

            AudioPluginAudioProcessorEditor::setGlobalAppearanceMode(currentAppearance);
            pluginHolder = std::make_unique<juce::StandalonePluginHolder>(settingsToUse,
                                                                          takeOwnershipOfSettings,
                                                                          preferredDefaultDeviceName,
                                                                          preferredSetupOptions,
                                                                          constrainToConfiguration,
                                                                          autoOpenMidiDevices);

            if(! hasSavedPluginState) {
                if(auto* processor = dynamic_cast<AudioPluginAudioProcessor*>(getAudioProcessor())) {
                    processor->setAppearanceMode(currentAppearance);
                }
            } else if(auto* processor = dynamic_cast<AudioPluginAudioProcessor*>(getAudioProcessor())) {
                currentAppearance = processor->getAppearanceMode();
                AudioPluginAudioProcessorEditor::setGlobalAppearanceMode(currentAppearance);
            }

            updateContent();
            setBackgroundColour(standaloneBackgroundColour());

            const auto windowBounds = [this]() -> juce::Rectangle<int> {
                const auto width = getWidth();
                const auto height = getHeight();
                const auto& displays = juce::Desktop::getInstance().getDisplays();

                if(auto* props = pluginHolder->settings.get()) {
                    constexpr auto defaultValue = -100;
                    const auto x = props->getIntValue("windowX", defaultValue);
                    const auto y = props->getIntValue("windowY", defaultValue);

                    if(x != defaultValue && y != defaultValue) {
                        const auto screenLimits =
                            displays.getDisplayForRect({x, y, width, height})->userBounds.getSmallestIntegerContainer();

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

                const auto displayArea = displays.getPrimaryDisplay()->userBounds.getSmallestIntegerContainer();
                return {displayArea.getCentreX() - (width / 2), displayArea.getCentreY() - (height / 2), width, height};
            }();

            setBoundsConstrained(windowBounds);

            if(auto* processor = getAudioProcessor()) {
                if(auto* editor = processor->getActiveEditor()) {
    #if JUCE_MAC
                    juce::ignoreUnused(editor);
                    setResizable(true, false);
                    setResizeLimits(825, 488, 2200, 1300);
    #else
                    setResizable(editor->isResizable(), false);
                    setResizeLimits(825, 488, 2200, 1300);
    #endif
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
            setLookAndFeel(nullptr);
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
            juce::DialogWindow::LaunchOptions options;

            auto content = std::make_unique<StandaloneAudioSettingsComponent>(*pluginHolder,
                                                                              pluginHolder->deviceManager,
                                                                              standaloneMaximumChannelCount,
                                                                              standaloneMaximumChannelCount);
            content->setSize(500, 550);
            content->setToRecommendedSize();

            options.content.setOwned(content.release());
            options.dialogTitle = TRANS("Audio Settings");
            options.dialogBackgroundColour = standaloneBackgroundColour();
            options.escapeKeyTriggersCloseButton = true;
            options.useNativeTitleBar = true;
            options.resizable = false;
            options.launchAsync();
        }

        void savePluginState()
        {
            pluginHolder->savePluginState();
        }

        void setLanguage(LanguageOption language)
        {
            currentLanguage = language;
        }

        void setAppearanceMode(AppearanceMode appearance)
        {
            currentAppearance = appearance;
            if(auto* processor = dynamic_cast<AudioPluginAudioProcessor*>(getAudioProcessor())) {
                processor->setAppearanceMode(appearance);
            }

            AudioPluginAudioProcessorEditor::setGlobalAppearanceMode(appearance);
            if(auto* editor = dynamic_cast<AudioPluginAudioProcessorEditor*>(getAudioProcessor()->getActiveEditor())) {
                editor->refreshAppearance();
            }
            setBackgroundColour(standaloneBackgroundColour());
            menuItemsChanged();
            resized();
            repaint();
        }

        void refreshTranslations()
        {
    #if ! JUCE_MAC
            optionsButton.setButtonText(TRANS("Options"));
    #endif

            if(auto* content = dynamic_cast<MainContentComponent*>(getContentComponent())) {
                content->refreshTranslations();
            }

            menuItemsChanged();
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
            if(auto* processor = dynamic_cast<AudioPluginAudioProcessor*>(getAudioProcessor())) {
                processor->setAppearanceMode(currentAppearance);
            }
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

    #if ! JUCE_MAC
            const auto buttonHeight = getTitleBarHeight() - 8;
            optionsButton.changeWidthToFitText(buttonHeight);
            const auto buttonWidth = juce::jmax(minimumOptionsButtonWidth, optionsButton.getWidth() + 18);
            optionsButton.setBounds(8, 6, buttonWidth, buttonHeight);
    #endif
        }

        juce::MenuBarModel* getMenuBarModel() noexcept
        {
            return this;
        }

    private:
        enum MenuCommandIds {
            menuAudioSettings = 1,
            menuOpenUserGuide,
        };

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
                             ? owner.getAudioProcessor()->createEditorAndMakeActive()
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
                if(auto* dashboardEditor =
                       dynamic_cast<didi_compensate::AudioPluginAudioProcessorEditor*>(editor.get())) {
                    dashboardEditor->refreshTranslatedStrings();
                }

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

            juce::Rectangle<int> getEditorBounds() const
            {
                if(editor != nullptr) {
                    return editor->getBounds();
                }

                return {};
            }

            void setEditorSize(int width, int height)
            {
                if(editor == nullptr) {
                    return;
                }

                auto newBounds = editor->getBounds();
                newBounds.setSize(width, height);
                editor->setBoundsConstrained(newBounds);
                handleMovedOrResized();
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
            if(getContentComponent() != nullptr) {
                decoratorConstrainer.setMainContentComponent(nullptr);
                clearContentComponent();
            }

            auto* content = new MainContentComponent(*this);
            decoratorConstrainer.setMainContentComponent(content);
            setContentOwned(content, true);
        }

        MainContentComponent* getMainContentComponent() const noexcept
        {
            return dynamic_cast<MainContentComponent*>(getContentComponent());
        }

        juce::Rectangle<int> getCurrentEditorBounds() const
        {
            if(auto* content = getMainContentComponent()) {
                return content->getEditorBounds();
            }

            return {};
        }

        void applyWindowSize(int width, int height)
        {
            if(auto* content = getMainContentComponent()) {
                content->setEditorSize(width, height);
            }
        }

        void buttonClicked(juce::Button*) override
        {
            createOptionsMenu().showMenuAsync(juce::PopupMenu::Options(),
                                              juce::ModalCallbackFunction::forComponent(menuCallback, this));
        }

        juce::StringArray getMenuBarNames() override
        {
            return {TRANS("Audio"), TRANS("Window"), TRANS("Help"), TRANS("Language")};
        }

        juce::PopupMenu getMenuForIndex(int topLevelMenuIndex, const juce::String&) override
        {
            switch(topLevelMenuIndex) {
                case 0:
                    return createAudioMenu();
                case 1:
                    return createWindowMenu();
                case 2:
                    return createHelpMenu();
                case 3:
                    return createLanguageMenu();
                default:
                    return {};
            }
        }

        void menuItemSelected(int menuItemID, int /*topLevelMenuIndex*/) override
        {
            handleMenuResult(menuItemID);
        }

        juce::PopupMenu createLanguageMenu() const
        {
            juce::PopupMenu languageMenu;

            for(const auto& choice : languageChoices) {
                languageMenu.addItem(
                    menuIdForLanguage(choice.option), choice.displayName, true, currentLanguage == choice.option);
            }

            return languageMenu;
        }

        juce::PopupMenu createAudioMenu() const
        {
            juce::PopupMenu menu;
            menu.addItem(menuAudioSettings, TRANS("Audio Settings..."));
            return menu;
        }

        juce::PopupMenu createWindowSizeMenu() const
        {
            juce::PopupMenu windowMenu;
            const auto currentBounds = getCurrentEditorBounds();

            for(const auto& choice : windowSizeChoices) {
                const auto isSelected =
                    currentBounds.getWidth() == choice.width && currentBounds.getHeight() == choice.height;
                windowMenu.addItem(choice.menuId, choice.label, true, isSelected);
            }

            return windowMenu;
        }

        juce::PopupMenu createAppearanceMenu() const
        {
            juce::PopupMenu appearanceMenu;
            const auto selectedAppearance = [&]() {
                if(auto* processor = dynamic_cast<AudioPluginAudioProcessor*>(getAudioProcessor())) {
                    return processor->getAppearanceMode();
                }

                return currentAppearance;
            }();

            for(const auto& choice : appearanceChoices) {
                appearanceMenu.addItem(menuIdForAppearance(choice.mode),
                                       TRANS(choice.displayName),
                                       true,
                                       selectedAppearance == choice.mode);
            }

            return appearanceMenu;
        }

        juce::PopupMenu createWindowMenu() const
        {
            juce::PopupMenu windowMenu;
            windowMenu.addSubMenu(TRANS("Resize"), createWindowSizeMenu());
            windowMenu.addSubMenu(TRANS("Appearance"), createAppearanceMenu());
            return windowMenu;
        }

        juce::PopupMenu createHelpMenu() const
        {
            juce::PopupMenu helpMenu;
            helpMenu.addItem(menuOpenUserGuide, TRANS("Open user guide"));
            return helpMenu;
        }

        juce::PopupMenu createOptionsMenu() const
        {
            juce::PopupMenu menu;
            menu.addSubMenu(TRANS("Audio"), createAudioMenu());
            menu.addSubMenu(TRANS("Window"), createWindowMenu());
            menu.addSubMenu(TRANS("Help"), createHelpMenu());
            menu.addSubMenu(TRANS("Language"), createLanguageMenu());
            return menu;
        }

        void handleMenuResult(int result)
        {
            if(result >= appearanceMenuBaseId
               && result < appearanceMenuBaseId + static_cast<int>(appearanceChoices.size())) {
                const auto selectedAppearance = appearanceForMenuId(result);
                if(selectedAppearance != currentAppearance && onAppearanceSelected) {
                    onAppearanceSelected(selectedAppearance);
                }
                return;
            }

            if(result >= windowSizeMenuBaseId
               && result < windowSizeMenuBaseId + static_cast<int>(windowSizeChoices.size())) {
                for(const auto& choice : windowSizeChoices) {
                    if(choice.menuId == result) {
                        applyWindowSize(choice.width, choice.height);
                        break;
                    }
                }
                return;
            }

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
                case menuAudioSettings:
                    showAudioSettingsDialog();
                    break;
                case menuOpenUserGuide:
                    AudioPluginAudioProcessorEditor::openUserGuide();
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
        StandaloneLookAndFeel standaloneLookAndFeel;
        DecoratorConstrainer decoratorConstrainer;
        LanguageOption currentLanguage;
        std::function<void(LanguageOption)> onLanguageSelected;
        AppearanceMode currentAppearance;
        std::function<void(AppearanceMode)> onAppearanceSelected;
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
            currentAppearance = getSavedAppearance();
            applyLanguage(currentLanguage);
            AudioPluginAudioProcessorEditor::setGlobalAppearanceMode(currentAppearance);

            mainWindow.reset(createWindow());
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
        LocalisedStandaloneWindow* createWindow()
        {
            return new LocalisedStandaloneWindow(
                getApplicationName(),
                standaloneBackgroundColour(),
                appProperties.getUserSettings(),
                false,
                currentLanguage,
                [this](LanguageOption selectedLanguage) { setLanguage(selectedLanguage); },
                currentAppearance,
                [this](AppearanceMode selectedAppearance) { setAppearance(selectedAppearance); },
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

        AppearanceMode getSavedAppearance()
        {
            if(auto* settings = appProperties.getUserSettings()) {
                return parseAppearanceCode(
                    settings->getValue(appearanceStorageKey, getAppearanceChoice(AppearanceMode::dark).storageCode));
            }

            return AppearanceMode::dark;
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

        void setAppearance(AppearanceMode appearance)
        {
            currentAppearance = appearance;

            if(auto* settings = appProperties.getUserSettings()) {
                settings->setValue(appearanceStorageKey, getAppearanceChoice(appearance).storageCode);
            }

            AudioPluginAudioProcessorEditor::setGlobalAppearanceMode(appearance);

            if(mainWindow != nullptr) {
                mainWindow->setAppearanceMode(appearance);
            }

            appProperties.saveIfNeeded();
        }

        const juce::String appName {juce::CharPointer_UTF8(JucePlugin_Name)};
        juce::ApplicationProperties appProperties;
        std::unique_ptr<LocalisedStandaloneWindow> mainWindow;
        LanguageOption currentLanguage = LanguageOption::englishUs;
        AppearanceMode currentAppearance = AppearanceMode::dark;
    };
} // namespace
} // namespace didi_compensate::standalone

juce::JUCEApplicationBase* juce_CreateApplication()
{
    return new didi_compensate::standalone::LocalisedStandaloneApplication();
}

#endif
