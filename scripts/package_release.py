from __future__ import annotations

import shutil
import zipfile
from pathlib import Path


PROJECT = "SuperBuddy-Akibaru-Cardputer-ADV"
BIN_NAME = f"{PROJECT}-M5Launcher.bin"


def copy_file(src: Path, dst: Path) -> None:
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)


def main() -> None:
    root = Path(__file__).resolve().parents[1]
    release_root = root / "release"
    out_dir = release_root / PROJECT
    zip_path = release_root / f"{PROJECT}.zip"
    firmware = root / "dist" / BIN_NAME

    if not firmware.exists():
        raise SystemExit(f"Missing firmware: {firmware}. Run `python -m platformio run` first.")

    if out_dir.exists():
        shutil.rmtree(out_dir)
    out_dir.mkdir(parents=True)

    copy_file(firmware, out_dir / BIN_NAME)
    copy_file(root / "README.md", out_dir / "README.md")
    copy_file(root / "LICENSE", out_dir / "LICENSE")
    copy_file(root / "requirements-host.txt", out_dir / "requirements-host.txt")
    copy_file(root / "Start-SuperBuddy.ps1", out_dir / "Start-SuperBuddy.ps1")
    copy_file(root / "tools" / "cardputer_bridge.py", out_dir / "tools" / "cardputer_bridge.py")
    copy_file(root / ".claude" / "settings.cardputer-example.json", out_dir / ".claude" / "settings.cardputer-example.json")

    (out_dir / "RELEASE_NOTES.md").write_text(
        f"""# {PROJECT}

Author: Akibaru

## English

This release contains the M5Launcher app image and the one-click Claude Code bridge for SuperBuddy on M5Stack Cardputer-ADV.

- Firmware: `{BIN_NAME}`
- One-click bridge: `Start-SuperBuddy.ps1`
- BLE advertising prefix remains `Claude-` for compatibility with Claude Desktop and the local bridge.

Based on https://github.com/anthropics/claude-desktop-buddy

Thanks to https://github.com/bryant24hao/deskpet-firmware for the Cardputer port reference.

## 中文

此发布包包含适用于 M5Stack Cardputer-ADV 的 SuperBuddy M5Launcher 固件镜像和 Claude Code 一键桥接脚本。

- 固件：`{BIN_NAME}`
- 一键桥接：`Start-SuperBuddy.ps1`
- BLE 广播前缀保持为 `Claude-`，用于兼容 Claude Desktop 和本地桥接程序。

本项目基于 https://github.com/anthropics/claude-desktop-buddy

鸣谢 https://github.com/bryant24hao/deskpet-firmware 提供 Cardputer 移植参考。
""",
        encoding="utf-8",
    )

    if zip_path.exists():
        zip_path.unlink()
    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED) as zf:
        for path in out_dir.rglob("*"):
            if path.is_file():
                zf.write(path, path.relative_to(release_root))

    print(f"Release directory: {out_dir}")
    print(f"Release zip: {zip_path}")


if __name__ == "__main__":
    main()
