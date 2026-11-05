#!/usr/bin/env bash

set -e
set -o pipefail

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 8
# RecordedAudioTests takes about 165 s in Release.
ctest --test-dir build -C Release --output-on-failure --timeout 400
