#!/usr/bin/env python3
"""Put the web page into the firmware.

`npm run build` in web/ makes one file, web/dist/index.html, with its script and
styles inside it. This gzips it the same way every time and writes it into
src/web_page.h as a byte array, with an ETag made from the page, for WebUi.cpp
to send as it is. The clock keeps the gzipped page in flash and never unpacks it.

    npm --prefix web run build && python3 tools/web_page.py

--check writes nothing. It unpacks the bytes in the header and fails when they are
not the page as it builds now, so a change to the page cannot reach a firmware
without it. It compares the page, not the gzipped bytes, because another zlib
(CI runs on Linux) can pack the same page into other bytes.

Taken from the owner's tef668x project (MIT).
"""

import gzip
import hashlib
import io
import pathlib
import re
import sys
import zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
PAGE = ROOT / "web" / "dist" / "index.html"
HEADER = ROOT / "src" / "web_page.h"
# The most the gzipped page may weigh. A phone fetches it over the clock's Wi-Fi,
# and it takes flash on every board. A change that needs more raises this on purpose.
BUDGET = 64 * 1024
PER_LINE = 20


def page_etag(raw: bytes) -> str:
    return hashlib.sha256(raw).hexdigest()[:16]


def header_page(text: str) -> tuple[bytes, str] | None:
    """The unpacked page and the ETag in a header, or None when it cannot be read."""
    array = re.search(r"kWebPageGz\[\] PROGMEM = \{(.*?)\};", text, re.S)
    etag = re.search(r'kWebPageEtag\[\] = "\\"([0-9a-f]+)\\""', text)
    if not array or not etag:
        return None
    try:
        page = gzip.decompress(bytes(int(b, 16) for b in re.findall(r"0x([0-9a-f]{2})", array.group(1))))
    except (OSError, EOFError, zlib.error):
        return None
    return page, etag.group(1)


def header_text() -> tuple[str, int, int]:
    raw = PAGE.read_bytes()
    out = io.BytesIO()
    # No time and no name in the gzip header, so the same page gives the same bytes
    # on every machine.
    with gzip.GzipFile(fileobj=out, mode="wb", compresslevel=9, mtime=0, filename="") as gz:
        gz.write(raw)
    data = out.getvalue()
    etag = page_etag(raw)
    lines = []
    for start in range(0, len(data), PER_LINE):
        lines.append("  " + ", ".join(f"0x{b:02x}" for b in data[start : start + PER_LINE]) + ",")
    body = "\n".join(lines)
    text = f"""// Made by tools/web_page.py from web/dist/index.html. Do not change it by hand.
// The page is {len(raw)} bytes, {len(data)} gzipped.

#ifndef WEB_PAGE_H
#define WEB_PAGE_H

#include <Arduino.h>

// Quoted, as the ETag header carries it
static const char kWebPageEtag[] = "\\"{etag}\\"";

static const uint8_t kWebPageGz[] PROGMEM = {{
{body}
}};
static const size_t kWebPageGzLen = sizeof(kWebPageGz);

#endif  // WEB_PAGE_H
"""
    return text, len(raw), len(data)


def main() -> int:
    if not PAGE.exists():
        print(f"{PAGE} is not there. Run npm --prefix web run build first.")
        return 1
    text, raw, size = header_text()
    if size > BUDGET:
        print(f"The page gzips to {size} bytes, over its budget of {BUDGET}.")
        return 1
    name = HEADER.relative_to(ROOT)
    if "--check" in sys.argv[1:]:
        raw_page = PAGE.read_bytes()
        found = header_page(HEADER.read_text()) if HEADER.exists() else None
        if found != (raw_page, page_etag(raw_page)):
            print(f"{name} is not the page as it builds now. Run python3 tools/web_page.py and commit it.")
            return 1
        print(f"{name} matches the page: {raw} bytes, {size} gzipped.")
        return 0
    HEADER.write_text(text)
    print(f"Wrote {name}: {raw} bytes, {size} gzipped.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
