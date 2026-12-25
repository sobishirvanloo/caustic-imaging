import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


@unittest.skipUnless(sys.platform.startswith("linux"), "Linux bundle test")
class LinuxBundleTests(unittest.TestCase):
    def test_windows_packager_is_present_and_checks_dependencies(self):
        powershell = (ROOT / "desktop" / "package_windows.ps1").read_text()
        cmake = (ROOT / "desktop" / "package_windows_deps.cmake").read_text()
        self.assertIn("windeployqt", powershell)
        self.assertIn("Compress-Archive", powershell)
        self.assertIn("GET_RUNTIME_DEPENDENCIES", cmake)
        self.assertIn("UNRESOLVED_DEPENDENCIES_VAR", cmake)

    def test_bundle_contains_solver_qt_and_ceres_and_launches(self):
        gui = ROOT / "build-desktop" / "caustic_desktop"
        solver = ROOT / "build" / "caustic_design"
        if not gui.is_file() or not solver.is_file():
            self.skipTest("Build both executables first")
        with tempfile.TemporaryDirectory() as tmp:
            bundle = Path(tmp) / "CausticDesktop"
            result = subprocess.run(
                [sys.executable, str(ROOT / "desktop" / "package_linux.py"),
                 "--gui", str(gui), "--solver", str(solver), "--output", str(bundle)],
                capture_output=True, text=True, timeout=120,
            )
            self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
            self.assertTrue((bundle / "lib" / "libceres.so.2").is_file())
            self.assertTrue((bundle / "lib" / "libQt6Core.so.6").is_file())
            self.assertTrue((bundle / "plugins" / "platforms" / "libqxcb.so").is_file())
            self.assertTrue((bundle / "bin" / "samples" / "ring.png").is_file())
            self.assertTrue((bundle / "caustic_desktop").is_file())
            env = {"PATH": os.environ.get("PATH", "/usr/bin:/bin"),
                   "HOME": tmp, "QT_QPA_PLATFORM": "offscreen"}
            check = subprocess.run([str(bundle / "caustic_desktop"), "--help"],
                                   env=env, capture_output=True, text=True, timeout=20)
            self.assertEqual(check.returncode, 0, check.stdout + check.stderr)
            self.assertIn("Desktop application for caustic lens design", check.stdout)
            env["LD_LIBRARY_PATH"] = str(bundle / "lib")
            linked = subprocess.run(["ldd", str(bundle / "bin" / "caustic_design")],
                                    env=env, capture_output=True, text=True, timeout=20)
            self.assertEqual(linked.returncode, 0, linked.stdout + linked.stderr)
            self.assertNotIn("not found", linked.stdout)
            self.assertIn(str(bundle / "lib" / "libceres.so.2"), linked.stdout)
            solver_help = subprocess.run([str(bundle / "bin" / "caustic_design"), "-h"],
                                         env=env, capture_output=True, text=True, timeout=20)
            self.assertEqual(solver_help.returncode, 0, solver_help.stdout + solver_help.stderr)
            self.assertNotIn("error while loading shared libraries", solver_help.stderr)


if __name__ == "__main__":
    unittest.main()
