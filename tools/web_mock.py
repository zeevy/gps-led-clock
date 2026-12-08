#!/usr/bin/env python3
"""Make the web page's test replies (web/mock/*.json) with the firmware's JSON writers.

Builds tools/web_mock.cpp with the C++ compiler of the PC, against the writers in
lib/WifiLogic, and runs it. --check writes into a temporary folder and fails when a
file in web/mock differs, so the replies the page is tested with are always the ones
the firmware sends.

    python3 tools/web_mock.py           writes web/mock
    python3 tools/web_mock.py --check   only compares
"""

import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
CLOCK_LIB = ROOT / "lib" / "ClockLogic"
WIFI_LIB = ROOT / "lib" / "WifiLogic"
MOCK = ROOT / "web" / "mock"
FILES = ["state.json", "settings.json", "wifi.json", "session.json", "alarms.json", "reminders.json", "system.json", "pins.json", "pins-d1_mini.json", "ha.json", "ha-online.json", "ha-waiting.json", "settings-ha.json"]


def build(folder: pathlib.Path) -> pathlib.Path:
    program = folder / "web_mock"
    compiler = os.environ.get("CXX", "c++")
    sources = ([ROOT / "tools" / "web_mock.cpp"]
               + [WIFI_LIB / name for name in ("JsonOut.cpp", "WebJson.cpp", "Settings.cpp", "PinRules.cpp")]
               + [CLOCK_LIB / name for name in ("Events.cpp", "Reminders.cpp", "ClockLogic.cpp", "TextWriter.cpp")])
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
        if check:
            stale = [f for f in FILES if not (MOCK / f).exists() or (MOCK / f).read_bytes() != (out / f).read_bytes()]
            if stale:
                print("web/mock is not what the firmware writes: " + ", ".join(stale) + ". Run python3 tools/web_mock.py and commit it.")
                return 1
            print("web/mock matches the firmware's JSON writers.")
            return 0
        MOCK.mkdir(parents=True, exist_ok=True)
        for f in FILES:
            shutil.copyfile(out / f, MOCK / f)
        print("Wrote web/mock: " + ", ".join(FILES))
    return 0


if __name__ == "__main__":
    sys.exit(main())
