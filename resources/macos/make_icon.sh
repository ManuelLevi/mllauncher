#!/bin/bash
# Makes mllauncher.icns from icon.svg and icon_small.svg. Only needed after one of them changes.
# Needs: brew install librsvg
set -euo pipefail
cd "$(dirname "$0")"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
mkdir "$work/icon.iconset"
draw() {  # Letters are unreadable on 32 pixels or less, so small icons have none.
    local drawing=icon.svg
    if [ "$1" -le 32 ]; then drawing=icon_small.svg; fi
    rsvg-convert -w "$1" -h "$1" "$drawing" -o "$work/icon.iconset/$2.png"
}
for size in 16 32 128 256 512; do
    draw $size "icon_${size}x${size}"
    draw $((size * 2)) "icon_${size}x${size}@2x"
done
iconutil --convert icns --output mllauncher.icns "$work/icon.iconset"
