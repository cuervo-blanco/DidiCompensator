#!/usr/bin/env bash

set -e
set -o pipefail

cmake -B build -S .
cmake --build build
ctest --test-dir build --output-on-failure
