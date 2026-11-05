# Release Readiness

There is no PACE integration in the app yet. The release tools distinguish an
unprotected development build from a protected candidate. Neither a successful
compile nor a signed installer proves that authorization works.

Dated release and verification records through 0.6.2 are in
[the release log](history/release-log.md).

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
metadata; their [results](history/performance-results.md)
still require actual host validation.

On the recorded M1 Max, maximum eight-channel processing exceeded the CPU budget
at some small buffers, including every tested buffer up to 512 samples at 192 kHz.
Even CPU-clean cells had wall misses. There is **no certified device/DAW minimum**
yet. Use the [measured limits](history/performance-results.md) to choose host tests, not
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
