#!/usr/bin/env python3
"""The board list (boards.json at the top of the repo) and the firmware name.

boards.json has one entry per PlatformIO env, in the order CI builds them. An entry
can have:

    name     the board in words, for the clock's web page. Only the Wi-Fi boards.
    install  only the boards the install page installs (tools/install_site.py):
        chip        the chip family ESP Web Tools finds on the USB port
        serial      "uart" or "cdc" when two builds share a chip: which USB port the board has
        bootloader  where the bootloader starts in the factory image. None: one image at 0x0
        name, note  the board's row in the Boards table of the install page

The Nano envs have no Wi-Fi, so they have no name and no install. nano_full, nano_ldr
and nano_sun are CI only (see .github/ci/).

The envs in boards.json and in platformio.ini must be the same, apart from native,
which runs the unit tests on the PC. load() stops with a message when they differ.

The firmware name is `name` in the [platformio] section of platformio.ini.

    python3 tools/boards.py ci     the envs for the CI build matrix, as JSON
    python3 tools/boards.py name   the firmware name
"""

import configparser
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
BOARDS_FILE = ROOT / "boards.json"
PLATFORMIO_FILE = ROOT / "platformio.ini"
PC_ENVS = {"native"}


def platformio() -> configparser.ConfigParser:
    config = configparser.ConfigParser(interpolation=None)
    config.read(PLATFORMIO_FILE)
    return config


def firmware_name() -> str:
    return platformio().get("platformio", "name")


def load() -> dict:
    """The boards from boards.json, in its order."""
    boards = json.loads(BOARDS_FILE.read_text())
    envs = [s[len("env:"):] for s in platformio().sections() if s.startswith("env:")]
    envs = [e for e in envs if e not in PC_ENVS]
    only_json = [e for e in boards if e not in envs]
    only_ini = [e for e in envs if e not in boards]
    if only_json or only_ini:
        raise SystemExit(
            "boards.json and platformio.ini do not have the same envs."
            + (f" Only in boards.json: {', '.join(only_json)}." if only_json else "")
            + (f" Only in platformio.ini: {', '.join(only_ini)}." if only_ini else "")
        )
    return boards


def main() -> int:
    what = sys.argv[1] if len(sys.argv) == 2 else ""
    if what == "ci":
        print(json.dumps(list(load())))
    elif what == "name":
        print(firmware_name())
    else:
        print("usage: python3 tools/boards.py ci|name", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
