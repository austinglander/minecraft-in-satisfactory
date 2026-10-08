#!/bin/sh
# Builds satis_skate.dll and skate-probe.exe (release). The engine needs a few nightly features,
# switched on per crate by SkateGM's rustc wrapper (gm_skategm/build/gates).
set -e
here=$(cd "$(dirname "$0")" && pwd)
wrap="$here/../SkateGM/gm_skategm/build/rwrap.exe"
[ -f "$wrap" ] || rustc -O "$here/../SkateGM/gm_skategm/build/rwrap.rs" -o "$wrap"
export PATH="$HOME/.cargo/bin:$PATH"
RUSTC_BOOTSTRAP=1 RUSTC_WRAPPER="$(cygpath -w "$wrap" 2>/dev/null || echo "$wrap")" \
	cargo build --release --ignore-rust-version --manifest-path "$here/Cargo.toml" "$@"
