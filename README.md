# DidiCompensate

DidiCompensate is a JUCE-based alignment plugin for lav/boom style dialogue workflows. It estimates inter-channel delay, applies fractional delay compensation, and reports polarity/correlation so you can see whether the two paths are lining up.

## Download The Release

Download the latest release from:

[Latest release](https://github.com/cuervo-blanco/DidiCompensate/releases/latest)

Choose the archive that matches your platform:

- `macos-intel`
- `macos-apple-silicon`
- `windows`
- `linux`

After downloading:

1. Extract the zip.
2. Copy the plugin files to your system plugin folder, or run the standalone app/binary.
3. Rescan plugins in your DAW if needed.

## Install On macOS

The macOS release archive can contain:

- `DidiCompensate.vst3`
- `DidiCompensate.component`
- `DidiCompensate.aaxplugin`
- `DidiCompensate.app`

Install locations:

- VST3: `~/Library/Audio/Plug-Ins/VST3` or `/Library/Audio/Plug-Ins/VST3`
- AU: `~/Library/Audio/Plug-Ins/Components` or `/Library/Audio/Plug-Ins/Components`
- AAX: `/Library/Application Support/Avid/Audio/Plug-Ins`

The standalone app can be launched directly from the extracted folder or moved into `/Applications`.

## Install On Windows

The Windows release archive contains:

- `DidiCompensate.vst3`
- `DidiCompensate.exe`

Install locations:

- VST3: `C:\Program Files\Common Files\VST3`
- Standalone: anywhere you want, for example `C:\Program Files\DidiCompensate`

If your DAW does not see the plugin right away, run a plugin rescan.

## Install On Linux

The Linux release archive contains:

- `DidiCompensate.vst3`
- `DidiCompensate`

Install locations:

- VST3: `~/.vst3` or `/usr/lib/vst3`
- Standalone: anywhere you want, for example `~/Applications/DidiCompensate`

If the standalone file is not executable after extraction, run:

```bash
chmod +x DidiCompensate
```

Then launch it with:

```bash
./DidiCompensate
```

## Build From Source

Requirements:

- CMake 3.22 or newer
- A C++20 compiler
- Git

Quick build:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

Run tests:

```bash
ctest --test-dir build --output-on-failure
```

## Linux Build Dependencies

On Debian/Ubuntu, install:

```bash
sudo apt update
sudo apt install build-essential cmake ninja-build pkg-config \
  libasound2-dev libjack-jackd2-dev libfreetype6-dev libfontconfig1-dev \
  libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev \
  libxrandr-dev libxrender-dev libxss-dev libgtk-3-dev libglu1-mesa-dev
```

## Contributor Note

This repository uses `pre-commit` hooks. If you plan to contribute:

```bash
pip install pre-commit
pre-commit install
```
