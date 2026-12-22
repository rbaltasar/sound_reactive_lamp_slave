"""PlatformIO script: writes the version from git into a header, only when it changes."""
import os
import subprocess

Import("env")  # noqa: F821 (defined by PlatformIO)

project = env.subst("$PROJECT_DIR")  # noqa: F821
folder = os.path.join(env.subst("$BUILD_DIR"), "generated")  # noqa: F821
path = os.path.join(folder, "fw_version.h")

try:
    version = subprocess.check_output(
        ["git", "describe", "--always", "--dirty", "--tags"], cwd=project, text=True
    ).strip()
except (OSError, subprocess.CalledProcessError):
    version = "unknown"

content = f'#define FW_VERSION "{version}"\n'
os.makedirs(folder, exist_ok=True)
if not os.path.exists(path) or open(path).read() != content:
    with open(path, "w") as header:
        header.write(content)

env.Append(CPPPATH=[folder])  # noqa: F821
print(f"Firmware version: {version}")
