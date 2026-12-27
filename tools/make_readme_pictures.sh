#!/bin/bash
# Makes pictures again, after a change in how the menu looks.
# Needs `pip install pillow` for the animation.
set -euo pipefail
cd "$(dirname "$0")/.."

cmake --preset release
cmake --build --preset release --target readme_pictures
frames=$(mktemp -d)
trap 'rm -r "$frames"' EXIT
mkdir -p pictures
build/release/readme_pictures pictures "$frames"

python - "$frames" pictures/day.png <<'PYTHON'
import pathlib
import sys

from PIL import Image

pictures = [Image.open(path) for path in sorted(pathlib.Path(sys.argv[1]).iterdir())]
pictures[0].save(sys.argv[2], save_all=True, append_images=pictures[1:], duration=120, loop=0,
                 optimize=True)
PYTHON
