#!/usr/bin/env python3
"""Make the browser install page from the firmware files.

The page (site/index.html) uses ESP Web Tools. It reads manifest.json, finds the
chip on the USB port, picks the build for that chip and writes each part of the
build at its offset. Then it sets up the Wi-Fi over Improv Serial.

Each ESP32 board has two files: the app, and a factory image that is flashed at
0x0. The factory image holds:

    bootloader   0x1000 on the ESP32 and ESP32-S2, 0x0 on the others
    partitions   0x8000, the partition table
    nvs          0x9000 to 0xDFFF, the saved settings (Wi-Fi, PIN, alarms)
    boot_app0    0xE000, which app slot to start (otadata)
    app          0x10000

Writing the whole factory image would wipe the saved settings. So this script
cuts the bootloader, the partition table and boot_app0 out of the factory image
and leaves out the NVS. A clock that is installed again keeps its settings. A
new board starts with an empty NVS, which the firmware sets up. boot_app0 is
still written, so the board starts the new app in the first slot even after a
web update moved it to the second slot. Each part keeps its 0xFF padding, as in
the factory image. The partition table is checked first, because the cut is
right only for this layout.

The D1 mini (ESP8266) has one image, written at 0x0. Its settings are near the
end of the flash, past the image, so they stay too.

    python3 tools/install_site.py --release release --tag v2.1.0 --out _site
    python3 tools/install_site.py --build .pio/build --tag dev --out /tmp/site
    python3 tools/install_site.py --selftest

--release needs the files of every board. --build skips the boards that are not
built, for a test on this computer. --selftest runs the release mode on fake
images and checks the result.
"""

import argparse
import contextlib
import html
import io
import json
import pathlib
import struct
import sys
import tempfile

from boards import firmware_name, load as load_boards  # tools/boards.py

ROOT = pathlib.Path(__file__).resolve().parent.parent
TEMPLATE = ROOT / "site" / "index.html"
# The firmware reports the same name over Improv. ESP Web Tools compares the
# two to tell an update from a new install.
NAME = firmware_name()

# The boards this page installs, from boards.json (tools/boards.py says what
# each fact means).
INSTALL = {env: board["install"] for env, board in load_boards().items() if "install" in board}
# env: (chip family, serial type, bootloader offset). No bootloader offset means one image at 0x0.
BOARDS = {
    env: (i["chip"], i.get("serial"), int(i["bootloader"], 16) if "bootloader" in i else None)
    for env, i in INSTALL.items()
}
TABLE, NVS, OTADATA, APP = 0x8000, 0x9000, 0xE000, 0x10000
IMAGE_MAGIC = b"\xE9"
ENTRY_MAGIC = b"\xAA\x50"


class Refused(Exception):
    """A file that must not go on the page. The message says which and why."""


def check_layout(env: str, table: bytes) -> None:
    """Refuse a partition table where the cut would write over the NVS or miss the app."""
    nvs = otadata = app = None
    for i in range(0, len(table), 32):
        if table[i:i + 2] != ENTRY_MAGIC:
            break
        kind, subtype, offset, size = struct.unpack_from("<BBII", table, i + 2)
        if (kind, subtype) == (1, 2):
            nvs = nvs or (offset, size)
        elif (kind, subtype) == (1, 0):
            otadata = otadata or (offset, size)
        elif kind == 0:
            app = app or offset
    if not (nvs and NVS <= nvs[0] and sum(nvs) <= OTADATA and otadata == (OTADATA, APP - OTADATA) and app == APP):
        raise Refused(
            f"{env}: the partition table is not the layout this page cuts for. "
            "It needs nvs inside 0x9000 to 0xDFFF, otadata at 0xE000 and the first app at 0x10000."
        )


def cut(env: str, app: bytes, factory: bytes | None) -> list[tuple[str, int, bytes]]:
    """The parts to write for one board, as (name, offset, bytes) in offset order."""
    boot = BOARDS[env][2]
    if app[:1] != IMAGE_MAGIC:
        raise Refused(f"{env}: the app does not start with 0xE9, so it is not an ESP firmware image")
    if boot is None:
        return [("app", 0x0, app)]
    if factory[boot:boot + 1] != IMAGE_MAGIC:
        raise Refused(f"{env}: the factory image has no bootloader at {boot:#x}")
    if factory[TABLE:TABLE + 2] != ENTRY_MAGIC:
        raise Refused(f"{env}: the factory image has no partition table at 0x8000")
    if factory[APP:APP + len(app)] != app:
        raise Refused(f"{env}: the factory image does not hold this app at 0x10000. The two files are from different builds.")
    check_layout(env, factory[TABLE:NVS])
    return [
        ("bootloader", boot, factory[boot:TABLE]),
        ("partitions", TABLE, factory[TABLE:NVS]),
        ("boot_app0", OTADATA, factory[OTADATA:APP]),
        ("app", APP, app),
    ]


def load(paths_of, strict: bool) -> dict[str, tuple[bytes, bytes | None]]:
    """The app and the factory image of each board. strict: every board must be there."""
    boards, missing = {}, []
    for env, (_, _, boot) in BOARDS.items():
        app, factory = paths_of(env)
        absent = [p for p in ([app] if boot is None else [app, factory]) if not p.is_file()]
        if absent:
            missing += absent
            if not strict:
                print(f"skip {env}: no {absent[0]}")
            continue
        boards[env] = (app.read_bytes(), None if boot is None else factory.read_bytes())
    if strict and missing:
        names = ", ".join(p.name for p in missing)
        raise Refused(f"missing release files: {names}. The page needs the files of every board.")
    if not boards:
        raise Refused("no firmware found. Build at least one board first.")
    return boards


def write_site(boards: dict[str, tuple[bytes, bytes | None]], tag: str, out: pathlib.Path) -> dict:
    """Write the parts, manifest.json and index.html into out. Nothing is written until every board passes."""
    cuts = {env: cut(env, app, factory) for env, (app, factory) in boards.items()}
    builds = []
    for env, parts in cuts.items():
        chip, serial, _ = BOARDS[env]
        folder = out / "firmware" / env
        folder.mkdir(parents=True, exist_ok=True)
        for name, _, data in parts:
            (folder / f"{name}.bin").write_bytes(data)
        build = {"chipFamily": chip}
        if serial:
            build["serialType"] = serial
        build["parts"] = [{"path": f"firmware/{env}/{name}.bin", "offset": offset} for name, offset, _ in parts]
        builds.append(build)
        sizes = ", ".join(f"{name} {offset:#x} {len(data) / 1024:.0f} KB" for name, offset, data in parts)
        print(f"{env:<14} {chip:<9} {sizes}")
    manifest = {"name": NAME, "version": tag, "new_install_prompt_erase": True, "builds": builds}
    (out / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    page = TEMPLATE.read_text().replace("@VERSION@", html.escape(tag)).replace("@BOARDS@", board_rows())
    (out / "index.html").write_text(page)
    print(f"done: {len(builds)} builds of {tag} in {out}")
    return manifest


def board_rows() -> str:
    """The rows of the page's Boards table: the board, and its note or a dash."""
    rows = []
    for i in INSTALL.values():
        note = f"<td>{html.escape(i['note'])}</td>" if i["note"] else '<td class="none">-</td>'
        rows.append(f"<tr><td>{html.escape(i['name'])}</td>{note}</tr>")
    return "\n            ".join(rows)


def release_paths(folder: pathlib.Path, tag: str, env: str) -> tuple[pathlib.Path, pathlib.Path]:
    stem = f"{NAME}-{tag}-{env}"
    return folder / f"{stem}.bin", folder / f"{stem}.factory.bin"


def build_paths(folder: pathlib.Path, env: str) -> tuple[pathlib.Path, pathlib.Path]:
    return folder / env / "firmware.bin", folder / env / "firmware.factory.bin"


def expect(ok: bool, what: str) -> None:
    if not ok:
        raise AssertionError(what)


def fake_images(env: str) -> tuple[bytes, bytes | None]:
    """An app and a factory image laid out like a real build. The NVS is full of 0x5A, which must never be written."""
    app = IMAGE_MAGIC + bytes(range(256)) * 9 + env.encode()
    boot = BOARDS[env][2]
    if boot is None:
        return app, None
    factory = bytearray(b"\xFF" * (APP + len(app)))
    factory[boot:boot + 5] = IMAGE_MAGIC + b"boot"
    entries = [(1, 2, NVS, OTADATA - NVS, b"nvs"), (1, 0, OTADATA, APP - OTADATA, b"otadata"), (0, 0x10, APP, 0x1F0000, b"app0")]
    for i, (kind, subtype, offset, size, label) in enumerate(entries):
        factory[TABLE + 32 * i:TABLE + 32 * (i + 1)] = ENTRY_MAGIC + struct.pack("<BBII16sI", kind, subtype, offset, size, label, 0)
    factory[NVS:OTADATA] = b"\x5A" * (OTADATA - NVS)
    factory[OTADATA:OTADATA + 4] = b"ota0"
    factory[APP:] = app
    return app, bytes(factory)


def selftest() -> int:
    tag = "v9.9.9"
    try:
        with tempfile.TemporaryDirectory() as tmp:
            release, out = pathlib.Path(tmp, "release"), pathlib.Path(tmp, "site")
            release.mkdir()
            images = {env: fake_images(env) for env in BOARDS}
            for env, (app, factory) in images.items():
                app_path, factory_path = release_paths(release, tag, env)
                app_path.write_bytes(app)
                if factory:
                    factory_path.write_bytes(factory)

            def run() -> dict:
                with contextlib.redirect_stdout(io.StringIO()):
                    return write_site(load(lambda env: release_paths(release, tag, env), strict=True), tag, out)

            manifest = run()
            expect(manifest["name"] == NAME and manifest["version"] == tag, "wrong name or version in the manifest")
            expect(manifest["new_install_prompt_erase"] is True, "the manifest does not ask before an erase")
            expect([b["chipFamily"] for b in manifest["builds"]] == [b[0] for b in BOARDS.values()], "wrong chip families")
            for env, build in zip(BOARDS, manifest["builds"]):
                _, serial, boot = BOARDS[env]
                app, factory = images[env]
                expect(build.get("serialType") == serial, f"{env}: wrong serialType")
                offsets = [p["offset"] for p in build["parts"]]
                expect(offsets == ([0] if boot is None else [boot, TABLE, OTADATA, APP]), f"{env}: wrong offsets {offsets}")
                # Write the parts on a flash that held zeros. It must read as the
                # factory image, with the NVS still zeros.
                want = bytearray(app) if factory is None else bytearray(len(factory))
                if factory:
                    want[boot:NVS], want[OTADATA:] = factory[boot:NVS], factory[OTADATA:]
                flash = bytearray(len(want))
                for part in build["parts"]:
                    data = (out / part["path"]).read_bytes()
                    flash[part["offset"]:part["offset"] + len(data)] = data
                expect(flash == want, f"{env}: the parts do not give back the factory image outside the NVS")
            page = (out / "index.html").read_text()
            expect(tag in page and "@VERSION@" not in page, "the page does not show the version")
            expect("@BOARDS@" not in page and all(html.escape(i["name"]) in page for i in INSTALL.values()), "the page does not list every board")

            # Each broken file must be refused.
            refused = 0
            for env, name, offset in [("esp32c3", ".bin", 0), ("esp32dev", ".factory.bin", 0x1000), ("esp32c6", ".factory.bin", TABLE)]:
                path = release / f"{NAME}-{tag}-{env}{name}"
                good = path.read_bytes()
                path.write_bytes(good[:offset] + b"\x00" + good[offset + 1:])
                with contextlib.suppress(Refused):
                    run()
                    raise AssertionError(f"{env}: a bad byte at {offset:#x} in {path.name} was not refused")
                path.write_bytes(good)
                refused += 1
            release_paths(release, tag, "lolin_s2_mini")[1].unlink()
            with contextlib.suppress(Refused):
                run()
                raise AssertionError("a missing release file was not refused")
    except (AssertionError, Refused) as err:
        print(f"selftest FAILED: {err}")
        return 1
    print(f"selftest ok: {len(BOARDS)} boards cut and checked, {refused} bad images and a missing file refused")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Make the browser install page from the firmware files.")
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--release", type=pathlib.Path, metavar="DIR", help="folder with the release files; every board must be there")
    mode.add_argument("--build", type=pathlib.Path, metavar="DIR", help="the .pio/build folder; boards not built are skipped")
    mode.add_argument("--selftest", action="store_true", help="check this script on fake images")
    parser.add_argument("--tag", help="the release tag, shown on the page and in the manifest")
    parser.add_argument("--out", type=pathlib.Path, metavar="OUT", help="folder to write the page into")
    args = parser.parse_args()
    if args.selftest:
        return selftest()
    if not args.tag or not args.out:
        parser.error("--release and --build need --tag and --out")
    try:
        if args.release:
            boards = load(lambda env: release_paths(args.release, args.tag, env), strict=True)
        else:
            boards = load(lambda env: build_paths(args.build, env), strict=False)
        write_site(boards, args.tag, args.out)
    except Refused as err:
        print(f"error: {err}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
