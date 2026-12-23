"""Compiles every example for one board: python tools/build_examples.py X1E|X1P|X1EV2 [name filter]

Needs PlatformIO (pip install platformio). Exits with 1 if an example does not compile.
"""
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FOLDERS = {"X1E": "X1E", "X1P": "X1P", "X1EV2": "EvoX1EV2"}
# These use EvoAdv.h, EvoTCS34725 or EvoBNO055, which are not in the library any more.
OUTDATED = {"Robotics/EvoIMU", "Robotics/EvoMotorPairTest", "Robotics/PDLineTrack"}


def main():
    if len(sys.argv) < 2 or sys.argv[1] not in FOLDERS:
        sys.exit(__doc__)
    board, wanted = sys.argv[1], sys.argv[2] if len(sys.argv) > 2 else ""
    project = ROOT / ".pio-examples" / board
    source = project / "src"
    project.mkdir(parents=True, exist_ok=True)
    # One project for all examples, so that the library is compiled only once.
    # The X1E is built without a board choice, as its users have it.
    (project / "platformio.ini").write_text(f"""[platformio]
boards_dir = {(ROOT / "boards" / "platformio").as_posix()}
[env:{board}]
platform = espressif32@7.0.1
board = {"esp32-s3-devkitm-1" if board == "X1E" else "evo" + board.lower()}
framework = arduino
build_flags = {"-DARDUINO_USB_CDC_ON_BOOT=1" if board == "X1E" else ""}
lib_deps = symlink://{ROOT.as_posix()}
""")
    folder = ROOT / "examples" / FOLDERS[board]
    sketches = {s.parent.relative_to(folder).as_posix(): s.parent for s in sorted(folder.rglob("*.ino"))}
    sketches["PlatformIO"] = ROOT / "examples" / "PlatformIO" / "src"
    failed = []
    for name, path in sketches.items():
        if wanted not in name:
            continue
        if name in OUTDATED:
            print(f"skipped  {name} (outdated)", flush=True)
            continue
        shutil.rmtree(source, ignore_errors=True)
        shutil.copytree(path, source)
        result = subprocess.run([sys.executable, "-m", "platformio", "run", "-s", "-d", str(project)],
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
        print(f"{'FAILED ' if result.returncode else 'ok     '}  {name}", flush=True)
        if result.returncode:
            print(result.stdout, flush=True)
            failed.append(name)
    if failed:
        sys.exit(f"{len(failed)} failed: {', '.join(failed)}")


main()
