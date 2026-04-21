from pathlib import Path
from shutil import copy2

Import("env")


def export_m5launcher(source, target, env):
    firmware = Path(str(target[0]))
    out_dir = Path(env.subst("$PROJECT_DIR")) / "dist"
    out_dir.mkdir(exist_ok=True)

    out = out_dir / "SuperBuddy-Akibaru-Cardputer-ADV-M5Launcher.bin"
    copy2(firmware, out)

    with out.open("rb") as f:
        magic = f.read(1)
    if magic != b"\xE9":
        raise RuntimeError(f"{out.name} is not an ESP32 app image; expected magic 0xE9")

    print(f"Exported M5Launcher app image: {out}")


env.AddPostAction("$BUILD_DIR/firmware.bin", export_m5launcher)
