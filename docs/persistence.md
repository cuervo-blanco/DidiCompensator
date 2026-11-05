# Persistence

Session state, its JSON schema, migrations and standalone preferences.

## Ownership

- Bytes ↔ `SessionState`, legacy XML decoding, every migration, the clamp:
  `JsonSerializer` (`plugin/include/DidiCompensator/JsonSerializer.h`,
  `plugin/src/JsonSerializer.cpp`), target `DidiPersistence`.
- Capturing and applying a `SessionState`:
  `AudioPluginAudioProcessor::captureSession` / `applySession`
  (`plugin/src/PluginProcessor.cpp`).
- Option tables, ranges and defaults:
  `plugin/include/DidiCompensator/processing/Options.h`.
- Parameter IDs: `plugin/include/DidiCompensator/ParameterIds.h`.
- Product identity: `plugin/include/DidiCompensator/ProductIdentity.h`;
  `pluginName` comes from `DIDICOMPENSATOR_PRODUCT_NAME` in
  `plugin/CMakeLists.txt`.

`DidiPersistence` builds without AudioProcessor, the editor or the plugin
wrapper; it takes its JUCE modules (core, audio basics) through `DidiAlignment`.
It decodes `AudioProcessor::copyXmlToBinary` containers itself;
`SessionIntegrationTest` checks that against JUCE.

## Schema

The current version is `currentStateVersion` in `plugin/src/JsonSerializer.cpp`
(11 at the time of writing). The serializer writes `stateVersion`, `productId`,
`pluginName`, then the parameters, per-channel enables and names, appearance
and, when valid for the selected tap count, `firCalibration`.

Most scalar parameters are stored under their parameter ID
(`compensationEnabled`, `referenceChannel` as a channel index,
`analysisThreshold`, `minimumConfidence`, `adaptiveFirEnabled`,
`adaptiveFirMix`, `adaptiveFirIntensity`, per-channel polarity and post gain).
Choice parameters are stored as indices under a different key:

| Parameter ID          | JSON key                   |
| --------------------- | -------------------------- |
| `analysisWindowSize`  | `analysisWindowIndex`      |
| `lookahead`           | `lookaheadIndex`           |
| `trackingResponse`    | `trackingResponseIndex`    |
| `framesPerSecond`     | `framesPerSecondIndex`     |
| `phaseAssistMode`     | `phaseAssistModeIndex`     |
| `adaptiveFirMode`     | `adaptiveFirModeIndex`     |
| `adaptiveFirTapCount` | `adaptiveFirTapCountIndex` |

Channel metadata keys are the prefixes `channelAlignmentEnabled` and
`channelName` followed by the one-based channel number. Audio history,
readiness counters and meter smoothing are never saved.

## Compatibility Rules

- Versions from 1 to `currentStateVersion` load; anything else fails with
  "Unsupported state version".
- Identity: a stored `productId` must equal `product_identity::id`. Without
  one, `pluginName` (missing counts as the current name) must be the current or
  legacy name, and version ≥ 8 requires `productId`. Otherwise: "State belongs
  to a different plugin".
- Before version 4 the threshold is a linear gain (converted to dBFS) and the
  FIR flag/mode are migrated: flag off → Off; flag on with mode ≤ 0 → Auto;
  flag on with mode ≥ 1 → Hold.
- Old measured-only polarity (`invertMeasuredPolarity`) maps to `focusChannel`
  when no per-channel polarity is stored.
- Fields added later fall back to defaults when absent: FIR calibration (v9),
  lookahead (v10, Off), tracking response (v11, Fast). A pre-v9 Hold preset
  cannot recover coefficients it never stored.
- Invalid numbers or calibration reject the **whole** preset before anything is
  applied; on failure the passed `SessionState` is untouched.
- Legacy XML (`Parameters` tree) replaces parameters, clears calibration and
  keeps names, enables and appearance.
- After migration, `normalizeRestoredParameters` clamps every parameter into
  its host domain. The exact clamp, rounding and NaN contract is the
  `deserialize` comment in `plugin/include/DidiCompensator/JsonSerializer.h`;
  do not restate it elsewhere.

Never reorder an option table in `Options.h`: old indices would silently change
meaning even though the JSON still parses.

## Save And Restore

```text
getStateInformation (off audio, holds sessionMutex)
  captureSession()
  read the latest calibration result (yield-retry), or the pending request
  JsonSerializer::serialize -> replaces the host's MemoryBlock

setStateInformation (off audio, inside ControlTransaction)
  captureSession()
  JsonSerializer::deserialize (JSON, else legacy XML); on failure return
  applySession(): parameters + metadata, new reset generation,
                  calibration request with a new generation
  audio keeps its previous Settings until the transaction ends
```

Default (`resetToDefaultState`) applies a default `SessionState`, appearance
included (dark), through the same `applySession` path. A rejected restore
returns `void`; the editor still remembers the chosen preset filename.

## Standalone Preferences

JUCE properties file `DidiCompensator.settings` (macOS: under
`~/Library/Application Support`). If it is missing and `DidiCompensate.settings`
exists, startup copies the old file (`plugin/src/StandaloneApp.cpp`).

- `standaloneLanguage`, `standaloneAppearance`: `plugin/src/standalone/Preferences.cpp`.
- `windowX`, `windowY`: `plugin/src/standalone/Window.cpp`.
- `filterState` (plugin state), `audioSetup`, `shouldMuteInput`: JUCE's
  `StandalonePluginHolder`.

Tests use isolated property sets; never use a developer's settings file as a
fixture.

## Fixtures And Tests

`test/ReliabilityTests/fixtures/` holds one synthetic JSON file per tested
schema (`didicompensate-v<N>.json`, plus `didicompensate-v1-unversioned.json`),
the golden file of the current schema, and
`didicompensate-legacy-parameters.xml`. They are not captured DAW sessions. The
v4 file pairs `"adaptiveFirEnabled": false` with Auto on purpose, to catch a
restore that reads the flag instead of the mode.

- `test/PersistenceTests/src/SessionSerializerTest.cpp` (`PersistenceTests`):
  the serializer alone; the golden file is reproduced byte for byte; the older
  JSON fixtures parse to migrated values.
- `test/ReliabilityTests/src/SessionFixtureTest.cpp` (`ReliabilityTests`):
  fixtures, including v4 and legacy XML, restored through the processor.
- `test/PluginProcessorTests/src/SessionIntegrationTest.cpp`
  (`PluginProcessorTest`): the serializer's parameter map covers the plugin
  exactly, the legacy XML container decodes as JUCE does, the saved name is the
  plugin name, and the restored domain is the host parameter domain.

`PersistenceTests` reads the fixtures from the ReliabilityTests directory
(`SESSION_FIXTURE_DIR` in `test/PersistenceTests/CMakeLists.txt`).
