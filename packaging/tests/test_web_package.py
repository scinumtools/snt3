"""Check web package metadata without requiring the Emscripten toolchain."""

import json
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path

SOURCE = Path(__file__).resolve().parents[2] / "bindings/web"


class WebPackageVersionTest(unittest.TestCase):
    def setUp(self):
        temporary = tempfile.TemporaryDirectory(prefix="snt web μ ")
        self.addCleanup(temporary.cleanup)
        self.root = Path(temporary.name)
        self.web = self.root / "bindings/web"
        self.web.mkdir(parents=True)
        self.package = self.root / "build/web-package/package.json"
        for name in ("package.cmake", "package.json"):
            shutil.copyfile(SOURCE / name, self.web / name)

    def generate(self):
        return subprocess.run(
            ["cmake", "-P", str(self.web / "package.cmake")],
            capture_output=True, text=True, encoding="utf-8", check=False,
        )

    def test_settings_version_is_generated_and_refreshed(self):
        for version in ("1.2.3", "4.5.6"):
            with self.subTest(version=version):
                (self.root / "settings.env").write_bytes(f"CODE_VERSION={version}\r\n".encode("utf-8"))
                result = self.generate()
                self.assertEqual(result.returncode, 0, result.stderr)
                package = json.loads(self.package.read_text(encoding="utf-8"))
                self.assertEqual(package["version"], version)
                self.assertEqual(package["name"], "@scinumtools/snt-web")
                self.assertEqual(list(package["exports"]["."]), ["types", "default"])
                self.assertIn("dist/dipl_web.wasm", package["files"])

    def test_missing_duplicate_and_invalid_versions_are_rejected(self):
        for source in ("", "CODE_VERSION=1.2.3\nCODE_VERSION=4.5.6\n", "CODE_VERSION=invalid\n"):
            with self.subTest(source=source):
                (self.root / "settings.env").write_text(source, encoding="utf-8")
                result = self.generate()
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("CODE_VERSION", result.stderr)
                self.assertFalse(self.package.exists())


if __name__ == "__main__":
    unittest.main()
