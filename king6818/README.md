# KING6818 2 GiB · U-Boot 与开机画面

在 Debian 12 x86_64 上从仓库根目录执行。使用 Debian 的 AArch64 工具链，无需 Linux 内核源码、板端凭据或其他项目。

```sh
sudo apt-get install --no-install-recommends git build-essential gcc-aarch64-linux-gnu \
    binutils-aarch64-linux-gnu device-tree-compiler bc bison flex libssl-dev \
    pkg-config python3 imagemagick
./king6818/build.sh sd
./king6818/build.sh emmc
```

脚本编译已提交的 HEAD。可用 KING_REV 指定提交，JOBS 设置并行数，CROSS_COMPILE 设置工具链前缀。可选第二个参数指定输出目录。默认输出到 `build-king6818/sd/` 和 `build-king6818/emmc/`。两者的控制器、启动分区编号及板级上电逻辑不同，不能混用。两者均保留 1 秒串口启动倒计时。HDMI 显示启动介质和 Starting Linux，详细日志输出到串口。

| 产物 | 用途 |
| --- | --- |
| bl1-king6818-2g.bin | 2 GiB DDR3，SD 选 SDHC0，eMMC 选 SDHC2 用户区 |
| fip-loader.img、fip-secure.img | 已校验的引导和安全固件 |
| fip-nonsecure.img | BL33 固件，仅是引导链的一个组件。不能作为整盘镜像写入 |
| boot/boot.ini | HDMI 日志和图层配置 |
| boot/background.bmp | 1280×720，24 位无压缩背景 |
| boot/logo.bmp | 32 位 BGRA，保留原图透明边缘 |
| uboot.commit、SHA256SUMS | 源码版本及产物校验 |

在输出目录执行 `sha256sum -c SHA256SUMS`。GitHub Actions 的 KING6818 U-Boot 工作流通过 workflow_dispatch 手动触发，两种介质分别上传构建产物。工作流不部署固件或发布 Release。

## 引导固件来源

[prebuilt](prebuilt) 中三个原始文件取自 FriendlyARM [sd-fuse_s5p6818](https://github.com/friendlyarm/sd-fuse_s5p6818/tree/832406e42e9f01bc59d555125fbeb7e866b4576f/prebuilt) 的同名目录，输入由 SHA256SUMS 锁定。bl1.py 只在输出副本修改 DDR 双 Rank 选择（0x1d60）和 eMMC 端口（0x50）。FIP loader、secure 原样使用，nonsecure 从本仓库源码编译。按 512 字节扇区计，四个文件的起始位置依次为 1、129、769、3841。预编译组件独立于 U-Boot 源码，公开分发前核对上游许可。

## 开机主题

默认素材在 [art](art)，包括原始 [boot-logo.png](art/boot-logo.png)、[background.png](art/background.png) 和 [boot.ini](art/boot.ini)。可以替换 PNG 再提交构建。单独转换当前工作区的素材可执行以下命令，无需提交或编译固件。

```sh
./king6818/art.sh "$PWD/build-king6818/preview/boot"
```

U-Boot 从当前启动分区根目录读取三个文件。已安装支持启动图的版本时，只需把生成的 boot/ 目录内三个文件放进板端 /boot/king/，同步后重启。勿嵌套额外的 boot/ 目录。图片独立于 1 MiB 的固件槽位。两张图片均不可用时恢复文字控制台。Linux 接管屏幕之后的画面由系统管理。

- 背景等比居中裁剪。LOGO 在超出屏幕时等比缩小，默认 512×512 居中。
- boot.ini 采用单行 key=value，最大 1024 字节。background 和 logo 填写分区根目录文件名，留空关闭对应图层。logo_position 支持 center、top。
- console 支持 transparent、opaque、off，串口日志不受影响。console_color 使用六位 RGB。粉蓝背景使用深紫色 49365f。
- 板端查看 `/proc/device-tree/chosen/king,boot-art` 可核对加载结果。成功读取两层时为 background+logo。

## 从内核或其他仓库调用

由调用方保存 U-Boot 仓库地址和版本。将完整提交号放入调用方根目录的 `uboot.commit`，并设置 `UBOOT_URL`。在已安装上述依赖的干净工作区运行以下 Bash 命令。无需触发本仓库的 Actions，内核和 U-Boot 可以分别构建。

```bash
set -eu
rev=$(cat uboot.commit)
git clone --no-checkout "$UBOOT_URL" u-boot
git -C u-boot checkout --detach "$rev"
for target in sd emmc; do
    out="$PWD/artifacts/uboot/$target"
    env -u KBUILD_OUTPUT -u KBUILD_SRC -u KCONFIG_CONFIG -u O \
        KING_REV="$rev" CROSS_COMPILE=aarch64-linux-gnu- \
        ./u-boot/king6818/build.sh "$target" "$out"
    cmp uboot.commit "$out/uboot.commit"
    (cd "$out" && sha256sum -c SHA256SUMS)
done
```

每种介质只打包对应目录的固件和启动文件。将 `boot/` 里的三个文件与 Image.gz、king6818.dtb放在同一启动分区根目录。保留校验清单和提交号用于追踪版本。若只制作一种介质，可只运行该目标。

## Linux 启动文件

SD 与 eMMC 均从 mmc 0:1 的 ext4 根目录加载。新版布局的启动分区为 32 MiB。用 Linux 的 `make Image.gz` 生成单个 gzip 流。板级命令 `kingload` 在 0x48000000 暂存最多 16 MiB 的压缩数据，校验 gzip CRC、长度和 ARM64 标识，解压至 0x40080000（最多 32 MiB）。设备树仍加载到 0x49000000，再由 booti 启动。

旧卡只有 Image 时仍可启动。存在 Image.gz 时优先使用它，解压失败会停止启动。旧版 U-Boot 无法读取仅含 Image.gz 的新卡。请先推送本仓库，再触发 Linux 的打包工作流。更新已有系统时不要仅替换同目录的 Image 而留下旧的 Image.gz。
启动分区根目录 boot.ini 使用 resolution=1080p 或 resolution=720p，均为 60 Hz。缺省或无效时沿用 720p。固件在初始化 HDMI 前读取，向 Linux 交接对应的 simple-framebuffer 和 /chosen/king,hdmi-vic。两种模式共用 720p 背景，1080p 下自动放大背景，Logo 保持原尺寸。

CPU 超频由启动分区 boot.ini 的 `overclock=0` 或 `overclock=1` 选择。kingload 将选择转换为 `king6818_cpufreq.overclock` 内核参数。缺失、重复或无效的设置默认关闭。需配合支持此参数的 KING6818 调频模块。
