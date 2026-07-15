# PlatformIO post-build script.
#
# Reads the firmware version from src/Configuration.h (the same `fversion` value
# shown on the device-info page) and writes a copy of the compiled firmware.bin
# named with that version, e.g. Windsensor_V1.21.bin, into the build directory
# (.pio/build/d1_mini/). Upload that versioned file over the air so the filename
# always matches the version reported by the device. firmware.bin is left in
# place as well.
#
# Set the version in ONE place: the `fversion` field in src/Configuration.h.

Import("env")
import os
import re
import shutil


def firmware_version():
    """Extract the Vx.x string from `char fversion[..] = "Vx.x";` in Configuration.h."""
    cfg = os.path.join(env.subst("$PROJECT_DIR"), "src", "Configuration.h")
    try:
        with open(cfg, "r", encoding="utf-8", errors="ignore") as f:
            text = f.read()
        m = re.search(r'char\s+fversion\s*\[\s*\d+\s*\]\s*=\s*"([^"]+)"', text)
        if m:
            return m.group(1).strip()
    except Exception as exc:
        print("version_rename: could not read Configuration.h:", exc)
    return None


def make_versioned_bin(source, target, env):
    try:
        version = firmware_version()
        if not version:
            print("version_rename: firmware version not found in Configuration.h - skipping")
            return
        build_dir = env.subst("$BUILD_DIR")
        src = os.path.join(build_dir, "firmware.bin")
        if not os.path.exists(src):
            print("version_rename: firmware.bin not found at", src)
            return
        # Keep the version readable in the filename (dots allowed): Windsensor_V1.21.bin
        dst = os.path.join(build_dir, "Windsensor_%s.bin" % version)
        shutil.copyfile(src, dst)
        print("version_rename: wrote %s" % dst)
    except Exception as exc:
        print("version_rename: error:", exc)


# Run after the .bin image is produced.
env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", make_versioned_bin)
