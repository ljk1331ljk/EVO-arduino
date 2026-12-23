"""Makes the Evo board package for the Arduino IDE: python tools/board_package.py [output folder]

Writes hardware/evo/esp32 (to try it from a sketchbook folder) and the zip file of the package.
Also updates boards/package_evo_index.json for the version in boards/arduino/platform.txt.
"""
import hashlib
import json
import shutil
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "boards" / "arduino"
INDEX = ROOT / "boards" / "package_evo_index.json"
REPOSITORY = "https://github.com/ljk1331ljk/EVO-arduino"
# Name in Tools > Board (also the class in Evo.h), and the build flag of the library.
BOARDS = {"EvoX1E": "EVO_BOARD_X1E", "EvoX1P": "EVO_BOARD_X1P", "EvoX1EV2": "EVO_BOARD_X1EV2"}


def boards_txt():
    common = (SOURCE / "common.txt").read_text(encoding="utf-8").splitlines()
    settings = [line for line in common if line and not line.startswith("#")]
    is_menu_title = [line.startswith("menu.") and line.split("=")[0].count(".") == 1 for line in settings]
    lines = [line for line in common if line.startswith("#")]
    lines += [line for line, title in zip(settings, is_menu_title) if title]
    for board, flag in BOARDS.items():
        lines += ["", f"{board}.name={board}"]
        for line, title in zip(settings, is_menu_title):
            if not title:
                lines.append(f"{board}.{line}")
        lines += [f"{board}.compiler.{language}.extra_flags=-D{flag}" for language in ("c", "cpp")]
    return "\n".join(lines) + "\n"


def main():
    output = Path(sys.argv[1] if len(sys.argv) > 1 else ROOT / ".board-package").resolve()
    platform_txt = (SOURCE / "platform.txt").read_text(encoding="utf-8")
    version = next(l.split("=")[1] for l in platform_txt.splitlines() if l.startswith("version="))
    files = {"boards.txt": boards_txt().encode()}
    for path in sorted(SOURCE.rglob("*")):
        if path.is_file() and path.name != "common.txt":
            data = path.read_bytes()
            # The same line ends on every computer, so that the checksum does not change.
            files[path.relative_to(SOURCE).as_posix()] = data if path.suffix == ".bin" else data.replace(b"\r\n", b"\n")

    folder = output / "hardware" / "evo" / "esp32"
    shutil.rmtree(folder, ignore_errors=True)
    output.mkdir(parents=True, exist_ok=True)
    archive = output / f"evo-boards-{version}.zip"
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_STORED) as z:
        for name, data in files.items():
            (folder / name).parent.mkdir(parents=True, exist_ok=True)
            (folder / name).write_bytes(data)
            # A fixed date, so that the same files always give the same checksum.
            z.writestr(zipfile.ZipInfo(f"evo-boards-{version}/{name}", (2026, 1, 1, 0, 0, 0)), data)

    data = archive.read_bytes()
    index = json.loads(INDEX.read_text(encoding="utf-8")) if INDEX.exists() else {"packages": [{
        "name": "evo", "maintainer": "Evo", "websiteURL": REPOSITORY, "email": "",
        "help": {"online": "https://evo.readthedocs.io"}, "platforms": [], "tools": []}]}
    platforms = index["packages"][0]["platforms"]
    platforms[:] = [p for p in platforms if p["version"] != version]
    platforms.insert(0, {
        "name": "Evo Boards", "architecture": "esp32", "version": version, "category": "Contributed",
        "help": {"online": "https://evo.readthedocs.io"},
        "url": f"{REPOSITORY}/releases/download/boards-v{version}/{archive.name}",
        "archiveFileName": archive.name, "checksum": "SHA-256:" + hashlib.sha256(data).hexdigest(),
        "size": str(len(data)), "boards": [{"name": b} for b in BOARDS], "toolsDependencies": []})
    INDEX.write_text(json.dumps(index, indent=2) + "\n", encoding="utf-8", newline="\n")
    print(folder, archive, sep="\n")


main()
