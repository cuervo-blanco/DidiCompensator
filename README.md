# DidiCompensate

DidiCompensate is a JUCE-based alignment plugin for lav/boom style dialogue workflows. It estimates inter-channel delay with GCC-PHAT, applies fractional delay compensation, and gives you film-friendly feedback about polarity, correlation, residual skew, and added latency so you can see whether the two paths are actually lining up.

## Understanding The GUI

The plugin now includes a `Quick guide` area in the editor. Hover a control or readout to see a short explanation of what it means.

### Main Controls

- `Enable compensation`: turns delay compensation on or off while the analyzer keeps listening.
- `Reverb robust mode`: makes the tracker favor the direct sound and resist reflections or wet reverb.
- `Phase assist`: optional post-delay phase correction. `Broad` uses one gentle all-pass section; `Cascade` uses a two-band all-pass chain for more complex residual mismatch.
- `Invert measured path polarity`: manually flips the measured path if polarity looks wrong.
- `Reference channel`: chooses which input path acts as the timing anchor.
- `Frame rate`: converts added delay into film frames for the display only.
- `Adaptive FIR match`: optional post-alignment tone-matching stage for gentle lav/boom matching.
- `Adaptive mode`: `Learn` updates the FIR only during stable sections, while `Freeze` keeps the current learned filter and stops further adaptation.
- `Adaptive mix`: wet/dry amount for the adaptive FIR stage so the correction can stay subtle.
- `Signal threshold`: minimum input level needed before the analyzer trusts the signal.
- `Confidence floor`: minimum certainty required before the plugin accepts a lag estimate.
- `Analysis window`: how much audio is used for each lag estimate. Larger windows are more robust and allow larger corrections.

### Main Measurements

- `Added delay`: the extra latency currently being introduced to align the paths. This is shown in samples, milliseconds, and frames.
- `Output skew`: the remaining mismatch between the output paths after processing. Lower is better.
- `Analyzer`: whether the tracker is still gathering history, running in standard or robust mode, and whether Phase Assist or the adaptive FIR stage are currently armed, learning, frozen, or active.
- `Sample rate`: the current stream sample rate.
- `Compensation range`: the largest delay the plugin can currently correct with the selected analysis window.
- `Polarity`: whether the measured path looks normal, potentially inverted, or inverted and manually corrected.
- `Correlation meter (post)`: similarity between the two paths after compensation. Closer to `+1` is better.

### Per-Channel Readouts

- `Late by` / `Early by`: measured lag before compensation.
- `Target compensation`: the delay the analyzer wants for that path.
- `Applied compensation`: the delay currently being applied after smoothing.
- `Input level`: measured signal level for that path over the analysis window.
- `Confidence`: how sure the analyzer is that the lag estimate is trustworthy.

## Current Processing Order

1. The analyzer estimates inter-channel delay.
2. Fractional delay compensation aligns the earlier path to the later one.
3. Optional polarity inversion can flip the measured path.
4. Optional `Phase assist` can apply a conservative all-pass phase correction.
5. Optional `Adaptive FIR match` can gently reduce remaining tonal mismatch.

## Download The Release

Download the latest release from:

[Latest release](https://github.com/cuervo-blanco/DidiCompensate/releases/latest)

Choose the archive that matches your platform:

- `macos-intel`
- `macos-intel-legacy`
- `macos-apple-silicon`
- `windows`
- `linux`

Linux archives now include `LV2` in addition to `VST3` and the standalone build.

Use `macos-intel-legacy` for older Intel Macs that cannot load the normal Intel build. This legacy artifact is intended for older macOS versions such as High Sierra `10.13.6`.
The current legacy CI target is built for `macOS 10.12+` on Intel.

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

If you are on an older Intel Mac, download the `macos-intel-legacy` archive instead of the standard `macos-intel` one.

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
- `DidiCompensate.lv2`
- `DidiCompensate`

Install locations:

- VST3: `~/.vst3` or `/usr/lib/vst3`
- LV2: `~/.lv2` or `/usr/lib/lv2`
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

Optional legacy VST2 build:

If you have a local VST2 SDK, point CMake at it and the project will build `VST` alongside `VST3`:

```bash
cmake -S . -B build \
  -DCMAKE_BUILD_TYPE=Release \
  -DDIDICOMPENSATE_VST2_SDK_PATH=/absolute/path/to/VST2_SDK
cmake --build build --config Release --parallel
```

Without that external SDK path, the project keeps building the modern formats only.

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
