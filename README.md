# SuperBuddy-Akibaru-Cardputer-ADV

Author: Akibaru

## English

SuperBuddy-Akibaru-Cardputer-ADV is a M5Stack Cardputer-ADV companion firmware for Claude Code and Claude Desktop. It is based on Anthropic's `claude-desktop-buddy` hardware buddy protocol and includes a local Claude Code bridge plus an M5Launcher-ready firmware image.

This project is based on https://github.com/anthropics/claude-desktop-buddy

Special thanks to https://github.com/bryant24hao/deskpet-firmware for the Cardputer firmware reference.

### One-Click Claude Code Use

Run this on your Windows PC from the project directory:

```powershell
.\Start-SuperBuddy.ps1
```

The script will create or reuse `.venv`, install host dependencies, merge Claude Code HTTP hooks into `.claude/settings.local.json`, and start the local BLE bridge in the foreground.

Keep the PowerShell window open. Press `Ctrl+C` to stop.

Setup only, without starting the bridge:

```powershell
.\Start-SuperBuddy.ps1 -SetupOnly
```

Expected flow:

1. Install and boot the M5Launcher firmware on Cardputer-ADV.
2. Run `.\Start-SuperBuddy.ps1` on the PC.
3. Open Claude Code in this project.
4. When Claude Code asks for permission, approve or deny on Cardputer.

Approval keys:

- `Enter`: allow once.
- `Del`, `Backspace`, or `Esc`: deny.

Runtime hotkeys:

- `Fn+L`: switch English/Chinese UI.
- `Fn+=`: larger text.
- `Fn+-`: smaller text.
- `Fn+.`: louder.
- `Fn+,`: quieter.

Text size defaults to `2` and cycles within `1`, `2`, and `3`. The approval screen uses the same text size setting.

### M5Launcher Firmware

Build:

```powershell
$env:PLATFORMIO_CORE_DIR="$PWD\.platformio"
python -m platformio run
```

M5Launcher app image:

```text
dist/SuperBuddy-Akibaru-Cardputer-ADV-M5Launcher.bin
```

Load this `.bin` through M5Launcher SD card or WebUI. It is an app image, not a merged bootloader/partition/app image.

### Release Package

After building firmware, create the release package:

```powershell
python scripts\package_release.py
```

Outputs:

```text
release/SuperBuddy-Akibaru-Cardputer-ADV/
release/SuperBuddy-Akibaru-Cardputer-ADV.zip
```

The release package contains the M5Launcher `.bin`, one-click bridge script, bridge source, dependencies, hook example, license, release notes, and this README.

### Compatibility Notes

- BLE advertising still uses the `Claude-XXXX` prefix for compatibility with Claude Desktop and the local bridge.
- The BLE link is currently unencrypted (`status.sec=false`), suitable for local experiments.
- GIF character folder-push is not included in the M5Launcher release because M5Launcher owns the runtime partition table.

## 中文

SuperBuddy-Akibaru-Cardputer-ADV 是 Akibaru 为 M5Stack Cardputer-ADV 整理的 Claude Code / Claude Desktop 硬件伙伴固件。它基于 Anthropic 的 `claude-desktop-buddy` 硬件 Buddy 协议，包含 Claude Code 本地桥接程序，并输出可由 M5Launcher 加载的固件镜像。

本项目基于 https://github.com/anthropics/claude-desktop-buddy

特别鸣谢 https://github.com/bryant24hao/deskpet-firmware 提供 Cardputer 固件移植参考。

### Claude Code 一键使用

在 Windows 电脑上进入项目目录后运行：

```powershell
.\Start-SuperBuddy.ps1
```

脚本会自动创建或复用 `.venv`，安装电脑端依赖，把 Claude Code HTTP hooks 合并到 `.claude/settings.local.json`，然后以前台方式启动本地 BLE 桥接。

保持 PowerShell 窗口打开。停止时按 `Ctrl+C`。

只配置环境和 hooks，不启动桥接：

```powershell
.\Start-SuperBuddy.ps1 -SetupOnly
```

使用流程：

1. 在 Cardputer-ADV 上通过 M5Launcher 安装并启动固件。
2. 在电脑上运行 `.\Start-SuperBuddy.ps1`。
3. 在这个项目中打开 Claude Code。
4. Claude Code 请求权限时，在 Cardputer 上批准或拒绝。

审批按键：

- `Enter`：允许一次。
- `Del`、`Backspace` 或 `Esc`：拒绝。

运行时快捷键：

- `Fn+L`：切换英文/中文界面。
- `Fn+=`：放大字号。
- `Fn+-`：缩小字号。
- `Fn+.`：增大音量。
- `Fn+,`：减小音量。

字号默认是 `2`，可在 `1`、`2`、`3` 三档之间调节。审批界面同步使用同一个字号设置。

### M5Launcher 固件

构建：

```powershell
$env:PLATFORMIO_CORE_DIR="$PWD\.platformio"
python -m platformio run
```

M5Launcher app 镜像：

```text
dist/SuperBuddy-Akibaru-Cardputer-ADV-M5Launcher.bin
```

通过 M5Launcher 的 SD 卡或 WebUI 加载这个 `.bin`。它是 app image，不是 bootloader + partition table + app 的 merged image。

### 发布包

构建固件后生成发布包：

```powershell
python scripts\package_release.py
```

输出：

```text
release/SuperBuddy-Akibaru-Cardputer-ADV/
release/SuperBuddy-Akibaru-Cardputer-ADV.zip
```

发布包包含 M5Launcher `.bin`、一键桥接脚本、桥接源码、依赖文件、Claude Code hook 示例、许可证、release notes 和本说明。

### 兼容说明

- BLE 广播名仍保留 `Claude-XXXX` 前缀，用于兼容 Claude Desktop 和本地桥接程序。
- 当前 BLE 链路未加密（`status.sec=false`），适合本地实验。
- M5Launcher 发布版不包含 GIF character folder-push，因为 M5Launcher 场景下运行时分区表由 Launcher 管理。
