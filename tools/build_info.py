"""Give the firmware its name, its version and its board name.

FIRMWARE_NAME: `name` in the [platformio] section of platformio.ini. Improv and Home
Assistant send it, and the install page and the release files use the same name.

FIRMWARE_VERSION: the release tag when CI builds a tag, else what `git describe --tags
--always` says (the last tag and the commits since it, or the commit), else "dev" where
git is missing, as in the Docker build. It changes with each commit, so only
src/Firmware.cpp gets it, and the rest of the firmware reads fwVersion(). Given to every
file, each commit would build the whole framework again.
FIRMWARE_BOARD: the PlatformIO env name, for example esp32dev or d1_mini.
"""

import os
import subprocess

Import("env")  # noqa: F821  given by PlatformIO


def version():
    if os.environ.get("GITHUB_REF_TYPE") == "tag" and os.environ.get("GITHUB_REF_NAME"):
        return os.environ["GITHUB_REF_NAME"]
    try:
        text = subprocess.run(
            ["git", "describe", "--tags", "--always"],
            cwd=env.subst("$PROJECT_DIR"),  # noqa: F821
            capture_output=True,
            text=True,
            timeout=10,
        ).stdout.strip()
    except (OSError, subprocess.SubprocessError):
        text = ""
    return text or "dev"


env.Append(  # noqa: F821
    CPPDEFINES=[
        ("FIRMWARE_NAME", env.StringifyMacro(env.GetProjectConfig().get("platformio", "name"))),  # noqa: F821
        ("FIRMWARE_BOARD", env.StringifyMacro(env["PIOENV"])),  # noqa: F821
    ]
)

VERSION_DEFINE = ("FIRMWARE_VERSION", env.StringifyMacro(version()))  # noqa: F821


def with_version(build_env, node):
    return build_env.Object(node, CPPDEFINES=list(build_env["CPPDEFINES"]) + [VERSION_DEFINE])


env.AddBuildMiddleware(with_version, "*src/Firmware.cpp")  # noqa: F821
