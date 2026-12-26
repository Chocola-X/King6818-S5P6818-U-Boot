# KING6818 U-Boot Adaptation

Secondary development adaptation of the [FriendlyELEC](https://github.com/friendlyarm/u-boot) `nanopi2-v2016.01` branch (U-Boot 2016.01) for the **KING6818 development board** (S5P6818 SoC, octa-core Cortex-A53).

## Project Background

The KING6818 is a Rongpin S5P6818 development board that shares the same SoC with the FriendlyELEC NanoPC-T3 / NanoPi3. Since U-Boot mainline has no S5P6818 support, the FriendlyELEC public BSP code is reused for board-level adaptation.

Boot chain: `BootROM → 2ndboot → FIP(U-Boot) → Linux Kernel`. U-Boot serves as the BL33 firmware loading ARM64 kernel images via `booti`.

## Upstream Base

| Item | Info |
|------|------|
| Upstream repo | https://github.com/friendlyarm/u-boot |
| Upstream branch | `nanopi2-v2016.01` |
| Fork point | `5da53276` (2021-07-10) |
| U-Boot version | 2016.01 |
| Adaptation commits | 9 |
| Author | Chocola-X \<chocola@nekopara.uk\> |

## Adaptation Overview

The following 9 commits constitute the full adaptation from upstream `nanopi2-v2016.01` to `master`:

| Commit | Date | Description |
|--------|------|-------------|
| `199d845c` | 2026-12-22 | Enable RTL8723BU Wi-Fi module power rails |
| `be3fc1f7` | 2026-12-22 | Require long power key press to boot |
| `1eb02f27` | 2026-12-22 | Initialize AXP228 PMIC rail voltages |
| `e2051624` | 2026-12-22 | Add power-key fastboot entry |
| `cae80525` | 2026-12-22 | Isolate SD Wi-Fi power test, clean up board code |
| `45a1e95a` | 2026-12-26 | HDMI boot artwork compositing (background + logo) |
| `c50f5f8a` | 2026-12-26 | Build scripts and default boot artwork assets |
| `dd1168d8` | 2026-12-26 | Build documentation and GitHub Actions workflow |
| `6e22a283` | 2026-12-26 | External repository pinned build documentation |

## Change Details

### 1. Board Code Refactor (`board/s5p6818/nanopi3/board.c`)

Removed NanoPi3 LCD/backlight/one-wire/hardware-version/recovery-key logic, replaced with KING6818-specific initialization:

- **Wi-Fi power init** (`bd_wifi_power_init`): Three-step GPIO sequence (GPIOC27 → ALIVE2 → GPIOB24) to power on the RTL8723BU USB Wi-Fi module
- **AXP228 PMIC**: Initialize AXP228 rail voltages for stable peripheral power
- **Power key policy**: Require long press to boot (anti-mistouch), short press enters fastboot mode
- **HDMI display**: Direct call to `bd_setup_lcd_by_name("HDMI720P60")` replacing the original LCD init flow
- **Board name**: `checkboard()` outputs `KING6818 SD` or `KING6818 eMMC`
- **Ethernet MAC**: Skip EEPROM read (board DM9000 has no EEPROM), use fixed address
- **Boot log**: SD variant includes a 15-second Wi-Fi power test window; eMMC variant has no such wait
- **FDT propagation**: Write `king,boot-art` property to `/chosen` node for kernel to confirm boot artwork status

### 2. Device Tree Adaptation (`arch/arm/dts/s5p6818-nanopi3.dts`)

| Item | Upstream (NanoPi3) | Adapted (KING6818) |
|------|---------------------|---------------------|
| mmc0 alias | `mmc@c0069000` (eMMC) | `mmc@c0062000` (SD) |
| eMMC (mmc@c0069000) | `status = "okay"` | `status = "disabled"` |
| Display type | `lcd-type = "lvds"` | `lcd-type = "hdmi"` |

### 3. Configuration Header (`include/configs/s5p6818_nanopi3.h`)

- Command prompt: `nanopi3#` → `king6818#`
- Environment: Changed from MMC-persistent to volatile (not written to MMC, defaults on each boot)
- Removed legacy splash screen config (`CONFIG_VIDEO_LOGO` / `CONFIG_SPLASH_SCREEN` etc.)
- Added `CONFIG_CONSOLE_MUX` for multi-console output
- Removed NanoPi3 bootcommand/extra_env macro blocks, simplified to minimal KING6818 config

### 4. HDMI Boot Artwork (`board/s5p6818/nanopi3/bootart.c`, `drivers/video/cfb_console.c`)

- Read `boot.ini` config and BMP layers (background + logo) from boot partition root
- Composite background image and logo under scrolling CFB text console; text scrolling does not move the underlying image
- Serial console and text-only fallback preserved (auto-revert when images unavailable)
- `boot.ini` format: single-line `key=value`, supports `background`, `logo`, `logo_position`, `console`, `console_color`
- Background: 1280x720 24-bit BMP, centered with aspect-crop
- Logo: 32-bit BGRA BMP, default 512x512 centered

### 5. Build System (`king6818/` directory)

- `build.sh` — Main build script, supports `sd` / `emmc` targets
- `compile.sh` — Compile U-Boot firmware
- `prepare.sh` — Prepare build environment (toolchain check, dependency install)
- `art.sh` — Convert PNG assets to BMP (using ImageMagick)
- `art/` — Raw assets (`background.png`, `boot-logo.png`, `boot.ini`)
- Supports `KING_REV` (pin commit), `JOBS` (parallelism), `CROSS_COMPILE` (toolchain prefix) env vars

### 6. CI/CD (`.github/workflows/king6818.yml`)

- GitHub Actions manual trigger (`workflow_dispatch`)
- SD and eMMC variants built and uploaded separately
- No automatic firmware deployment or Release publishing

### 7. libfdt Header Conflict Fix (`include/libfdt.h`, `include/libfdt_env.h`, `tools/Makefile`)

Resolves guard conflict between host system `dtc` package `libfdt.h` and U-Boot's bundled version:
- `include/libfdt.h`: Add `#define LIBFDT_H` after guard to suppress system version
- `include/libfdt_env.h`: Add `#define LIBFDT_ENV_H` after guard
- `tools/Makefile`: Add `HOST_EXTRACFLAGS += -I$(srctree)/include` to prioritize U-Boot version

## Branch Structure

| Branch | Description |
|--------|-------------|
| `master` | KING6818 adaptation result (current branch) |
| `origin/nanopi2-v2016.01` | FriendlyELEC upstream branch (read-only reference) |

## Build Instructions

```sh
sudo apt-get install --no-install-recommends git build-essential gcc-aarch64-linux-gnu \
    binutils-aarch64-linux-gnu device-tree-compiler bc bison flex libssl-dev \
    pkg-config python3 imagemagick
./king6818/build.sh sd
./king6818/build.sh emmc
```

See [`king6818/README.md`](king6818/README.md) for detailed build documentation.

## License

GPL-2.0+ (inherited from U-Boot upstream)
