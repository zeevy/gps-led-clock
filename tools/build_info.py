"""Give the firmware its version and its board name, for the web UI.

FIRMWARE_VERSION: the release tag when CI builds a tag, else what `git describe --tags
--always` says (the last tag and the commits since it, or the commit), else "dev" where
git is missing, as in the Docker build.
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
        ("FIRMWARE_VERSION", env.StringifyMacro(version())),  # noqa: F821
        ("FIRMWARE_BOARD", env.StringifyMacro(env["PIOENV"])),  # noqa: F821
    ]
)
