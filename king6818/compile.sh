#!/bin/bash
# SPDX-License-Identifier: GPL-2.0+
# Internal helper for the disposable tree in build.sh.
set -euo pipefail
target=$1
out=$2
[[ $PWD == "$out"/.source.* && ! -e .git ]]
case "$target" in
    sd) id=68181301 ;;
    emmc) id=68181302 ;;
    *) exit 2 ;;
esac
if [[ $id == 68181302 ]]; then
    # The original NanoPi3 DTS maps the SDHC2 eMMC to mmc 0.
    sed -i 's|mmc0 = "/mmc@c0062000"|mmc0 = "/mmc@c0069000"|; /mmc0:mmc@c0062000 {/,/};/s/status = "okay"/status = "disabled"/; /mmc2:mmc@c0069000 {/,/};/s/status = "disabled"/status = "okay"/;s/50000000/25000000/g' arch/arm/dts/s5p6818-nanopi3.dts
    sed -i '1i#define CONFIG_KING_EMMC 1' include/configs/s5p6818_nanopi3.h
    sed -i "s/68181301-02/$id-02/" include/configs/s5p6818_nanopi3.h
fi
(cd king6818/prebuilt && sha256sum -c SHA256SUMS)
python3 king6818/bl1.py "$target" "$out/bl1-king6818-2g.bin"
install -m644 king6818/prebuilt/{fip-loader.img,fip-secure.img} "$out/"
export ARCH=arm CROSS_COMPILE=${CROSS_COMPILE:-aarch64-linux-gnu-}
make s5p6818_nanopi3_defconfig
make -j"${JOBS:-3}"
test -s fip-nonsecure.img
test "$(stat -c%s fip-nonsecure.img)" -le 1048576
strings u-boot >uboot.strings
grep -Fq "if kingload; then" uboot.strings
grep -Fq "/Image.gz" uboot.strings
grep -q "root=PARTUUID=$id-02 rootfstype=ext4 rootwait ro " uboot.strings
if grep -Eq 'root=PARTUUID=.* (maxcpus=|nr_cpus=|nosmp( |$))' uboot.strings; then
    echo "Unexpected CPU limit in KING6818 boot arguments" >&2
    exit 1
fi
grep -q 'king,boot-art' uboot.strings
for oc in 0 1; do
    grep -F "root=PARTUUID=$id-02 " uboot.strings | grep -F "king6818_cpufreq.overclock=$oc" >/dev/null
done
grep -Fxq 'Starting Linux' uboot.strings
grep -Fxq 'stdout=serial' uboot.strings
grep -Fxq 'stderr=serial,vga' uboot.strings
if grep -Eq 'measure Wi-Fi supply|king.uboot=sd11|Starting Linux 6' uboot.strings; then exit 1; fi
if [[ $id == 68181301 ]]; then
    grep -Fxq 'KING6818 - SD boot' uboot.strings
    grep -q 'KING6818 pins ALIVE2=' uboot.strings
    test "$(fdtget dts/dt.dtb /aliases mmc0)" = /mmc@c0062000
    test "$(fdtget dts/dt.dtb /mmc@c0069000 status)" = disabled
else
    grep -q 'eMMC boot' uboot.strings
    test "$(fdtget dts/dt.dtb /aliases mmc0)" = /mmc@c0069000
    test "$(fdtget dts/dt.dtb /mmc@c0062000 status)" = disabled
fi
./king6818/art.sh "$out/boot"
install -m644 fip-nonsecure.img "$out/"
if [[ -n ${KING_DEBUG_DIR:-} ]]; then
    mkdir -p "$KING_DEBUG_DIR"
    cp .config dts/dt.dtb u-boot uboot.strings "$KING_DEBUG_DIR/"
fi
