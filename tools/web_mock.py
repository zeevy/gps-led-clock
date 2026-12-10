#!/usr/bin/env python3
"""Make the web page's test replies and the facts it shares with the firmware.

Builds tools/web_mock.cpp with the C++ compiler of the PC, against the writers in
lib/WifiLogic, and runs it. It writes:

    web/mock/*.json              the replies the page is tested with, from the firmware's JSON writers
    web/src/data/limits.json     the limits the page checks its forms against, from the C++ constants
    web/src/data/board-names.json  the boards in words, from boards.json (tools/boards.py)

--check writes into a temporary folder and fails when a file differs, so the page
always has what the firmware sends and takes.

    python3 tools/web_mock.py           writes them all
    python3 tools/web_mock.py --check   only compares
"""

import json
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

from boards import load as load_boards  # tools/boards.py

ROOT = pathlib.Path(__file__).resolve().parent.parent
CLOCK_LIB = ROOT / "lib" / "ClockLogic"
WIFI_LIB = ROOT / "lib" / "WifiLogic"
MOCK = ROOT / "web" / "mock"
DATA = ROOT / "web" / "src" / "data"
MOCK_FILES = ["state.json", "settings.json", "wifi.json", "session.json", "alarms.json", "reminders.json", "system.json", "pins.json", "pins-d1_mini.json", "ha.json", "ha-online.json", "ha-waiting.json", "settings-ha.json"]
# Each file and the folder it goes in
FILES = {**{name: MOCK for name in MOCK_FILES}, "limits.json": DATA, "board-names.json": DATA}


def write_board_names(folder: pathlib.Path) -> None:
    names = {env: board["name"] for env, board in load_boards().items() if "name" in board}
    (folder / "board-names.json").write_text(json.dumps(names, indent=2) + "\n")


def build(folder: pathlib.Path) -> pathlib.Path:
    program = folder / "web_mock"
    compiler = os.environ.get("CXX", "c++")
    sources = ([ROOT / "tools" / "web_mock.cpp"]
               + [WIFI_LIB / name for name in ("JsonOut.cpp", "WebJson.cpp", "Settings.cpp", "PinRules.cpp")]
               + [CLOCK_LIB / name for name in ("Events.cpp", "Reminders.cpp", "ClockLogic.cpp", "TextWriter.cpp", "Frame.cpp", "Font.cpp")])
    subprocess.run(
        [compiler, "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", str(CLOCK_LIB), "-I", str(WIFI_LIB), "-o", str(program)] + [str(s) for s in sources],
        check=True,
    )
    return program


def main() -> int:
    check = "--check" in sys.argv[1:]
    with tempfile.TemporaryDirectory() as temp:
        temp = pathlib.Path(temp)
        out = temp / "mock"
        out.mkdir()
        subprocess.run([str(build(temp)), str(out)], check=True)
        write_board_names(out)
        if check:
            stale = [f for f, folder in FILES.items() if not (folder / f).exists() or (folder / f).read_bytes() != (out / f).read_bytes()]
            if stale:
                print("Not what the firmware writes: " + ", ".join(stale) + ". Run python3 tools/web_mock.py and commit them.")
                return 1
            print("web/mock, limits.json and board-names.json match the firmware.")
            return 0
        MOCK.mkdir(parents=True, exist_ok=True)
        for f, folder in FILES.items():
            shutil.copyfile(out / f, folder / f)
        print("Wrote " + ", ".join(FILES))
    return 0


if __name__ == "__main__":
    sys.exit(main())
