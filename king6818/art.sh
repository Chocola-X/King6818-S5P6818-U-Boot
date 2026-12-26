#!/bin/bash
# SPDX-License-Identifier: GPL-2.0+
# Render the two optional layers next to boot.ini for the boot filesystem.
set -euo pipefail
cd "$(dirname "$0")"
out=${1:?Provide an absolute output directory}
[[ $out == /* ]]
mkdir -p "$out"
./prepare.sh background art/background.png "$out/background.bmp"
./prepare.sh logo art/boot-logo.png "$out/logo.bmp"
install -m644 art/boot.ini "$out/"
