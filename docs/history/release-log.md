# Release And Verification Log

> Snapshot as of 0.6.2 (dated release and verification records); not current.
> The current release procedure is [Release Readiness](../release-readiness.md).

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

## Sanitizer Verification, 2026-09-21

Historical local verification on 2026-09-21, before the release-tool suites were
added: all eight then-registered CTest suites passed three consecutive
runs in Release, ASan and TSan builds. All eight also passed under UBSan.
The known-bug controls correctly reported a heap overflow, data race and signed
overflow. No sanitizer suppression was used.

## Instrumented Suite History Before 0.6.0

The earlier instrumentation pass covered eight CTest suites with Release, ASan,
TSan and UBSan. The standalone refactor added a ninth suite, verified with Release,
ASan and TSan. Release-readiness tooling adds a tenth, Python-only suite that tests
the evidence checks, not PACE enforcement. These are separate from actual host
wrapper or device validation.
