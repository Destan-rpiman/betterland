#!/usr/bin/env bash
# Offline source checks. Pass an unpacked, unmodified Hyprland 0.57.2 tree
# or run ./build.sh prepare to check the already patched revision.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD
patch="$root/patches/hyprland-0.57.2.patch"
bash -n build.sh
bash -n tests/check.sh
if [[ -n ${1:-} ]]; then
    git -C "$1" apply --check "$patch"
    echo 'Forward patch check passed'
elif [[ -d build/Hyprland/.git ]]; then
    test "$(git -C build/Hyprland rev-parse HEAD)" = "$(cat BASE)"
    git -C build/Hyprland apply --reverse --check "$patch"
    echo 'Pinned revision and reverse patch check passed'
else
    echo 'Run ./build.sh prepare or supply a pristine upstream directory' >&2
    exit 2
fi
if command -v luac >/dev/null; then luac -p config/betterland.lua; else echo 'Skipped Lua syntax check (luac missing)'; fi
if command -v desktop-file-validate >/dev/null; then
    desktop-file-validate shortcuts/*.desktop
else
    echo 'Skipped desktop entry validation (desktop-file-validate missing)'
fi
for lang in README.md README.tr.md; do test -s "$lang"; done
for f in shortcuts/betterland-{files,trash}.desktop; do
    grep -q '^Name=' "$f"
    grep -Fq 'Name[tr]=' "$f"
done
if grep -E 'CMasaDecoration|\+masa-title' "$patch" config/betterland.lua; then
    echo 'Unexpected compositor title bar' >&2
    exit 1
fi
echo 'Source checks passed'
