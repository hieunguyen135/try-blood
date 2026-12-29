#!/usr/bin/env bash
# Test the ARM payload of the actual APE, not a separately linked ARM ELF.
set -euo pipefail
cd "$(dirname "$0")/.."
export TRY_APE="$PWD/try.com"
ARM_LOADER="$(dirname "$(realpath "$(command -v "${COSMOCC:-cosmocc}")")")/ape-aarch64.elf"
export ARM_LOADER
export QEMU_ARM="${QEMU_ARM:-qemu-aarch64}"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat > "$tmp/arm" <<'SH'
#!/bin/sh
exec "$QEMU_ARM" -cpu cortex-a53 "$ARM_LOADER" "$TRY_APE" "$@"
SH
chmod +x "$tmp/arm"
# Generated hooks pin the real APE path and therefore re-enter the host ISA.
# Direct calls (including the direct PTY selection) go through QEMU.
"$tmp/arm" init bash | rg -F "$TRY_APE" >/dev/null
bash tests/integration.sh "$tmp/arm"
uv run --no-project tests/terminal.py "$tmp/arm"
