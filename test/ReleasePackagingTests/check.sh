#!/usr/bin/env bash
set -euo pipefail

repo_root="$1"
expected_version="$2"
actual_version="$(bash "$repo_root/scripts/project_version.sh")"
[[ "$actual_version" == "$expected_version" ]]

test_dir="$(mktemp -d)"
trap 'rm -rf "$test_dir"' EXIT
mkdir -p "$test_dir/empty-build"
if bash "$repo_root/scripts/create_macos_installer.sh" "$test_dir/empty-build" \
    "$actual_version" "$test_dir/empty.pkg" >"$test_dir/output" 2>&1; then
    echo "Installer accepted an empty artifact directory" >&2
    exit 1
fi
grep -q 'No macOS artifacts were found' "$test_dir/output"
[[ ! -e "$test_dir/empty.pkg" ]]
