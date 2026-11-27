# PlatformIO pre-build script (see extra_scripts in platformio.ini).
#
# All targets share one managed_components/ folder. When you build another chip,
# the ESP-IDF component manager removes components that chip doesn't use
# (e.g. the lan867x Ethernet driver exists only for the classic ESP32). The next
# incremental build of the first chip then fails with
#   "Source `managed_components/<component>/...' not found".
#
# Before each build, check that every component in this chip's
# dependencies.lock.<chip> is present. If any is missing, delete the CMake cache
# so the build reconfigures and the component manager restores it. Compiled
# objects are kept, so this costs a reconfigure, not a full rebuild.

Import("env")  # noqa: F821  (provided by PlatformIO/SCons)

import re
from pathlib import Path

project_dir = Path(env.subst("$PROJECT_DIR"))      # noqa: F821
build_dir = Path(env.subst("$BUILD_DIR"))          # noqa: F821
mcu = env.BoardConfig().get("build.mcu", "")       # noqa: F821

lock_file = project_dir / f"dependencies.lock.{mcu}"
cmake_cache = build_dir / "CMakeCache.txt"

if lock_file.is_file() and cmake_cache.is_file():
    # Top-level lock entries look like "  espressif/esp_matter:".
    components = re.findall(r"^  ([\w.-]+)/([\w.-]+):\s*$", lock_file.read_text(), re.M)
    managed = project_dir / "managed_components"
    missing = [f"{ns}__{name}" for ns, name in components
               if not (managed / f"{ns}__{name}").is_dir()]
    if missing:
        shown = ", ".join(missing[:3]) + (" ..." if len(missing) > 3 else "")
        print(f"[ensure_managed_components] {mcu}: missing {shown}; forcing CMake reconfigure")
        cmake_cache.unlink()
