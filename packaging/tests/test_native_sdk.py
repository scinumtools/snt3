"""Exercise SDK packaging with relative, Unicode and platform archive paths."""

import hashlib
import json
import os
import shutil
import subprocess
import tarfile
import tempfile
import unittest
from pathlib import Path

SCRIPT = Path(__file__).resolve().parents[1] / "native-sdk/package.sh"
SETTINGS = SCRIPT.parents[2] / "settings.env"
VERSION = next(line.split("=", 1)[1] for line in SETTINGS.read_text(encoding="utf-8").splitlines()
               if line.startswith("CODE_VERSION="))
LIBRARIES = ("snt-c", "snt-api", "snt-dip", "snt-dip-hdf5", "snt-mat", "snt-puq", "snt-val",
             "snt-exs", "snt-core")
HEADERS = ("dip.h", "puq.h", "mat.h", "pattern.h", "edit_session.h")
TARGETS = {
    "x86_64-unknown-linux-gnu": "stdc++",
    "aarch64-apple-darwin": "libc++",
    "x86_64-pc-windows-msvc": "msvc",
    "x86_64-pc-windows-gnu": "stdc++",
}


class NativeSdkTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        candidate = os.environ.get("SNT_TEST_BASH")
        if not candidate:
            candidate = (str(Path(os.environ.get("ProgramFiles", "C:/Program Files")) / "Git/bin/bash.exe")
                         if os.name == "nt" else shutil.which("bash"))
        if not candidate:
            raise RuntimeError("SDK packaging tests require Bash")
        probe = subprocess.run([candidate, "--noprofile", "--norc", "-c", "printf sdk-bash-ready"],
                               capture_output=True, timeout=10, check=True)
        if probe.stdout != b"sdk-bash-ready":
            raise RuntimeError("SDK packaging tests require a functioning Bash, not the WSL launcher")
        cls.bash = candidate

    def setUp(self):
        work = tempfile.TemporaryDirectory(prefix="snt sdk ")
        self.addCleanup(work.cleanup)
        self.root = Path(work.name)

    def fixture(self, target, root):
        prefix = root / "installed SDK μ"
        for directory in ("include/snt/c", "lib/cmake/snt"):
            (prefix / directory).mkdir(parents=True, exist_ok=True)
        for header in HEADERS:
            (prefix / "include/snt/c" / header).write_text("/* SDK μ */\n", encoding="utf-8")
        (prefix / "lib/cmake/snt/snt-config.cmake").write_text("# SDK fixture\n", encoding="utf-8")
        ending = "\r\n" if "windows" in target else "\n"
        (prefix / "lib/cmake/snt/snt-cxx-runtime.txt").write_bytes((TARGETS[target] + ending).encode("utf-8"))
        for name in LIBRARIES:
            filename = name + ".lib" if target.endswith("windows-msvc") else "lib" + name + ".a"
            (prefix / "lib" / filename).write_bytes(b"static library fixture")
        license_file = root / "LICENSE μ"
        license_file.write_bytes(b"SDK license\n")
        return prefix, license_file

    def package(self, target, root, output, prefix, license_file, release_tag=None, settings_file=None):
        arguments = [prefix.as_posix()]
        if release_tag is not None:
            arguments.append(release_tag)
        arguments.extend([target, "fixture", "system", output.as_posix(), license_file.as_posix()])
        environment = os.environ.copy()
        environment.pop("SNT3_SETTINGS_FILE", None)
        if settings_file is not None:
            environment["SNT3_SETTINGS_FILE"] = str(settings_file)
        return subprocess.run(
            [self.bash, SCRIPT.as_posix(), *arguments],
            cwd=root, env=environment, capture_output=True, text=True, encoding="utf-8", check=False,
        )

    def test_archives_and_checksums_for_all_targets(self):
        # Windows absolute paths contain a drive colon. Also exercise colons
        # on Unix, where GNU tar can otherwise interpret them as remote hosts.
        outputs = (Path("relative output μ"), self.root / "absolute output μ")
        if os.name != "nt":
            outputs += (self.root / "drive: output μ",)
        for index, (target, runtime) in enumerate(TARGETS.items()):
            for output_index, output in enumerate(outputs):
                with self.subTest(target=target, output=str(output)):
                    root = self.root / f"case-{index}-{output_index}"
                    prefix, license_file = self.fixture(target, root)
                    output = output / f"target-{index}"
                    result = self.package(target, root, output, prefix, license_file)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    directory = output if output.is_absolute() else root / output
                    stem = f"snt3-sdk-v{VERSION}-{target}"
                    archive = directory / (stem + ".tar.gz")
                    digest = archive.with_suffix(".gz.sha256").read_text(encoding="utf-8").split()[0]
                    self.assertEqual(digest, hashlib.sha256(archive.read_bytes()).hexdigest())
                    with tarfile.open(archive) as package:
                        manifest = json.load(package.extractfile(stem + "/SDK_MANIFEST.json"))
                        self.assertEqual(manifest["version"], VERSION)
                        self.assertEqual(manifest["release"], f"v{VERSION}")
                        self.assertEqual(manifest["target"], target)
                        self.assertEqual(manifest["cxx_runtime"], runtime)
                        self.assertEqual(len(manifest["libraries"]), len(LIBRARIES))
                        self.assertEqual(package.extractfile(stem + "/LICENSE").read(), b"SDK license\n")
                        for header in HEADERS:
                            self.assertIn(stem + "/include/snt/c/" + header, package.getnames())
                    self.assertFalse((directory / "stage").exists())

    def test_source_settings_override_workflow_helper_version_and_accept_crlf(self):
        target = "x86_64-unknown-linux-gnu"
        prefix, license_file = self.fixture(target, self.root)
        settings = self.root / "source settings μ.env"
        settings.write_bytes(b"CODE_VERSION=1.2.3\r\n")
        result = self.package(target, self.root, Path("dist"), prefix, license_file,
                              release_tag="v1.2.3", settings_file=settings)
        self.assertEqual(result.returncode, 0, result.stderr)
        archive = self.root / f"dist/snt3-sdk-v1.2.3-{target}.tar.gz"
        self.assertTrue(archive.is_file())
        with tarfile.open(archive) as package:
            manifest = json.load(package.extractfile(f"snt3-sdk-v1.2.3-{target}/SDK_MANIFEST.json"))
        self.assertEqual(manifest["version"], "1.2.3")

    def test_release_tag_must_match_source_settings(self):
        target = "x86_64-unknown-linux-gnu"
        prefix, license_file = self.fixture(target, self.root)
        result = self.package(target, self.root, Path("dist"), prefix, license_file,
                              release_tag="v0.0.0-mismatch")
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("does not match settings.env", result.stderr)
        self.assertFalse((self.root / "dist").exists())

    def test_rejects_incomplete_install_prefix(self):
        target = "x86_64-unknown-linux-gnu"
        for header in HEADERS:
            with self.subTest(header=header):
                root = self.root / header
                prefix, license_file = self.fixture(target, root)
                (prefix / "include/snt/c" / header).unlink()
                result = self.package(target, root, Path("dist"), prefix, license_file)
                self.assertNotEqual(result.returncode, 0)
                self.assertIn("SDK archive is missing include/snt/c/" + header, result.stderr)


if __name__ == "__main__":
    unittest.main()
