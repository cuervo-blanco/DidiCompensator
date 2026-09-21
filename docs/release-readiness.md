# Release Readiness

There is no PACE integration in the app yet. The release tools distinguish an
unprotected development build from a protected candidate. Neither a successful
compile nor a signed installer proves that authorization works.

## 0.6.0 Milestone

This version marks the processing/standalone architecture and release-readiness
work, not completed licensing integration. Plugin identifiers and saved-state
formats are unchanged by the version bump. PACE, production signing/notarization,
clean-machine installation and actual DAW performance sign-off remain pending.

The 0.6.0 Release build, all 10 CTest suites and development-installer payload
verification passed locally. AU/VST3 validator results below remain from 0.5.15;
they are not claimed as validation of the rebuilt 0.6.0 wrappers.

The measurements below were recorded on 0.5.15. They are historical evidence,
not a protected 0.6.0 release sign-off. Rebuilt bundles require new fingerprints
and wrapper/installer validation before distribution.

## 0.6.1 Build Repair

The GitHub 0.6.0 build failed before tests ran. AppleClang 15's linker reported
`invalid use of branch fixup` in ReliabilityTests, PluginProcessorTest and
StandaloneTests. The standalone, AU, VST3 and AAX targets linked successfully.
This was a link failure, not a failing audio assertion or a signing failure.

CI now selects Xcode 16.2 explicitly, targets macOS 14.0 on Apple Silicon and
limits the build to three concurrent jobs. Configure, build and toolchain logs
are retained even on failure. The manual sanitizer workflow uses the same
toolchain. No DSP behavior or tests were removed to work around the failure.
The new tag must pass the entire pipeline before its installer is published;
the existing `v0.6.0` tag is not moved.

## 0.6.2 Test Monitor Repair

The 0.6.1 cloud build linked all targets with Xcode 16.2. CTest then exposed an
early crash in ReliabilityTests on macOS 14. Its test-only malloc hooks accessed
C++ thread-local storage, whose first lookup can allocate and re-enter the hook.
The hooks now use a pthread key, initialized outside interception; C++ thread
storage is touched only when starting/stopping a measurement. A fresh-thread
regression checks allocation counts and isolation from the observing thread.
The allocation guard remains enabled. This code is not linked into the product.

## 0.6.2 Release Verification

The [tag-triggered cloud run](https://github.com/cuervo-blanco/DidiCompensator/actions/runs/35631924697)
passed the Release build, all 10 CTest suites, AU/VST3 pluginval validation,
auval and installer payload checks. It published the
[0.6.2 development prerelease](https://github.com/cuervo-blanco/DidiCompensator/releases/tag/v0.6.2),
including a direct `.pkg` and the Apple Silicon development archive. The exact
0.6.2 local Release build, ten-suite run and development-candidate payload check
also passed.

These results supersede the failed 0.6.0/0.6.1 cloud attempts, not their tags.
They do not certify real DAW performance, clean-machine installation, retail
Pro Tools loading, Developer ID signing/notarization or PACE authorization.

## Historical Local Verification: 0.5.15

Product 0.5.15, Apple M1 Max, macOS 26.5.1:

- Full Release build and all 10 CTest suites passed.
- pluginval 1.0.4 level 5 passed for the exact packaged AU and VST3.
- Apple's `auval` passed; the installed AU matches the candidate bundle.
- Development `.pkg` payload, version and fixed installation destinations passed.
- Protected-mode preflight correctly failed without PACE/signing configuration.
- The release checklist remains blocked with 63 pending host, installer and
  licensing cases. Wrapper tests are not substituted for those observations.

Local reports and logs are under `build/release-readiness`. The package is
`candidate-final/DidiCompensator_0.5.15_development.pkg` under that directory,
SHA-256 `41f7f737b11d4d5e4c86e913c453e94b43781b9dd4bfaaa3c54a1f7dcf41b7e4`.
It was expanded and verified, not installed on a clean Mac. REAPER opened to its
license/evaluation notice; no DAW session test is claimed. At the time of this
0.5.15 check the CI changes had not run on GitHub; the later 0.6.2 result is recorded
above. No PACE or Apple production signing/notarization was attempted.

## Development Checks

Python 3.9+, Xcode command-line tools and a logged-in macOS desktop are required.
Start with a Release build and the full CTest suite. Then run:

```sh
bash scripts/fetch_pluginval.sh build/release-readiness/tools
python3 scripts/release/validate_plugins.py \
  --artifact-root build/plugin/AudioPlugin_artefacts/Release \
  --pluginval build/release-readiness/tools/pluginval.app/Contents/MacOS/pluginval \
  --installed-au /Library/Audio/Plug-Ins/Components/DidiCompensator.component \
  --output build/release-readiness/wrappers.json
python3 scripts/release/prepare_candidate.py \
  --artifact-root build/plugin/AudioPlugin_artefacts/Release \
  --output-dir build/release-readiness/candidate --mode development
```

Use a new candidate directory each time. These commands do not install or replace
plugins on your machine. The AU must already be installed and match the built
bundle, including resources; otherwise AU validation is blocked. Remove obsolete
duplicate AU installations before testing. CI installs its AU on the disposable
runner only.

The pinned pluginval download is SHA-256 checked. Validation runs level 5 on AU
and VST3 at 44.1/48/96/192 kHz and 16/32/64/128/256 samples. This is wrapper
correctness coverage, not a timing benchmark. Logs and reports identify the exact
bundles. Timeouts, missing validators and incomplete output are failures.

Candidate creation stages copies, checks versions, creates the `.pkg`, expands it
without installing, and compares every payload bundle to its staged source.
Installer bundles are non-relocatable: installation must use `/Applications`
and `/Library/Audio/Plug-Ins`, not an old copy in Downloads. This does not replace
a clean-machine installation or upgrade test.

Tag-triggered CI still builds modern Apple Silicon only. Its outputs are now
explicitly **development prereleases**, with unsigned/unnotarized installers and
unprotected AAX. They are not licensed production releases. VST2, if configured,
remains a separate optional bundle and is outside this validation scope.

## Performance Scope

```sh
python3 scripts/release/assess_performance.py \
  --output build/release-readiness/performance.json \
  docs/performance-data/2026-09-21-current-*.csv
```

The report preserves CPU and wall misses, checks workload counters, and requires
three repeats with startup, steady processing and live changes. Full correction
also needs both broadband and phase-skew fixtures. Incomplete coverage cannot
qualify a setting. The older broadband CSV lacks a fixture metadata field; it
remains useful historical data but is not silently relabeled by this tool.
Do not mix revisions in one report. The newer focused runs have complete fixture
metadata; their [results](performance-results.md)
still require actual host validation.

On the recorded M1 Max, maximum eight-channel processing exceeded the CPU budget
at some small buffers, including every tested buffer up to 512 samples at 192 kHz.
Even CPU-clean cells had wall misses. There is **no certified device/DAW minimum**
yet. Use the [measured limits](performance-results.md) to choose host tests, not
as a universal support promise. Measure again after PACE protection, including
multiple instances, an open editor, automation and offline rendering.

## Protected Candidate

Do not write a pretend PACE adapter or use a mock in release packaging. First
obtain the SDK, choose Wrapper/Fusion Express/Fusion, arrange test licenses, and
confirm PACE's signing order and AAX requirements. Fusion integration may also
require source changes; this staging script does not perform them.

Protected mode requires these environment variables:

| Variable                                        | Value                                            |
| ----------------------------------------------- | ------------------------------------------------ |
| `DIDICOMPENSATOR_PACE_ADAPTER`                  | Absolute executable path, outside the repository |
| `DIDICOMPENSATOR_PACE_INTEGRATION`              | `Wrapper`, `Fusion Express`, or `Fusion`         |
| `DIDICOMPENSATOR_MACOS_APP_SIGN_IDENTITY`       | Developer ID Application identity                |
| `DIDICOMPENSATOR_MACOS_INSTALLER_SIGN_IDENTITY` | Developer ID Installer identity                  |
| `DIDICOMPENSATOR_MACOS_TEAM_ID`                 | Apple team identifier                            |
| `DIDICOMPENSATOR_MACOS_NOTARY_PROFILE`          | Existing notarytool keychain profile             |

The adapter contract is repository-owned, **not PACE's command-line API**:

```text
adapter protect-and-sign STAGED_ARTIFACT_ROOT
adapter verify STAGED_ARTIFACT_ROOT
```

The first operation must protect and sign every required format using the
vendor-supported sequence. The second must independently verify that protection,
including AAX, and exit nonzero on failure. Credentials, SDK files, entitlements
and vendor-specific configuration stay in the private release environment.
The script never signs over the adapter's output.

Run `prepare_candidate.py` with `--mode protected` only after that adapter exists.
It checks Developer ID signatures/team, standalone hardened runtime, installer
payload, notarization acceptance, stapling and Gatekeeper assessment. Failures
leave no successful `candidate.json`. No production upload/publish workflow is
enabled. The protected path still needs an end-to-end run with real tools.

Re-run wrapper validation against the **protected** `candidate/artifacts` and
install that matching AU. Protection changes the fingerprint, so earlier wrapper
results are deliberately rejected. Keep the staged bundles with the package.

## Host and Authorization Sign-off

```sh
python3 scripts/release/check_readiness.py \
  --candidate build/release-readiness/candidate/candidate.json \
  --template build/release-readiness/manual.json
python3 scripts/release/check_readiness.py \
  --candidate build/release-readiness/candidate/candidate.json \
  --evidence build/release-readiness/manual.json \
  --wrappers build/release-readiness/wrappers.json \
  --output build/release-readiness/signoff.json
```

All generated cases start `pending`. Record the tester, actual observations and a
log/screenshot path relative to the evidence directory, with its SHA-256. Record
the approved policy and supported host/device/rate/buffer/instance scope too.
Missing, skipped, duplicate or stale checks block sign-off. This is an internal
evidence check, not a tamper-proof licensing mechanism.

Use Logic for AU, REAPER for VST3, retail Pro Tools for AAX and physical device
tests for standalone. Every format needs load/reopen, 2/4/8-channel routing,
automation, state/Hold recall and overload observations. Plugins also need offline
rendering; standalone needs device changes and native-menu checks. Test the actual
installer on a clean Mac, over an older installation, and offline.

Authorization cases for each format: valid, missing, expired, offline-authorized,
offline-unauthorized, loss during playback, multiple instances, session recovery,
and loss during plugin offline rendering. Confirm sample output, UI feedback,
host stability and preserved settings, not just a license-dialog message.

Before implementing these cases, approve the behavior with PACE guidance. Proposed
constraints: activation stays off the audio thread; denial never destroys state;
transitions never introduce clicks or noise; offline exports must not silently
claim corrected output after authorization fails. Grace duration, whether playback
holds correction or ramps to dry, and the supported offline-expiry policy remain
product decisions. No invented runtime policy or mock authorization is shipped.
