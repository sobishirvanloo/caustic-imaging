#!/usr/bin/env python3
"""Build a self-contained Linux runtime folder from both locally built executables.

Run on the same or oldest supported Linux distribution as the clients. This
packages application libraries, not glibc or the host graphics driver stack.
"""

import argparse
import hashlib
import os
import platform
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CORE_SYSTEM_LIBS = (
    "libc.so", "libm.so", "libpthread.so", "libdl.so", "librt.so",
    "libresolv.so", "libutil.so", "libnss_", "ld-linux", "libGL.so",
    "libGLX.so", "libEGL.so", "libOpenGL.so", "libGLdispatch.so",
    "libdrm.so", "libgbm.so",
)


def dependencies(binary: Path) -> dict[str, Path]:
    result = subprocess.run(["ldd", str(binary)], capture_output=True, text=True, check=True)
    found = {}
    for line in result.stdout.splitlines():
        match = re.match(r"\s*(\S+)\s+=>\s+(\S+)", line)
        if not match:
            continue
        name, location = match.groups()
        if location == "not":
            raise RuntimeError(f"Missing dependency for {binary}: {name}")
        if not location.startswith("/"):
            raise RuntimeError(f"Unresolved dependency for {binary}: {line}")
        found[name] = Path(location)
    return found


def plugin_directory() -> Path:
    result = subprocess.run(["qmake6", "-query", "QT_INSTALL_PLUGINS"],
                            capture_output=True, text=True, check=True)
    directory = Path(result.stdout.strip())
    if not directory.is_dir():
        raise RuntimeError(f"Qt plugin directory not found: {directory}")
    return directory


def make_bundle(gui: Path, solver: Path, output: Path) -> None:
    if sys.platform != "linux":
        raise RuntimeError("Linux bundle must be built on Linux")
    if output.exists():
        raise RuntimeError(f"Output already exists (will not overwrite): {output}")
    for path in (gui, solver):
        if not path.is_file() or not os.access(path, os.X_OK):
            raise RuntimeError(f"Executable not found or not executable: {path}")
    plugins = plugin_directory()
    platform_plugin = plugins / "platforms" / "libqxcb.so"
    if not platform_plugin.is_file():
        raise RuntimeError(f"Qt XCB plugin not found: {platform_plugin}")
    chosen = [platform_plugin]
    offscreen = plugins / "platforms" / "libqoffscreen.so"
    if offscreen.is_file():
        chosen.append(offscreen)
    chosen.extend(sorted((plugins / "imageformats").glob("*.so")))
    needed = {}
    for binary in (gui, solver, *chosen):
        needed.update(dependencies(binary))
    # Avoid bundling glibc and vendor-specific OpenGL drivers. The oldest
    # supported distro still determines the minimum glibc version.
    bundled = {name: path for name, path in needed.items()
               if not name.startswith(CORE_SYSTEM_LIBS)}
    if not any(name.startswith("libceres.so") for name in bundled):
        raise RuntimeError("Solver is not dynamically linked to Ceres; check the build")
    output.mkdir(parents=True)
    try:
        for folder in ("bin", "lib", "licenses"):
            (output / folder).mkdir()
        (output / "bin" / "samples").mkdir()
        for source in (gui, solver):
            destination = output / "bin" / source.name
            shutil.copy2(source, destination)
        for source in chosen:
            destination = output / "plugins" / source.parent.name / source.name
            destination.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source, destination)
        for name, source in sorted(bundled.items()):
            if not source.is_file():
                raise RuntimeError(f"Dependency disappeared: {source}")
            shutil.copy2(source, output / "lib" / name)
        for name in ("ring.png", "einstein.png"):
            shutil.copy2(ROOT / "data" / name, output / "bin" / "samples" / name)
        for license_name in ("LICENSE.MPL2.md", "LICENSE.GPL3.md"):
            shutil.copy2(ROOT / license_name, output / "licenses" / license_name)
        (output / "bin" / "qt.conf").write_text("[Paths]\nPrefix = ..\nPlugins = plugins\n")
        launcher = output / "caustic_desktop"
        launcher.write_text(
            '#!/bin/sh\nset -eu\n'
            'HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)\n'
            'export LD_LIBRARY_PATH="$HERE/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"\n'
            'export QT_PLUGIN_PATH="$HERE/plugins"\n'
            'export QT_QPA_PLATFORM_PLUGIN_PATH="$HERE/plugins/platforms"\n'
            'exec "$HERE/bin/caustic_desktop" "$@"\n')
        launcher.chmod(0o755)
        manifest = [f"Linux architecture: {platform.machine()}",
                    "Bundle built from local binaries; glibc and graphics drivers remain system-provided.",
                    "", "Bundled libraries (SONAME | SHA256 | source):"]
        for name, source in sorted(bundled.items()):
            digest = hashlib.sha256((output / "lib" / name).read_bytes()).hexdigest()
            manifest.append(f"{name} | {digest} | {source}")
        (output / "licenses" / "bundle-manifest.txt").write_text("\n".join(manifest) + "\n")
    except BaseException:
        shutil.rmtree(output)
        raise


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--gui", type=Path, default=ROOT / "build-desktop" / "caustic_desktop")
    parser.add_argument("--solver", type=Path, default=ROOT / "build" / "caustic_design")
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    try:
        make_bundle(args.gui.resolve(), args.solver.resolve(), args.output.resolve())
    except (OSError, subprocess.CalledProcessError, RuntimeError) as exc:
        print(f"Bundle failed: {exc}", file=sys.stderr)
        return 1
    print(f"Bundle ready: {args.output.resolve()}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
