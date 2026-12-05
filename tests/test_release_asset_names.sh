#!/usr/bin/env bash
set -euo pipefail

repo_root="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
script="${repo_root}/scripts/name-release-assets.sh"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

mkdir -p "$tmp/src" "$tmp/old-dist" "$tmp/dist"
for f in \
    handwired_bbq20kbd_default.uf2 \
    handwired_bbq20kbd_via.uf2 \
    handwired_bbq20kbd_default.elf \
    handwired_bbq20kbd_via.elf; do
    printf '%s\n' "$f" > "$tmp/src/$f"
done

printf 'stale\n' > "$tmp/dist/old-file.txt"

bash "$script" 1.2.3 "$tmp/src" "$tmp/dist"

for f in \
    bbq20kbd-qmk-v1.2.3-default.uf2 \
    bbq20kbd-qmk-v1.2.3-via.uf2 \
    bbq20kbd-qmk-v1.2.3-default.elf \
    bbq20kbd-qmk-v1.2.3-via.elf; do
    test -s "$tmp/dist/$f"
done

test ! -e "$tmp/dist/old-file.txt"
test "$(find "$tmp/dist" -maxdepth 1 -type f | wc -l | tr -d ' ')" = "4"

echo "PASS test_release_asset_names"
