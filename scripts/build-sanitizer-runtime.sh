#!/usr/bin/env bash
# Development-only backport of LLVM 2e7d07a33725a82ecfc514e27f047ece3ff13d4c.
# Keep compiler instrumentation and runtime on the same LLVM release (20.1.8).
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
llvm="${DIDI_LLVM_ROOT:-/opt/homebrew/opt/llvm}"
work="$root/build-sanitizer-runtime"
if [[ "$(uname -s)" != Darwin || "$(uname -m)" != arm64 ]]; then
    printf '%s\n' 'This local runtime recipe is tested only on Apple Silicon macOS.' >&2
    exit 1
fi
if [[ "$("$llvm/bin/llvm-config" --version)" != 20.1.8 ]]; then
    printf '%s\n' 'Use LLVM 20.1.8 for this pinned backport, or a newer toolchain with the upstream fix.' >&2
    exit 1
fi
mkdir -p "$work/sources"
fetch() {
    local name="$1" digest="$2"
    local archive="$work/sources/$name.tar.xz"
    if [[ ! -f "$archive" ]]; then
        curl --fail --location --retry 3 \
            "https://github.com/llvm/llvm-project/releases/download/llvmorg-20.1.8/$name-20.1.8.src.tar.xz" \
            --output "$archive"
    fi
    printf '%s  %s\n' "$digest" "$archive" | shasum -a 256 --check
    if [[ ! -d "$work/sources/$name-20.1.8.src" ]]; then
        tar -xf "$archive" -C "$work/sources"
    fi
}
fetch compiler-rt 15277402f6fd63397c0917a5c7171cda82d16d226094b828c1ed0f58f73b9c69
fetch cmake 3319203cfd1172bbac50f06fa68e318af84dcb5d65353310c0586354069d6634
source="$work/sources/compiler-rt-20.1.8.src"
patch="$root/cmake/patches/compiler-rt-20-dyld.patch"
if patch --dry-run --fuzz=0 --batch --forward -p1 -d "$source" < "$patch" >/dev/null 2>&1; then
    patch --fuzz=0 --batch --forward -p1 -d "$source" < "$patch"
else
    # Reruns are allowed only when the exact backport is already applied.
    patch --dry-run --fuzz=0 --batch --reverse -p1 -d "$source" < "$patch" >/dev/null
fi
cmake -S "$source" -B "$work/build" -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$llvm/bin/clang" -DCMAKE_CXX_COMPILER="$llvm/bin/clang++" \
    -DCMAKE_OSX_SYSROOT="$(xcrun --show-sdk-path)" -DCMAKE_OSX_DEPLOYMENT_TARGET=14.0 \
    -DLLVM_DIR="$llvm/lib/cmake/llvm" -DLLVM_COMMON_CMAKE_UTILS="$work/sources/cmake-20.1.8.src" \
    -DCOMPILER_RT_BUILD_BUILTINS=OFF -DCOMPILER_RT_BUILD_SANITIZERS=ON \
    '-DCOMPILER_RT_SANITIZERS_TO_BUILD=asan;tsan;ubsan_minimal' \
    -DCOMPILER_RT_BUILD_XRAY=OFF -DCOMPILER_RT_BUILD_LIBFUZZER=OFF -DCOMPILER_RT_BUILD_PROFILE=OFF \
    -DCOMPILER_RT_BUILD_CTX_PROFILE=OFF -DCOMPILER_RT_BUILD_MEMPROF=OFF -DCOMPILER_RT_BUILD_ORC=OFF \
    -DCOMPILER_RT_INCLUDE_TESTS=OFF -DCOMPILER_RT_ENABLE_IOS=OFF -DCOMPILER_RT_ENABLE_WATCHOS=OFF \
    -DCOMPILER_RT_ENABLE_TVOS=OFF -DCOMPILER_RT_ENABLE_XROS=OFF -DCOMPILER_RT_DEFAULT_TARGET_ONLY=ON \
    -DCMAKE_C_COMPILER_TARGET=arm64-apple-darwin -DCMAKE_CXX_COMPILER_TARGET=arm64-apple-darwin
cmake --build "$work/build" --target clang_rt.asan_osx_dynamic clang_rt.tsan_osx_dynamic --parallel 6
if [[ ! -d "$work/resource" ]]; then
    cp -R "$("$llvm/bin/clang" -print-resource-dir)" "$work/resource"
fi
for sanitizer in asan tsan; do
    library="libclang_rt.${sanitizer}_osx_dynamic.dylib"
    chmod u+w "$work/resource/lib/darwin/$library"
    cp "$work/build/lib/darwin/$library" "$work/resource/lib/darwin/$library"
done
printf '%s\n' 'Isolated runtimes ready. Configure with cmake/toolchains/local-sanitizers.cmake.'
