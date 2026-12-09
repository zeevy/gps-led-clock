"""Put limits on what the web servers read, before the clock's own code runs.

Both web servers read a whole plain or url encoded POST body into the heap before any
handler runs, sized by the Content-Length the client sends. A large one would use up
the heap before the PIN check could refuse it, and neither library has a hook to refuse
it first. This patches the library in the shared PlatformIO package, right before it
reads the body, to answer 413 and close the connection for a body over
WEB_MAX_POST_BODY_BYTES in include/core/web_limits.h.

The package is shared by every project on this machine that builds with the same
framework version, and the edits stay there after this project is gone. So every
inserted line sits behind a check: the clock's headers are included only where they
can be found, and the limits are on only when they were. Any other project builds the
stock library. This project sets WEB_REQUIRE_BODY_CAP in platformio.ini, so if its own
build ever stops finding the headers, the build fails rather than leaving the limits
out.

ESP32: Parsing.cpp of the WebServer library, in two parts.
- The body cap. Its text is exactly the same as in the owner's tef668x project (its
  marker names that project), because both projects build against the same shared
  package: whichever builds first patches it, and the other sees it is done. With other
  text, each build would swap the other's text back and forth. Each project's own
  core/web_limits.h sets its limit.
- For this clock only, inside #ifdef blocks that only this clock's core/web_limits.h
  switches on, so tef668x builds as before: every multipart body is refused (415), and a
  plain body must come within WEB_MAX_BODY_READ_MS. The firmware upload is a plain body
  that the clock reads in pieces itself (src/WebUi.cpp), so it is not touched.

ESP8266: Parsing-impl.h of the ESP8266WebServer library, for this clock only. That one is
a template header, so it is compiled into each file that includes ESP8266WebServer.h.
- The body cap.
- Reads with limits (include/core/web_read.h) for the request line, the headers, the
  plain body and each line and field of a form, a cap on the number of fields, and a
  time limit for the whole request. In another project the WEB_READ_ macros give the
  stock reads. The D1 mini firmware upload is a form.

Runs as a pre script, so the build compiles the patched file. A repeat build patches
nothing. A file patched by an older build of this script, with no checks around the
lines, gets them swapped for the current ones. If the library no longer has a line this
looks for, most likely because platformio.ini now pins a newer framework, the build
stops, because the only way to see that a limit is gone is to break it.
"""

import os
import sys

# ESP32: keep these exactly as in tef668x's tools/patch_webserver.py
ESP32_MARKER = "tef668x body cap"
ESP32_OLD_MARKERS = ("ticket 28",)  # older tef668x builds, whose text is not kept
ESP32_INCLUDE_TARGET = '#include "detail/mimetable.h"'
ESP32_INCLUDE_PATCH = (
    ESP32_INCLUDE_TARGET + '\n#if __has_include("core/web_limits.h")\n'
    '#include "core/web_limits.h"\n#endif'
)
ESP32_CAP_TARGET = "    } else if (!isForm) {\n"
ESP32_CAP_LINES = (
    "      if (webPostBodyTooLarge(_clientContentLength, WEB_MAX_POST_BODY_BYTES)) {"
    " // " + ESP32_MARKER + "\n"
    '        client.println(F("HTTP/1.1 413 Payload Too Large"));\n'
    '        client.println(F("Connection: close"));\n'
    "        client.println();\n"
    "        return false;\n"
    "      }\n"
)
ESP32_CAP_PATCH = (
    ESP32_CAP_TARGET
    + "#ifdef WEB_MAX_POST_BODY_BYTES\n"
    + ESP32_CAP_LINES
    + "#elif defined(WEB_REQUIRE_BODY_CAP)\n"
    + '#error "core/web_limits.h not found, POST bodies would not be capped"\n'
    + "#endif\n"
)
# The same two edits as written before they had a check around them
ESP32_UNGUARDED_INCLUDE = ESP32_INCLUDE_TARGET + '\n#include "core/web_limits.h"\n'
ESP32_UNGUARDED_CAP = ESP32_CAP_TARGET + ESP32_CAP_LINES

# ESP32, this clock only: does nothing unless core/web_limits.h defines the macros
ESP32_CLOCK_MARKER = "gps clock only"
ESP32_CLOCK_EDITS = [
    # (what is there, what it becomes, how many times it is there)
    (
        "      // it IS a form\n",
        "      // it IS a form\n"
        "#ifdef WEB_REFUSE_MULTIPART  // " + ESP32_CLOCK_MARKER + "\n"
        '      sendErrorResponse(client, "415 Unsupported Media Type");\n'
        "      return false;\n"
        "#endif\n",
        1,
    ),
    (
        "  while (dataLength < maxLength) {\n    int tries = timeout_ms;\n",
        "#ifdef WEB_MAX_BODY_READ_MS  // " + ESP32_CLOCK_MARKER + ": the whole body within this time\n"
        "  const unsigned long bodyStartMs = millis();\n"
        "#endif\n"
        "  while (dataLength < maxLength) {\n"
        "    int tries = timeout_ms;\n"
        "#ifdef WEB_MAX_BODY_READ_MS\n"
        "    unsigned long bodyMs = millis() - bodyStartMs;\n"
        "    if (bodyMs >= WEB_MAX_BODY_READ_MS) break;\n"
        "    if ((unsigned long)tries > WEB_MAX_BODY_READ_MS - bodyMs) tries = (int)(WEB_MAX_BODY_READ_MS - bodyMs);\n"
        "#endif\n",
        1,
    ),
]

# ESP8266, this clock only: the body cap and the reads with limits of core/web_read.h.
# The text also holds the markers of the older edits below, so the script of an older
# checkout of this project sees the file as patched and leaves it.
ESP8266_MARKER = "gps clock web limits"
ESP8266_INCLUDE_TARGET = '#include "ESP8266WebServer.h"'
ESP8266_EDITS = [
    (
        ESP8266_INCLUDE_TARGET,
        ESP8266_INCLUDE_TARGET + "\n"
        "// " + ESP8266_MARKER + ": on only where core/web_read.h is found\n"
        '#if __has_include("core/web_read.h")\n'
        '#include "core/web_read.h"  // gps clock line cap\n'
        "#define WEB_LIMITS_ON 1\n"
        "#define WEB_READ_LINE(client, end) webReadLine(client, end)\n"
        "#define WEB_READ_BODY(client, length, body) webReadBody(client, length, body)\n"
        "#define WEB_REQUEST_LATE() webRequestLate()\n"
        "#elif defined(WEB_REQUIRE_BODY_CAP)\n"
        '#error "core/web_read.h not found, the web server would read without limits"\n'
        "#else\n"
        "#define WEB_READ_LINE(client, end) (client).readStringUntil(end)\n"
        "#define WEB_READ_BODY(client, length, body) "
        "readBytesWithTimeout<ServerType>(client, length, body, HTTP_MAX_POST_WAIT)\n"
        "#define WEB_REQUEST_LATE() false\n"
        "#endif",
        1,
    ),
    (
        "::_parseRequest(ClientType& client) {\n",
        "::_parseRequest(ClientType& client) {\n#ifdef WEB_LIMITS_ON\n  webRequestBegin();\n#endif\n",
        1,
    ),
    ("client.readStringUntil('\\r')", "WEB_READ_LINE(client, '\\r')", 9),
    ("client.readStringUntil('\\n')", "WEB_READ_LINE(client, '\\n')", 9),
    # The body cap, before the core reads the body
    (
        "    String plainBuf;\n    if (   !isForm\n",
        "#ifdef WEB_LIMITS_ON\n"
        "    if (!isForm && webPostBodyTooLarge((long)contentLength, WEB_MAX_POST_BODY_BYTES)) {"
        " // gps clock body cap\n"
        '        client.print(F("HTTP/1.1 413 Payload Too Large\\r\\nConnection: close\\r\\n\\r\\n"));\n'
        "        return CLIENT_MUST_STOP;\n"
        "    }\n"
        "#endif\n"
        "    String plainBuf;\n    if (   !isForm\n",
        1,
    ),
    (
        "readBytesWithTimeout<ServerType>(client, contentLength, plainBuf, HTTP_MAX_POST_WAIT)",
        "WEB_READ_BODY(client, contentLength, plainBuf)",
        1,
    ),
    # A form: a field that never ends, or a stream of lines that are not fields, held
    # the loop for good when the client went quiet
    (
        "      bool argIsFile = false;\n\n",
        "      bool argIsFile = false;\n#ifdef WEB_LIMITS_ON\n      if (webRequestBroken) return false;\n#endif\n\n",
        1,
    ),
    (
        "              if (argValue.length() > 0) argValue += '\\n';\n",
        "#ifdef WEB_LIMITS_ON\n"
        "              if (webRequestBroken || argValue.length() + line.length() + 1 > WEB_MAX_FIELD_BYTES) {\n"
        '                webRequestFail(client, F("413 Payload Too Large"));\n'
        "                return false;\n"
        "              }\n"
        "#endif\n"
        "              if (argValue.length() > 0) argValue += '\\n';\n",
        1,
    ),
    (
        "            RequestArgument& arg = _postArgs[_postArgsLen++];\n            arg.key = argName;\n",
        "#ifdef WEB_LIMITS_ON\n"
        "            if (_postArgsLen >= (int)WEB_MAX_FORM_FIELDS) {\n"
        '              webRequestFail(client, F("413 Payload Too Large"));\n'
        "              return false;\n"
        "            }\n"
        "#endif\n"
        "            RequestArgument& arg = _postArgs[_postArgsLen++];\n            arg.key = argName;\n",
        1,
    ),
    # A url encoded body or a query string: the core makes one block for all fields
    (
        "  _currentArgCount = _parseArgumentsPrivate(data, nullArgHandler());\n",
        "  _currentArgCount = _parseArgumentsPrivate(data, nullArgHandler());\n"
        "#ifdef WEB_LIMITS_ON\n"
        "  if (_currentArgCount > (int)WEB_MAX_ARGS) {\n"
        "    _currentArgCount = 0;\n"
        "    _currentArgs = new RequestArgument[1];\n"
        '    webRequestFail(_currentClient, F("413 Payload Too Large"));\n'
        "    return;\n"
        "  }\n"
        "#endif\n",
        1,
    ),
    # A file in a form: the time limit, also while the bytes keep coming
    (
        "  int res = client.read();\n  if(res == -1){\n    while(!client.available() && client.connected())\n",
        "#ifdef WEB_LIMITS_ON\n"
        "  if (webRequestLate()) {\n"
        '    webRequestFail(client, F("408 Request Timeout"));\n'
        "    return -1;\n"
        "  }\n"
        "#endif\n"
        "  int res = client.read();\n  if(res == -1){\n"
        "    while(!client.available() && client.connected() && !WEB_REQUEST_LATE())\n",
        1,
    ),
    (
        "  return CLIENT_REQUEST_CAN_CONTINUE;\n",
        "#ifdef WEB_LIMITS_ON\n  if (webRequestBroken) return CLIENT_MUST_STOP;\n#endif\n"
        "  return CLIENT_REQUEST_CAN_CONTINUE;\n",
        1,
    ),
]

# The ESP8266 edits as older builds wrote them, with no checks around them, so a file
# with them can be put back to stock and patched again. Each part has its marker, in the
# order the parts were made.
OLD_ESP8266_INCLUDE = ESP8266_INCLUDE_TARGET + '\n#include "core/web_limits.h"'
OLD_ESP8266_PARTS = [
    (
        "gps clock body cap",
        [
            (ESP8266_INCLUDE_TARGET, OLD_ESP8266_INCLUDE, 1),
            (
                "    String plainBuf;\n    if (   !isForm\n",
                "    if (!isForm && webPostBodyTooLarge((long)contentLength, WEB_MAX_POST_BODY_BYTES)) {"
                " // gps clock body cap\n"
                '        client.print(F("HTTP/1.1 413 Payload Too Large\\r\\nConnection: close\\r\\n\\r\\n"));\n'
                "        return CLIENT_MUST_STOP;\n"
                "    }\n"
                "    String plainBuf;\n    if (   !isForm\n",
                1,
            ),
        ],
    ),
    (
        "gps clock line cap",
        [
            (OLD_ESP8266_INCLUDE, OLD_ESP8266_INCLUDE + '\n#include "core/web_read.h"  // gps clock line cap', 1),
            ("::_parseRequest(ClientType& client) {\n", "::_parseRequest(ClientType& client) {\n  webRequestBegin();\n", 1),
            ("client.readStringUntil('\\r')", "webReadLine(client, '\\r')", 9),
            ("client.readStringUntil('\\n')", "webReadLine(client, '\\n')", 9),
            (
                "readBytesWithTimeout<ServerType>(client, contentLength, plainBuf, HTTP_MAX_POST_WAIT)",
                "webReadBody(client, contentLength, plainBuf)",
                1,
            ),
            ("      bool argIsFile = false;\n\n", "      bool argIsFile = false;\n      if (webRequestBroken) return false;\n\n", 1),
            (
                "              if (argValue.length() > 0) argValue += '\\n';\n",
                "              if (webRequestBroken || argValue.length() + line.length() + 1 > WEB_MAX_FIELD_BYTES) {\n"
                '                webRequestFail(client, F("413 Payload Too Large"));\n'
                "                return false;\n"
                "              }\n"
                "              if (argValue.length() > 0) argValue += '\\n';\n",
                1,
            ),
            (
                "            RequestArgument& arg = _postArgs[_postArgsLen++];\n            arg.key = argName;\n",
                "            if (_postArgsLen >= (int)WEB_MAX_FORM_FIELDS) {\n"
                '              webRequestFail(client, F("413 Payload Too Large"));\n'
                "              return false;\n"
                "            }\n"
                "            RequestArgument& arg = _postArgs[_postArgsLen++];\n            arg.key = argName;\n",
                1,
            ),
            (
                "  _currentArgCount = _parseArgumentsPrivate(data, nullArgHandler());\n",
                "  _currentArgCount = _parseArgumentsPrivate(data, nullArgHandler());\n"
                "  if (_currentArgCount > (int)WEB_MAX_ARGS) {\n"
                "    _currentArgCount = 0;\n"
                "    _currentArgs = new RequestArgument[1];\n"
                '    webRequestFail(_currentClient, F("413 Payload Too Large"));\n'
                "    return;\n"
                "  }\n",
                1,
            ),
            (
                "  int res = client.read();\n  if(res == -1){\n    while(!client.available() && client.connected())\n",
                "  if (webRequestLate()) {\n"
                '    webRequestFail(client, F("408 Request Timeout"));\n'
                "    return -1;\n"
                "  }\n"
                "  int res = client.read();\n  if(res == -1){\n"
                "    while(!client.available() && client.connected() && !webRequestLate())\n",
                1,
            ),
            (
                "  return CLIENT_REQUEST_CAN_CONTINUE;\n",
                "  if (webRequestBroken) return CLIENT_MUST_STOP;\n  return CLIENT_REQUEST_CAN_CONTINUE;\n",
                1,
            ),
        ],
    ),
]

REINSTALL = (
    "it holds an older form of this patch that cannot be swapped by itself. Reinstall "
    "the framework package (delete it under ~/.platformio/packages and build again)"
)


def esp32_cap_text(text):
    """Parsing.cpp with the body cap in place, or None when it already is. The same
    steps as tef668x. Raises ValueError when the lines this looks for are not there."""
    if ESP32_CAP_PATCH in text and ESP32_INCLUDE_PATCH in text:
        return None
    if ESP32_UNGUARDED_CAP in text and ESP32_UNGUARDED_INCLUDE in text:
        text = text.replace(ESP32_UNGUARDED_INCLUDE, ESP32_INCLUDE_PATCH + "\n", 1)
        return text.replace(ESP32_UNGUARDED_CAP, ESP32_CAP_PATCH, 1)
    if ESP32_MARKER in text or any(m in text for m in ESP32_OLD_MARKERS):
        raise ValueError(REINSTALL)
    return edited(text, [(ESP32_INCLUDE_TARGET, ESP32_INCLUDE_PATCH, 1), (ESP32_CAP_TARGET, ESP32_CAP_PATCH, 1)])


def clock_text(text, marker, edits, old_parts=()):
    """The file's text with edits made, or None when they already are. The parts of
    old_parts that are there are undone first, the last one first."""
    if marker in text:
        return None
    for old_marker, old_edits in reversed(old_parts):
        if old_marker not in text:
            continue
        for target, replacement, count in reversed(old_edits):
            if text.count(replacement) != count:
                raise ValueError(REINSTALL)
            text = text.replace(replacement, target)
    return edited(text, edits)


def edited(text, edits):
    """Makes each edit, a (target, replacement, count). Raises ValueError when a target
    is not there count times."""
    for target, replacement, count in edits:
        if text.count(target) != count:
            raise ValueError(
                "it has a line this patches %d times, not %d. The web server library has "
                "changed. Update the targets in this script, so the limits stay" % (text.count(target), count)
            )
        text = text.replace(target, replacement)
    return text


def patch(path, steps):
    """Runs each (what, step), where step gives the new text or None, and saves the file."""
    with open(path, "r") as f:
        text = f.read()
    changed = False
    for what, step in steps:
        try:
            new_text = step(text)
        except ValueError as e:
            sys.exit("tools/patch_webserver.py: %s: %s." % (path, e))
        if new_text is not None:
            text = new_text
            changed = True
            print("tools/patch_webserver.py: %s in %s" % (what, path))
    if changed:
        with open(path, "w") as f:
            f.write(text)


def main(env):
    platform = env.PioPlatform()
    if env["PIOPLATFORM"] == "espressif32":
        path = os.path.join(platform.get_package_dir("framework-arduinoespressif32"),
                            "libraries", "WebServer", "src", "Parsing.cpp")
        patch(path, [
            ("POST bodies over WEB_MAX_POST_BODY_BYTES are refused", esp32_cap_text),
            ("multipart bodies are refused and a plain body has WEB_MAX_BODY_READ_MS",
             lambda text: clock_text(text, ESP32_CLOCK_MARKER, ESP32_CLOCK_EDITS)),
        ])
    elif env["PIOPLATFORM"] == "espressif8266":
        path = os.path.join(platform.get_package_dir("framework-arduinoespressif8266"),
                            "libraries", "ESP8266WebServer", "src", "Parsing-impl.h")
        patch(path, [
            ("POST bodies, lines, form fields and the request time have limits",
             lambda text: clock_text(text, ESP8266_MARKER, ESP8266_EDITS, OLD_ESP8266_PARTS)),
        ])


try:
    Import  # noqa: F821  given by PlatformIO
except NameError:
    pass  # loaded on its own, to check the steps on a copy of the files
else:
    Import("env")  # noqa: F821
    main(env)  # noqa: F821
