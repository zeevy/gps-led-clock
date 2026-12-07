"""Put limits on what the web servers read, before the clock's own code runs.

Both web servers read a whole plain or url encoded POST body into the heap before any
handler runs, sized by the Content-Length the client sends. A large one would use up
the heap before the PIN check could refuse it, and neither library has a hook to refuse
it first. This patches the library in the shared PlatformIO package, right before it
reads the body, to answer 413 and close the connection for a body over
WEB_MAX_POST_BODY_BYTES in include/core/web_limits.h.

ESP32: Parsing.cpp of the WebServer library, in two parts.
- The body cap. Its text is the same as in the owner's tef668x project (its marker names
  that project), because both projects build against the same shared package: whichever
  builds first patches it, and the other sees the marker and leaves it. Each project's
  own core/web_limits.h sets its limit.
- For this clock only, inside #ifdef blocks that only this clock's core/web_limits.h
  switches on, so tef668x builds as before: every multipart body is refused (415), and a
  plain body must come within WEB_MAX_BODY_READ_MS. The firmware upload is a plain body
  that the clock reads in pieces itself (src/WebUi.cpp), so it is not touched.

ESP8266: Parsing-impl.h of the ESP8266WebServer library, for this clock only. That one is
a template header, so it is compiled into each file that includes ESP8266WebServer.h.
- The body cap.
- Reads with limits (include/core/web_read.h) for the request line, the headers, the
  plain body and each line and field of a form, a cap on the number of fields, and a
  time limit for the whole request.
  The D1 mini firmware upload is a form.

Runs as a pre script, so the build compiles the patched file. Each part has its own
marker, so a repeat build patches nothing, and a package that has only the first part
gets the second. If the library no longer has a line this looks for, most likely because
platformio.ini now pins a newer framework, the build stops, because the only way to see
that a limit is gone is to break it.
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

# ESP32, this clock only: does nothing unless core/web_limits.h defines the macros
ESP32_CLOCK_MARKER = "gps clock only"
ESP32_FORM_TARGET = "      // it IS a form\n"
ESP32_FORM_PATCH = (
    ESP32_FORM_TARGET
    + "#ifdef WEB_REFUSE_MULTIPART  // " + ESP32_CLOCK_MARKER + "\n"
    '      sendErrorResponse(client, "415 Unsupported Media Type");\n'
    "      return false;\n"
    "#endif\n"
)
ESP32_BODY_TARGET = "  while (dataLength < maxLength) {\n    int tries = timeout_ms;\n"
ESP32_BODY_PATCH = (
    "#ifdef WEB_MAX_BODY_READ_MS  // " + ESP32_CLOCK_MARKER + ": the whole body within this time\n"
    "  const unsigned long bodyStartMs = millis();\n"
    "#endif\n"
    "  while (dataLength < maxLength) {\n"
    "    int tries = timeout_ms;\n"
    "#ifdef WEB_MAX_BODY_READ_MS\n"
    "    unsigned long bodyMs = millis() - bodyStartMs;\n"
    "    if (bodyMs >= WEB_MAX_BODY_READ_MS) break;\n"
    "    if ((unsigned long)tries > WEB_MAX_BODY_READ_MS - bodyMs) tries = (int)(WEB_MAX_BODY_READ_MS - bodyMs);\n"
    "#endif\n"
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

# ESP8266: the reads with limits of core/web_read.h
ESP8266_READ_MARKER = "gps clock line cap"
ESP8266_READ_EDITS = [
    # (what is there, what it becomes, how many times it is there)
    (ESP8266_INCLUDE_PATCH, ESP8266_INCLUDE_PATCH + '\n#include "core/web_read.h"  // ' + ESP8266_READ_MARKER, 1),
    (
        "::_parseRequest(ClientType& client) {\n",
        "::_parseRequest(ClientType& client) {\n  webRequestBegin();\n",
        1,
    ),
    ("client.readStringUntil('\\r')", "webReadLine(client, '\\r')", 9),
    ("client.readStringUntil('\\n')", "webReadLine(client, '\\n')", 9),
    (
        "readBytesWithTimeout<ServerType>(client, contentLength, plainBuf, HTTP_MAX_POST_WAIT)",
        "webReadBody(client, contentLength, plainBuf)",
        1,
    ),
    # A form: a field that never ends, or a stream of lines that are not fields, held
    # the loop for good when the client went quiet
    (
        "      bool argIsFile = false;\n\n",
        "      bool argIsFile = false;\n      if (webRequestBroken) return false;\n\n",
        1,
    ),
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
    # A url encoded body or a query string: the core makes one block for all fields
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
    # A file in a form: the time limit, also while the bytes keep coming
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
]


def patch(path, markers, edits, what):
    """Applies edits, a list of (target, replacement, count), unless a marker is there."""
    with open(path, "r") as f:
        text = f.read()
    if any(m in text for m in markers):
        return
    for target, _, count in edits:
        if text.count(target) != count:
            sys.exit(
                "tools/patch_webserver.py: %s has the line it patches %d times, not %d. The web "
                "server library has changed. Update the targets in this script, so %s."
                % (path, text.count(target), count, what)
            )
    for target, replacement, _ in edits:
        text = text.replace(target, replacement)
    with open(path, "w") as f:
        f.write(text)
    print("tools/patch_webserver.py: %s in %s" % (what, path))


platform = env.PioPlatform()  # noqa: F821
if env["PIOPLATFORM"] == "espressif32":  # noqa: F821
    path = os.path.join(platform.get_package_dir("framework-arduinoespressif32"),
                        "libraries", "WebServer", "src", "Parsing.cpp")
    patch(
        path,
        (ESP32_MARKER,) + ESP32_OLD_MARKERS,
        [(ESP32_INCLUDE_TARGET, ESP32_INCLUDE_PATCH, 1), (ESP32_CAP_TARGET, ESP32_CAP_PATCH, 1)],
        "POST bodies over WEB_MAX_POST_BODY_BYTES are refused",
    )
    patch(
        path,
        (ESP32_CLOCK_MARKER,),
        [(ESP32_FORM_TARGET, ESP32_FORM_PATCH, 1), (ESP32_BODY_TARGET, ESP32_BODY_PATCH, 1)],
        "multipart bodies are refused and a plain body has WEB_MAX_BODY_READ_MS",
    )
elif env["PIOPLATFORM"] == "espressif8266":  # noqa: F821
    path = os.path.join(platform.get_package_dir("framework-arduinoespressif8266"),
                        "libraries", "ESP8266WebServer", "src", "Parsing-impl.h")
    patch(
        path,
        (ESP8266_MARKER,),
        [(ESP8266_INCLUDE_TARGET, ESP8266_INCLUDE_PATCH, 1), (ESP8266_CAP_TARGET, ESP8266_CAP_PATCH, 1)],
        "POST bodies over WEB_MAX_POST_BODY_BYTES are refused",
    )
    patch(
        path,
        (ESP8266_READ_MARKER,),
        ESP8266_READ_EDITS,
        "lines, form fields and the request time have limits",
    )
