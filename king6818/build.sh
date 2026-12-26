#!/bin/bash
# SPDX-License-Identifier: GPL-2.0+
# Build from a committed tree, independent of in-tree .config or object files.
set -euo pipefail
case ${1:-} in
    sd|emmc) target=$1 ;;
    *) echo "Usage: $0 sd|emmc [output-directory]" >&2; exit 2 ;;
esac
root=$(cd "$(dirname "$0")/.." && pwd)
out=$(realpath -m "${2:-$root/build-king6818/$target}")
rev=$(git -C "$root" rev-parse --verify "${KING_REV:-HEAD}^{commit}")
export SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-$(git -C "$root" show -s --format=%ct "$rev")}
export LC_ALL=C TZ=UTC
mkdir -p "$out"
tmp=$(mktemp -d "$out/.source.XXXXXXXX")
trap 'rm -r -- "$tmp"' EXIT
git -C "$root" archive "$rev" | tar -xC "$tmp"
cd "$tmp"
./king6818/compile.sh "$target" "$out"
printf '%s\n' "$rev" >"$out/uboot.commit"
cd "$out"
sha256sum bl1-king6818-2g.bin fip-loader.img fip-secure.img fip-nonsecure.img boot/{background.bmp,logo.bmp,boot.ini} uboot.commit >SHA256SUMS
sha256sum -c SHA256SUMS
