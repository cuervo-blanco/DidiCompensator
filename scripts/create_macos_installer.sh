#!/usr/bin/env bash

set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  create_macos_installer.sh [artifact-root] [version] [output-pkg]

Example:
  create_macos_installer.sh \
    build/plugin/AudioPlugin_artefacts/Release \
    <version> \
    dist/DidiCompensator_<version>_macos-apple-silicon.pkg

With no arguments, the script uses:
  artifact-root: build/plugin/AudioPlugin_artefacts/Release
  version:       read from CMakeLists.txt
  output-pkg:    dist/DidiCompensator_<version>.pkg
EOF
}

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
    usage
    exit 0
fi

if [[ $# -gt 3 ]]; then
    usage >&2
    exit 1
fi

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
repo_root="$(cd "$script_dir/.." && pwd)"
default_artifact_root="$repo_root/build/plugin/AudioPlugin_artefacts/Release"

read_project_version() {
    grep -oE 'project\(DidiCompensator VERSION [0-9]+\.[0-9]+\.[0-9]+' "$repo_root/CMakeLists.txt" | awk '{print $3}'
}

artifact_root="${1:-$default_artifact_root}"
version="${2:-$(read_project_version)}"
output_pkg="${3:-$repo_root/dist/DidiCompensator_${version}.pkg}"

if [[ -z "$version" ]]; then
    echo "Could not determine project version from $repo_root/CMakeLists.txt" >&2
    exit 1
fi

if [[ ! -d "$artifact_root" ]]; then
    echo "Artifact root does not exist: $artifact_root" >&2
    exit 1
fi

if ! command -v pkgbuild >/dev/null 2>&1; then
    echo "pkgbuild is required to create the macOS installer." >&2
    exit 1
fi

tmp_dir="$(mktemp -d)"
trap 'rm -rf "$tmp_dir"' EXIT

payload_root="$tmp_dir/payload"
mkdir -p "$payload_root/Applications"
mkdir -p "$payload_root/Library/Audio/Plug-Ins/VST3"
mkdir -p "$payload_root/Library/Audio/Plug-Ins/Components"
mkdir -p "$payload_root/Library/Application Support/Avid/Audio/Plug-Ins"

copy_if_exists() {
    local source_path="$1"
    local destination_dir="$2"

    if [[ -e "$source_path" ]]; then
        cp -R "$source_path" "$destination_dir/"
    fi
}

copy_if_exists "$artifact_root/Standalone/DidiCompensator.app" "$payload_root/Applications"
copy_if_exists "$artifact_root/VST3/DidiCompensator.vst3" "$payload_root/Library/Audio/Plug-Ins/VST3"
copy_if_exists "$artifact_root/AU/DidiCompensator.component" "$payload_root/Library/Audio/Plug-Ins/Components"
copy_if_exists "$artifact_root/AAX/DidiCompensator.aaxplugin" "$payload_root/Library/Application Support/Avid/Audio/Plug-Ins"

if [[ -z "$(find "$payload_root" -mindepth 1 -print -quit)" ]]; then
    echo "No macOS artifacts were found under $artifact_root." >&2
    exit 1
fi

output_dir="$(dirname "$output_pkg")"
mkdir -p "$output_dir"

pkgbuild_args=(
    --root "$payload_root"
    --identifier "com.didisounds.didicompensate.installer"
    --version "$version"
    --install-location "/"
)

if [[ -n "${DIDICOMPENSATOR_MACOS_INSTALLER_SIGN_IDENTITY:-}" ]]; then
    pkgbuild_args+=(--sign "$DIDICOMPENSATOR_MACOS_INSTALLER_SIGN_IDENTITY")
fi

pkgbuild "${pkgbuild_args[@]}" "$output_pkg"
