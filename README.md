# DidiCompensate

A JUCE-based audio plugin for real-time delay and phase compensation using adaptive cross-correlation.
Built with C++, tested with doctest, and powered by CMake for modern multi-platform support.

---

## 🔧 Build Instructions

### 🖥 Requirements

- **CMake ≥ 3.16**
- **JUCE** (via CMake integration)
- **Xcode** (for macOS builds)
- **Ninja** (optional, faster CLI builds)
- **pre-commit** (for contributors)

To verify your environment:

```bash
cmake --version
xcodebuild -version
ninja --version  # optional
```

---

### ⚙️ Standard CMake Build

```bash
cmake -B build -S . -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

Build artifacts will appear in the `build/` directory. You can also switch `Debug` to `Release` as needed.

---

### 🧠 Build with Ninja (Optional)

```bash
cmake -B build-ninja -S . -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-ninja
```

> Ninja builds are faster and easier to automate in CI environments.

---

### 🍏 Build for Xcode

To generate and build using an Xcode project:

```bash
cmake -B build-xcode -S . -G Xcode
cmake --build build-xcode --config Debug
```

To open the project in Xcode:

```bash
open build-xcode/*.xcodeproj
```

---

## 🧪 Running Unit Tests

Tests are built from the `test/` directory. After building, you can run individual test binaries:

```bash
./plugin/tests/AmplitudeAnalyzerTests/AmplitudeAnalyzerTests
./plugin/tests/RingBufferTests/RingBufferTests
# ...etc.
```

Or, to run **all tests at once**, use the provided script:

```bash
./run-all-tests.sh
```

This script will:

- Look for test binaries in `./build/test/`
- Run each executable
- Report pass/fail status
- Summarize results at the end

> ⚠️ **Note**: Make sure you've run a successful build with `cmake --build` first — test binaries must exist in `./build/test/`.
> If the script fails or doesn't find any tests, double-check your build output and ensure CMake included the test targets.

---

## 🧼 Code Formatting & Linting (pre-commit)

This project uses [pre-commit](https://pre-commit.com/) for enforcing code style and linting before commits.

### 🔧 Setup

```bash
pip install pre-commit
pre-commit install
```

From now on, every `git commit` will trigger the hooks automatically.
You can also run them manually:

```bash
pre-commit run --all-files
```

---

## 🐧 Linux Compatibility

This project is tested on Linux in a virtual machine to verify dependencies.
You’ll need the following packages:

```bash
sudo apt update
sudo apt install build-essential cmake ninja-build libfreetype6-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libxss-dev libasound2-dev libjack-jackd2-dev
```

---
