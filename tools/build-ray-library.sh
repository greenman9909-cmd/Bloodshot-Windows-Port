#!/bin/bash
# build-ray-library.sh : builds wgpu_native.dll with the entry points for hardware ray cores (NVIDIA RTX and other Vulkan cards with ray queries).
# Run it in Git Bash after `python tools/materialize.py`. Result: .work/fast/wgpu_native.dll. Copy it next to a film's .exe.
# Downloads the source of wgpu-native v29.0.1.1 from GitHub and its Rust packages from crates.io. Needs Git, LLVM (libclang) and Rust for x86_64-pc-windows-msvc.
# Already have the source? Pass its folder: tools/build-ray-library.sh PATH   (it is copied, not changed)
set -euo pipefail
cd "$(dirname "$0")/.."; ROOT=$PWD; ENGINE=$ROOT/.work/engine; OUT=$ROOT/.work/fast; SRC=$OUT/wgpu-native; TAG=v29.0.1.1; REV=6aed50955d934ac36049ba8d002034841633ae02
TOOLCHAIN=${RUST_TOOLCHAIN:-stable-x86_64-pc-windows-msvc}
[ -f "$ENGINE/tools/wgpu-rays.patch" ] || { echo "Run python tools/materialize.py first."; exit 1; }
command -v cargo >/dev/null || { echo "Rust is missing: https://rustup.rs"; exit 1; }
export LIBCLANG_PATH=${LIBCLANG_PATH:-C:/Program Files/LLVM/bin}
[ -f "$LIBCLANG_PATH/libclang.dll" ] || { echo "libclang.dll not found in $LIBCLANG_PATH. Set LIBCLANG_PATH."; exit 1; }
mkdir -p "$OUT"
if [ ! -d "$SRC" ]; then
  git clone --quiet -c core.autocrlf=false --depth 1 --branch "$TAG" "${1:-https://github.com/gfx-rs/wgpu-native.git}" "$SRC"
  if [ -n "${1:-}" ]; then cp -r "$1/ffi/webgpu-headers/." "$SRC/ffi/webgpu-headers/"; else git -C "$SRC" submodule update --quiet --init --depth 1 ffi/webgpu-headers; fi
fi
[ "$(git -C "$SRC" rev-parse HEAD)" = "$REV" ] || { echo "Unexpected wgpu-native revision."; exit 1; }
if [ ! -f "$SRC/src/rays.rs" ]; then
  git -C "$SRC" apply --whitespace=nowarn "$ENGINE/tools/wgpu-rays.patch"; cp "$ENGINE/tools/wgpu-rays.rs" "$SRC/src/rays.rs"
fi
cd "$SRC"; CARGO_TARGET_DIR=$(cygpath -m "$OUT/target") cargo +"$TOOLCHAIN" build --release --locked ${CARGO_FLAGS:-}
cp "$OUT/target/release/wgpu_native.dll" "$OUT/"; echo "Built $OUT/wgpu_native.dll"
