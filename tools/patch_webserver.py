"""Refuse a POST body that is too large before the web server reads it.

Both web servers read a whole plain or url encoded POST body into the heap before any
handler runs, sized by the Content-Length the client sends. A large one would use up
the heap before the PIN check could refuse it, and neither library has a hook to refuse
it first. This patches the library in the shared PlatformIO package, right before it
reads the body, to answer 413 and close the connection for a body over
WEB_MAX_POST_BODY_BYTES in include/core/web_limits.h. Multipart uploads never reach
that read, so the firmware upload is not touched.

ESP32: Parsing.cpp of the WebServer library. The inserted text is the same as in the
owner's tef668x project (its marker names that project), because both projects build
against the same shared package: whichever builds first patches it, and the other sees
the marker and leaves it. Each project's own core/web_limits.h sets its limit.

ESP8266: Parsing-impl.h of the ESP8266WebServer library. That one is a template header,
so it is compiled into each file that includes ESP8266WebServer.h.

Runs as a pre script, so the build compiles the patched file. A repeat build sees the
marker and patches nothing. If the library no longer has the line this looks for, most
likely because platformio.ini now pins a newer framework, the build stops, because the
only way to see that a large body is no longer refused is to send one.
"""

import os
import sys

Import("env")  # noqa: F821  given by PlatformIO

# ESP32: keep these exactly as in tef668x's tools/patch_webserver.py
ESP32_MARKER = "tef668x body cap"
ESP32_OLD_MARKERS = ("ticket 28",)
ESP32_INCLUDE_TARGET = '#include "detail/mimetable.h"'
ESP32_INCLUDE_PATCH = ESP32_INCLUDE_TARGET + '\n#include "core/web_limits.h"'
ESP32_CAP_TARGET = "    } else if (!isForm) {\n"
ESP32_CAP_PATCH = (
    ESP32_CAP_TARGET
    + "      if (webPostBodyTooLarge(_clientContentLength, WEB_MAX_POST_BODY_BYTES)) {"
    " // " + ESP32_MARKER + "\n"
    '        client.println(F("HTTP/1.1 413 Payload Too Large"));\n'
    '        client.println(F("Connection: close"));\n'
    "        client.println();\n"
    "        return false;\n"
    "      }\n"
)

ESP8266_MARKER = "gps clock body cap"
ESP8266_INCLUDE_TARGET = '#include "ESP8266WebServer.h"'
ESP8266_INCLUDE_PATCH = ESP8266_INCLUDE_TARGET + '\n#include "core/web_limits.h"'
ESP8266_CAP_TARGET = "    String plainBuf;\n    if (   !isForm\n"
ESP8266_CAP_PATCH = (
    "    if (!isForm && webPostBodyTooLarge((long)contentLength, WEB_MAX_POST_BODY_BYTES)) {"
    " // " + ESP8266_MARKER + "\n"
    '        client.print(F("HTTP/1.1 413 Payload Too Large\\r\\nConnection: close\\r\\n\\r\\n"));\n'
    "        return CLIENT_MUST_STOP;\n"
    "    }\n"
    + ESP8266_CAP_TARGET
)


def patch(path, markers, edits):
    with open(path, "r") as f:
        text = f.read()
    if any(m in text for m in markers):
        return
    for target, _ in edits:
        if target not in text:
            sys.exit(
                "tools/patch_webserver.py: the line it patches is not in %s. The web server "
                "library has changed. Update the targets in this script, so large POST "
                "bodies stay refused." % path
            )
    for target, replacement in edits:
        text = text.replace(target, replacement, 1)
    with open(path, "w") as f:
        f.write(text)
    print("tools/patch_webserver.py: POST bodies over WEB_MAX_POST_BODY_BYTES are refused in %s" % path)


platform = env.PioPlatform()  # noqa: F821
if env["PIOPLATFORM"] == "espressif32":  # noqa: F821
    patch(
        os.path.join(platform.get_package_dir("framework-arduinoespressif32"),
                     "libraries", "WebServer", "src", "Parsing.cpp"),
        (ESP32_MARKER,) + ESP32_OLD_MARKERS,
        [(ESP32_INCLUDE_TARGET, ESP32_INCLUDE_PATCH), (ESP32_CAP_TARGET, ESP32_CAP_PATCH)],
    )
elif env["PIOPLATFORM"] == "espressif8266":  # noqa: F821
    patch(
        os.path.join(platform.get_package_dir("framework-arduinoespressif8266"),
                     "libraries", "ESP8266WebServer", "src", "Parsing-impl.h"),
        (ESP8266_MARKER,),
        [(ESP8266_INCLUDE_TARGET, ESP8266_INCLUDE_PATCH), (ESP8266_CAP_TARGET, ESP8266_CAP_PATCH)],
    )
