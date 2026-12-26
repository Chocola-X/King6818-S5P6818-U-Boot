# KING6818 U-Boot 适配

基于 [FriendlyELEC](https://github.com/friendlyarm/u-boot) 的 `nanopi2-v2016.01` 分支（U-Boot 2016.01），为 **KING6818 开发板**（S5P6818 SoC，八核 Cortex-A53）进行二次开发适配。

## 项目背景

KING6818 是容品（Rongpin）的 S5P6818 开发板，与 FriendlyELEC NanoPC-T3 / NanoPi3 使用同一颗 SoC。因 U-Boot 主线无 S5P6818 支持，故复用 FriendlyELEC 公开 BSP 代码进行板级适配。

引导链：`BootROM → 2ndboot → FIP(U-Boot) → Linux Kernel`，U-Boot 作为 BL33 固件加载 ARM64 内核镜像（`booti`）。

## 上游基础

| 项目 | 信息 |
|------|------|
| 上游仓库 | https://github.com/friendlyarm/u-boot |
| 上游分支 | `nanopi2-v2016.01` |
| 分叉点 | `5da53276` (2021-07-10) |
| U-Boot 版本 | 2016.01 |
| 适配提交数 | 9 |
| 适配作者 | Chocola-X \<chocola@nekopara.uk\> |

## 适配变更概览

以下 9 个提交构成从上游 `nanopi2-v2016.01` 到 `master` 的全部适配变更：

| 提交 | 日期 | 说明 |
|------|------|------|
| `199d845c` | 2026-12-22 | 启用 RTL8723BU Wi-Fi 模块电源轨 |
| `be3fc1f7` | 2026-12-22 | 要求长按电源键启动 |
| `1eb02f27` | 2026-12-22 | 初始化 AXP228 PMIC 电压轨 |
| `e2051624` | 2026-12-22 | 添加电源键 fastboot 入口 |
| `cae80525` | 2026-12-22 | 隔离 SD Wi-Fi 电源测试，清理板级代码 |
| `45a1e95a` | 2026-12-26 | HDMI 启动画面合成（背景图 + LOGO） |
| `c50f5f8a` | 2026-12-26 | 构建脚本与默认启动画面素材 |
| `dd1168d8` | 2026-12-26 | 构建文档与 GitHub Actions 工作流 |
| `6e22a283` | 2026-12-26 | 外部仓库调用构建的文档 |

## 变更详情

### 1. 板级代码重构 (`board/s5p6818/nanopi3/board.c`)

移除 NanoPi3 的 LCD/背光/单总线/硬件版本/恢复键等逻辑，替换为 KING6818 专有初始化：

- **Wi-Fi 电源初始化** (`bd_wifi_power_init`)：通过 GPIOC27 → ALIVE2 → GPIOB24 三步 GPIO 序列为 RTL8723BU USB Wi-Fi 模块上电
- **AXP228 PMIC**：初始化 AXP228 电压轨，为外设提供稳定供电
- **电源键策略**：要求长按电源键才启动（防误触），短按进入 fastboot 模式
- **HDMI 显示**：直接调用 `bd_setup_lcd_by_name("HDMI720P60")` 替代原来的 LCD 初始化流程
- **板名标识**：`checkboard()` 输出 `KING6818 SD` 或 `KING6818 eMMC`
- **以太网 MAC**：跳过 EEPROM 读取（板载 DM9000 无 EEPROM），使用固定地址
- **启动日志**：SD 版本包含 15 秒 Wi-Fi 供电测试窗口，eMMC 版本无此等待
- **FDT 传递**：在 `/chosen` 节点写入 `king,boot-art` 属性，供内核确认启动画面加载状态

### 2. 设备树适配 (`arch/arm/dts/s5p6818-nanopi3.dts`)

| 项目 | 上游 (NanoPi3) | 适配 (KING6818) |
|------|----------------|-----------------|
| mmc0 别名 | `mmc@c0069000` (eMMC) | `mmc@c0062000` (SD) |
| eMMC (mmc@c0069000) | `status = "okay"` | `status = "disabled"` |
| 显示类型 | `lcd-type = "lvds"` | `lcd-type = "hdmi"` |

### 3. 配置头文件 (`include/configs/s5p6818_nanopi3.h`)

- 命令提示符：`nanopi3#` → `king6818#`
- 环境变量：从 MMC 持久化改为 volatile（不写 MMC，每次启动用默认值）
- 移除旧 splash screen 配置（`CONFIG_VIDEO_LOGO` / `CONFIG_SPLASH_SCREEN` 等）
- 添加 `CONFIG_CONSOLE_MUX` 支持多控制台输出
- 移除 NanoPi3 的 bootcommand/extra_env 大段宏定义，简化为 KING6818 所需的最小配置

### 4. HDMI 启动画面 (`board/s5p6818/nanopi3/bootart.c`, `drivers/video/cfb_console.c`)

- 从启动分区根目录读取 `boot.ini` 配置文件和 BMP 图层（背景图 + LOGO）
- 在 CFB 滚动文字控制台下合成显示背景图和 LOGO，文字滚动不移动底层图像
- 保留串口控制台和纯文字回退模式（图片不可用时自动恢复）
- `boot.ini` 格式：单行 `key=value`，支持 `background`、`logo`、`logo_position`、`console`、`console_color` 等选项
- 背景图：1280x720 24-bit BMP，等比居中裁剪
- LOGO：32-bit BGRA BMP，默认 512x512 居中

### 5. 构建系统 (`king6818/` 目录)

- `build.sh` — 主构建脚本，支持 `sd` / `emmc` 两种目标
- `compile.sh` — 编译 U-Boot 固件
- `prepare.sh` — 准备构建环境（工具链检查、依赖安装）
- `art.sh` — 转换 PNG 素材为 BMP（使用 ImageMagick）
- `art/` — 原始素材（`background.png`、`boot-logo.png`、`boot.ini`）
- 支持 `KING_REV`（指定提交）、`JOBS`（并行数）、`CROSS_COMPILE`（工具链前缀）等环境变量

### 6. CI/CD (`.github/workflows/king6818.yml`)

- GitHub Actions 手动触发（`workflow_dispatch`）
- SD 和 eMMC 两种介质分别构建并上传产物
- 不自动部署固件或发布 Release

### 7. libfdt 头文件冲突修复 (`include/libfdt.h`, `include/libfdt_env.h`, `tools/Makefile`)

解决宿主机系统 `dtc` 包的 `libfdt.h` 与 U-Boot 内置版本的 guard 冲突：
- `include/libfdt.h`：guard 后加 `#define LIBFDT_H` 屏蔽系统版本
- `include/libfdt_env.h`：guard 后加 `#define LIBFDT_ENV_H`
- `tools/Makefile`：添加 `HOST_EXTRACFLAGS += -I$(srctree)/include` 让 U-Boot 版本优先

## 分支结构

| 分支 | 说明 |
|------|------|
| `master` | KING6818 适配成果（当前分支） |
| `origin/nanopi2-v2016.01` | FriendlyELEC 上游分支（只读参考） |

## 构建方法

```sh
sudo apt-get install --no-install-recommends git build-essential gcc-aarch64-linux-gnu \
    binutils-aarch64-linux-gnu device-tree-compiler bc bison flex libssl-dev \
    pkg-config python3 imagemagick
./king6818/build.sh sd
./king6818/build.sh emmc
```

详细构建说明见 [`king6818/README.md`](king6818/README.md)。

## 许可证

GPL-2.0+（继承自 U-Boot 上游）
