#!/usr/bin/env bash

set -euo pipefail

usage() {
    cat <<'EOF'
Usage:
  create_macos_installer.sh <artifact-root> <version> <output-pkg>

Example:
  create_macos_installer.sh \
    build/plugin/AudioPlugin_artefacts/Release \
    0.4.4 \
    dist/DidiCompensate_0.4.4_macos-intel.pkg
EOF
}

if [[ "${1:-}" == "-h" || "${1:-}" == "--help" ]]; then
    usage
    exit 0
fi

if [[ $# -ne 3 ]]; then
    usage >&2
    exit 1
fi

artifact_root="$1"
version="$2"
output_pkg="$3"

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

copy_if_exists "$artifact_root/Standalone/DidiCompensate.app" "$payload_root/Applications"
copy_if_exists "$artifact_root/VST3/DidiCompensate.vst3" "$payload_root/Library/Audio/Plug-Ins/VST3"
copy_if_exists "$artifact_root/AU/DidiCompensate.component" "$payload_root/Library/Audio/Plug-Ins/Components"
copy_if_exists "$artifact_root/AAX/DidiCompensate.aaxplugin" "$payload_root/Library/Application Support/Avid/Audio/Plug-Ins"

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

if [[ -n "${DIDICOMPENSATE_MACOS_INSTALLER_SIGN_IDENTITY:-}" ]]; then
    pkgbuild_args+=(--sign "$DIDICOMPENSATE_MACOS_INSTALLER_SIGN_IDENTITY")
fi

pkgbuild "${pkgbuild_args[@]}" "$output_pkg"
