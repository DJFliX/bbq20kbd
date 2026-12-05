#!/usr/bin/env bash
# Rename built QMK artifacts for a semantic-release version.
# Usage: scripts/name-release-assets.sh VERSION [SRC_DIR] [OUT_DIR]
set -euo pipefail

version="${1:?usage: name-release-assets.sh VERSION [SRC_DIR] [OUT_DIR]}"
src_dir="${2:-build/qmk}"
out_dir="${3:-dist}"

case "$out_dir" in
    ""|"/") echo "refusing to write to unsafe OUT_DIR: $out_dir" >&2; exit 1 ;;
esac

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

for keymap in default via; do
    for ext in uf2 elf; do
        src="${src_dir}/handwired_bbq20kbd_${keymap}.${ext}"
        test -s "$src" || { echo "missing or empty artifact: $src" >&2; exit 1; }
        cp "$src" "${tmp}/bbq20kbd-qmk-v${version}-${keymap}.${ext}"
    done
done

rm -rf "$out_dir"
mkdir -p "$out_dir"
cp "$tmp"/* "$out_dir"/
