"""Shared fixtures for executable-level CLI tests."""

import os
import json
import subprocess
import shutil
from pathlib import Path

import pytest


@pytest.fixture(scope="session")
def snt_executable():
    return Path(os.environ["SNT_EXECUTABLE"]).resolve()


@pytest.fixture(scope="session")
def bash_executable():
    """Use a functioning Bash; Windows' PATH may contain an unconfigured WSL launcher."""
    candidates = []
    override = os.environ.get("SNT_TEST_BASH")
    if override:
        candidates.append(shutil.which(override) or override)
    elif os.name == "nt":
        git = shutil.which("git")
        if git:
            for root in Path(git).resolve().parents:
                candidates.extend([root / "bin/bash.exe", root / "usr/bin/bash.exe"])
        for variable in ("ProgramFiles", "ProgramFiles(x86)"):
            if os.environ.get(variable):
                candidates.append(Path(os.environ[variable]) / "Git/bin/bash.exe")
    if not override and shutil.which("bash"):
        candidates.append(shutil.which("bash"))
    failures = []
    for candidate in dict.fromkeys(str(path) for path in candidates):
        if not Path(candidate).is_file():
            continue
        try:
            result = subprocess.run(
                [candidate, "--noprofile", "--norc", "-c", "printf snt-bash-ready"],
                capture_output=True, timeout=10,
            )
        except (OSError, subprocess.TimeoutExpired) as error:
            failures.append(f"{candidate}: {error}")
            continue
        if result.returncode == 0 and result.stdout == b"snt-bash-ready":
            return candidate
        failures.append(f"{candidate}: probe exited {result.returncode}")
    if override or os.name == "nt":
        pytest.fail("A functioning Git Bash is required. " + "; ".join(failures))
    pytest.skip("Bash is unavailable")


@pytest.fixture
def cli(snt_executable):
    def run(*args, cwd=None):
        return subprocess.run(
            [str(snt_executable), *(str(arg) for arg in args)],
            cwd=cwd,
            capture_output=True,
        )

    return run


def checked(result, status=0):
    assert result.returncode == status, (
        f"exit {result.returncode}, expected {status}\n"
        f"stdout: {result.stdout.decode(errors='replace')}\n"
        f"stderr: {result.stderr.decode(errors='replace')}"
    )
    return normalize_newlines(result.stdout.decode(errors="replace"))


def normalize_newlines(text):
    return text.replace(b"\r\n", b"\n") if isinstance(text, bytes) else text.replace("\r\n", "\n")


def normalize_path(path):
    return str(path).replace("\\", "/")


def fixture_path(path):
    """Escape a native path for substitution inside a JSON test fixture."""
    return json.dumps(str(path))[1:-1]


@pytest.fixture(scope="session")
def source_root():
    return Path(__file__).resolve().parents[3]
