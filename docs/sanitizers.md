# Sanitizer Builds

Use separate development builds. Do not package or benchmark instrumented
binaries. No sanitizer suppressions are required by this project.

```sh
cmake -S . -B build-asan -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DDIDICOMPENSATOR_SANITIZER=address
cmake --build build-asan --parallel 4
ASAN_OPTIONS=halt_on_error=1 ctest --test-dir build-asan --output-on-failure --timeout 240
```

Replace `address`/`build-asan` with `thread`/`build-tsan` or
`undefined`/`build-ubsan`. Set `TSAN_OPTIONS=halt_on_error=1` or
`UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1` when running those tests.
To reuse local dependencies, append `-DCPM_JUCE_SOURCE="$PWD/libs/juce"` and
`-DCPM_DOCTEST_SOURCE="$PWD/libs/doctest"` to configuration.

Configuration runs two separate programs before compiling the product:

- A correctly synchronized threaded probe must exit successfully within 15 seconds.
- A deliberately faulty probe must exit with a sanitizer report: heap overflow,
  data race, or signed overflow, according to the selected sanitizer.

Both results are recorded in `sanitizer-preflight.log`. The faulty probes are
never linked into the plugin or the test suites. A startup crash, timeout, or
missing diagnostic is a failed configuration, not a passing safety check.

## macOS Tahoe With Older Runtimes

On the development Mac (macOS 26.5.1), Apple Clang 17 and Homebrew LLVM 20.1.8
could not initialize ASan/TSan. Even the small correct probe failed before
plugin code ran. LLVM fixed this by avoiding a dyld shared-cache enumeration
path that can re-enter sanitizer interceptors during initialization:
[upstream change 2e7d07a3](https://github.com/llvm/llvm-project/commit/2e7d07a33725a82ecfc514e27f047ece3ff13d4c).

Prefer an updated toolchain containing that fix. For this workstation there
is a pinned, opt-in backport to LLVM 20.1.8:

```sh
bash scripts/build-sanitizer-runtime.sh
cmake -S . -B build-tsan-fixed -DCMAKE_BUILD_TYPE=RelWithDebInfo \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/local-sanitizers.cmake \
  -DDIDICOMPENSATOR_SANITIZER=thread
cmake --build build-tsan-fixed --parallel 4
TSAN_OPTIONS=halt_on_error=1 \
  ctest --test-dir build-tsan-fixed --output-on-failure --timeout 240
```

Use `address` and a fresh `build-asan-fixed` directory for ASan. The recipe:

- Requires Apple Silicon and LLVM 20.1.8 at `/opt/homebrew/opt/llvm` (override with `DIDI_LLVM_ROOT`).
- Downloads the official compiler-rt/CMake source archives and verifies pinned SHA-256 hashes.
- Applies only the upstream sanitizer-common dyld fix, then builds ASan and TSan runtimes.
- Copies the matching compiler resource directory into ignored `build-sanitizer-runtime/`.
- Selects that resource directory only through the development toolchain file.

It does not replace Xcode, change `xcode-select`, overwrite Homebrew libraries,
disable instrumentation, or introduce a runtime dependency in release builds.
Keep compiler and runtime versions matched. Remove this backport when a
maintained toolchain passes both preflight controls and the full suites.

The local malloc-counting shim is disabled in sanitizer builds because the
sanitizer owns allocator interception. Normal Release tests still check zero
callback allocations/deallocations. These checks complement each other.

## Scope

The commands above build all targets, including `StandaloneTests`, then run
every registered suite. Dated sanitizer results are in the
[release log](history/release-log.md); they do not cover suites added later.

The manual-only `Sanitizers` GitHub workflow tests address, thread and undefined
builds on macOS 15. It does not run on release tags or pushes to main. The local
backport is not needed there. It builds and runs every C++ suite except
`RecordedAudioTests`: a local Debug ASan run of that suite was still in its
fourth of nine cases after 34 minutes. It skips the Python/bash suites, which
run no instrumented code. Timeouts follow local Debug TSan on an M1 Max, the
slowest configuration: `PluginProcessorTest` took 714 s and all selected suites
17.5 minutes, so the job allows 1200 s per suite and 45 minutes in total.
`WorkflowPolicy` in `test/ReleaseReadinessTests/test_release.py` fails if the
test step selects a suite whose executable the build step does not build, or
the reverse.

ASan detects memory-access errors; TSan checks instrumented concurrent accesses;
UBSan checks undefined operations. Passing tests is evidence for exercised
paths, not proof of absence of bugs. System frameworks, DAW wrappers, real device
callbacks, and all possible thread schedules are not fully covered.
