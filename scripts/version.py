"""Compile the firmware version in: FIRMWARE_VERSION if set, otherwise "dev"."""
import os

Import("env")  # noqa: F821 (provided by PlatformIO)

version = os.environ.get("FIRMWARE_VERSION", "dev").removeprefix("v")
env.Append(CPPDEFINES=[("FIRMWARE_VERSION", env.StringifyMacro(version))])  # noqa: F821
