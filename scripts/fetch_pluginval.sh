#!/usr/bin/env bash
set -euo pipefail
# Pinned official Tracktion release, never a moving "latest" download.
destination="${1:-build/release-readiness/tools}"
mkdir -p "$destination"
archive="$destination/pluginval-1.0.4.zip"
curl --fail --location --proto '=https' --tlsv1.2 \
    https://github.com/Tracktion/pluginval/releases/download/v1.0.4/pluginval_macOS.zip \
    --output "$archive"
printf '%s  %s\n' 3c4c533bda0c5059eea3ddaea752d757ee2025041f0f47e6bcb0e87f6082b29f "$archive" |
    shasum -a 256 --check
ditto -x -k "$archive" "$destination"
printf '%s\n' "$destination/pluginval.app/Contents/MacOS/pluginval"
