#!/usr/bin/env bash
# Build into ./build only. No installation or session changes.
set -euo pipefail
cd "$(dirname "$0")"
root=$PWD
prefix=$root/build
jobs=${JOBS:-1}
[[ $jobs =~ ^[1-9][0-9]*$ ]] || { echo 'JOBS must be a positive integer' >&2; exit 2; }
configure=(-G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr/local)

build_desktop() {
    cmake -S desktop -B "$prefix/desktop" "${configure[@]}"
    cmake --build "$prefix/desktop" --parallel "$jobs" --target hypr-masa
}
prepare_source() {
    local source="$prefix/Hyprland" patch="$root/patches/hyprland-0.57.2.patch" base
    base=$(cat BASE)
    [[ $base =~ ^[0-9a-f]{40}$ ]] || { echo 'Invalid BASE' >&2; exit 1; }
    if [[ ! -e $source ]]; then
        git clone --branch v0.57.2 --depth 1 https://github.com/hyprwm/Hyprland.git "$source"
    fi
    [[ -d "$source/.git" && $(git -C "$source" rev-parse HEAD) == "$base" ]] || {
        echo 'Unexpected Hyprland revision. Preserve your changes and move build/Hyprland aside.' >&2
        exit 1
    }
    if git -C "$source" apply --reverse --check "$patch" 2>/dev/null; then
        echo 'Betterland patch already applied'
    elif [[ -z $(git -C "$source" status --porcelain --untracked-files=normal) ]]; then
        git -C "$source" apply --check "$patch"
        git -C "$source" apply "$patch"
    else
        echo 'Existing source differs. Preserve your changes and move build/Hyprland aside.' >&2
        exit 1
    fi
    git -C "$source" submodule update --init --recursive --depth 1
}
build_compositor() {
    prepare_source
    local extra=()
    if [[ -n ${GLAZE_SOURCE_DIR:-} ]]; then
        [[ -f "$GLAZE_SOURCE_DIR/CMakeLists.txt" ]] || { echo 'Check GLAZE_SOURCE_DIR' >&2; exit 2; }
        extra+=("-DFETCHCONTENT_SOURCE_DIR_GLAZE=$(realpath "$GLAZE_SOURCE_DIR")")
    fi
    cmake -S "$prefix/Hyprland" -B "$prefix/wm" "${configure[@]}" "${extra[@]}"
    cmake --build "$prefix/wm" --parallel "$jobs" --target Hyprland
}
case "${1:-all}" in
    desktop) build_desktop ;;
    prepare) prepare_source ;;
    wm) build_compositor ;;
    all) build_desktop; build_compositor ;;
    *) echo 'Usage: ./build.sh [all|desktop|prepare|wm]' >&2; exit 2 ;;
esac
