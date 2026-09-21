# Standalone Shell

`StandaloneApp.cpp` starts JUCE, migrates the old settings file, installs the
native menu, and coordinates preferences and shutdown. It does not draw controls
or manage audio callbacks.

The shell lives under `standalone/`:

| Object                | Responsibility                                                                                                                        |
| --------------------- | ------------------------------------------------------------------------------------------------------------------------------------- |
| `Window`              | Owns the JUCE audio holder, hosts the editor, and connects menu actions.                                                              |
| `EditorHost`          | Owns the processor editor, feedback notification, and resize/listener wiring. Borrows the processor.                                  |
| `MenuModel`           | Builds menus and dispatches selections through an actions interface. Reads current state when needed; never caches an editor pointer. |
| `AudioSettingsDialog` | Keeps one device-settings dialog open and closes it before its dependencies die.                                                      |
| `AudioSettingsPanel`  | Displays audio channels and the feedback-mute control. MIDI controls remain disabled.                                                 |
| `Theme`               | Standalone control drawing and colours. Does not change the plugin editor's rendering.                                                |
| `Preferences`         | Reads and writes the existing language/appearance keys in a borrowed property set.                                                    |
| `Localization`        | Holds the unchanged translation catalog and installs JUCE's process-wide mappings.                                                    |

## Lifetime

All shell operations run on JUCE's message thread. The audio holder still owns
the device manager and processor and runs playback as before. No DSP work or
audio-thread synchronization moved into the shell.

Shutdown detaches the native menu first. The window closes its audio dialog
synchronously, stops playback, detaches its resize constrainer, destroys the
editor, then destroys the holder. The theme and application settings outlive
their users. Closing a dialog only asynchronously is insufficient: its selector
can still reference the device manager during destruction.

The editor host removes its value and component listeners and calls
`editorBeingDeleted()` before releasing the editor. Popup callbacks use a safe
window pointer. Appearance menu selections use live processor state, including
changes made by the editor's sun/moon toggle.

## Build And Tests

`DidiStandaloneSupport` is an object target shared by the standalone executable
and `StandaloneTests`. The application entry point and audio-holder adapter
(`Window`) compile only into `AudioPlugin_Standalone`, not AU/VST3/AAX.

`StandaloneTests` covers preference reloads, translated menu structure, command
routing, all six resize choices, live appearance selection, editor/listener
teardown, and repeated audio-dialog opening and destruction. Dialog tests use
an uninitialized device manager: they do not open a microphone or output device.
They require a graphical desktop session and Window Server access on macOS;
a sandbox that hides displays cannot run the native-dialog case.

The real device picker, native macOS menu installation, and audio-device
permissions still need an application smoke test. These tests do not replace
hardware or DAW validation.
