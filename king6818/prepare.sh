#!/bin/bash
# Convert a local wallpaper or logo on the workstation. Never write the loader.
set -euo pipefail
if [[ $# != 3 || ($1 != background && $1 != logo) ]]; then
    echo "Usage: $0 background|logo input.png output.bmp" >&2
    exit 2
fi
input=$(realpath -- "$2")
[[ -f $input && ! $input -ef $3 ]]
tmp=$(mktemp -- "$3.XXXXXX")
trap 'rm -- "$tmp"' EXIT
if [[ $1 == background ]]; then
    convert "${input}[0]" -auto-orient -resize '1280x720^' -gravity center \
        -extent 1280x720 -background black -alpha remove -alpha off \
        -type TrueColor -depth 8 "BMP3:$tmp"
else
    # BMP3 encoders often discard alpha. Emit an explicit BI_RGB BGRA bitmap.
    python3 - "$input" "$tmp" <<'PY'
import struct
import subprocess
import sys

cmd = ['convert', sys.argv[1] + '[0]', '-auto-orient', '-resize', '1280x720>',
       '-alpha', 'on', '-depth', '8', '-flip']
w, h = map(int, subprocess.check_output(cmd + ['-format', '%w %h', 'info:']).split())
pixels = subprocess.check_output(cmd + ['BGRA:-'])
if not (0 < w <= 1280 and 0 < h <= 720 and len(pixels) == w * h * 4):
    sys.exit('Unexpected bitmap size')
with open(sys.argv[2], 'wb') as f:
    f.write(struct.pack('<2sI4xIIiiHHII16x', b'BM', 54 + len(pixels), 54, 40,
                        w, h, 1, 32, 0, len(pixels)))
    f.write(pixels)
PY
fi
chmod 644 "$tmp"
mv -T -- "$tmp" "$3"
trap - EXIT
