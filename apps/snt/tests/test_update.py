"""Exercise the native updater and real installers without network or user installs."""

import io
import json
import os
import platform
import shlex
import subprocess
import sys
import tarfile
import zipfile
from pathlib import Path

import pytest


@pytest.fixture
def update(tmp_path):
    driver = Path(os.environ["SNT_UPDATE_DRIVER"]).resolve()
    current = subprocess.check_output([driver, "--version"], text=True).strip()
    prefix = tmp_path / "install \u6f22\u5b57 Δοκιμή café ' $ prefix"
    versions = prefix / ("versions" if os.name == "nt" else "opt/snt")
    executable = versions / f"v{current}" / ("snt.exe" if os.name == "nt" else "snt")
    executable.parent.mkdir(parents=True)
    executable.write_bytes(b"old release")
    (prefix / "bin").mkdir()
    launcher = prefix / "bin" / ("snt.cmd" if os.name == "nt" else "snt")
    if os.name == "nt":
        launcher.write_text(
            '@REM Managed by scinumtools3 install-cli.ps1\n@echo off\n'
            f'"%~dp0..\\versions\\v{current}\\snt.exe" %*\n', encoding="ascii"
        )
    else:
        launcher.symlink_to(executable)
    (tmp_path / "config.json").write_text(json.dumps({"executable": str(executable)}), encoding="utf-8")

    def release(tag="v999.0.0", **extra):
        (tmp_path / "release.json").write_text(json.dumps({"tag_name": tag, **extra}), encoding="utf-8")

    def run(*args):
        env = {**os.environ, "PATH": str(driver.parent) + os.pathsep + os.environ["PATH"]}
        return subprocess.run([driver, *args], cwd=tmp_path, env=env, capture_output=True, timeout=60)

    release()
    return run, release, prefix, executable, launcher, tmp_path, driver


def test_help_and_invalid_arguments(cli):
    assert b"snt update [--check]" in cli("update", "--help").stdout
    result = cli("update", "--unknown")
    assert result.returncode == 2 and b"Unknown update argument" in result.stderr


def test_check_reports_available_without_downloading_installer(update):
    run, _, prefix, _, _, work, _ = update
    result = run("--check")
    assert result.returncode == 0, result.stderr
    assert b"An update is available" in result.stdout
    assert len((work / "requests.txt").read_text(encoding="utf-8").splitlines()) == 1
    assert not (prefix / ".snt-update").exists()


def test_equal_or_older_release_does_not_install(update):
    run, release, _, executable, _, work, _ = update
    current = [int(part) for part in executable.parent.name[1:].split(".")]
    older = f"v{current[0]}.{current[1] - 1}.999" if current[1] else "v0.0.0"
    for tag in (executable.parent.name, older):
        release(tag)
        result = run()
        assert result.returncode == 0, result.stderr
        assert b"up to date" in result.stdout
    assert len((work / "requests.txt").read_text(encoding="utf-8").splitlines()) == 2


@pytest.mark.parametrize("metadata", [
    {"tag": "../../evil"}, {"tag": "v1.2.3;exit"}, {"tag": "v1.2.3-rc1"},
    {"tag": "v99999999999.0.0"}, {"prerelease": True}, {"draft": True},
])
def test_rejects_invalid_release(update, metadata):
    run, release, prefix, _, _, work, _ = update
    release(**metadata)
    assert run().returncode == 2
    assert not (prefix / ".snt-update").exists()
    assert len((work / "requests.txt").read_text(encoding="utf-8").splitlines()) == 1


def test_unmanaged_install_rejected_before_network_but_can_check(update):
    run, _, _, _, launcher, work, _ = update
    launcher.unlink()
    result = run()
    assert result.returncode == 2 and b"package manager" in result.stderr
    assert not (work / "requests.txt").exists()
    assert run("--check").returncode == 0


def test_does_not_replace_unrelated_launcher(update):
    run, _, _, _, launcher, _, _ = update
    launcher.unlink()
    launcher.write_text("unrelated", encoding="utf-8")
    assert run().returncode == 2
    assert launcher.read_text(encoding="utf-8") == "unrelated"


def test_download_failure_preserves_installation_and_cleans_stage(update):
    run, _, prefix, executable, launcher, _, _ = update
    before = launcher.read_bytes()
    result = run()
    assert result.returncode == 2 and b"download failed" in result.stderr
    assert executable.read_bytes() == b"old release"
    assert launcher.read_bytes() == before
    assert not (prefix / ".snt-update").exists()


def test_concurrent_update_does_not_remove_other_stage(update):
    run, _, prefix, _, _, work, _ = update
    stage = prefix / ".snt-update"
    stage.mkdir()
    marker = stage / "keep"
    marker.write_bytes(b"another updater")
    result = run()
    assert result.returncode == 2 and b"Another update" in result.stderr
    assert marker.read_bytes() == b"another updater"
    assert len((work / "requests.txt").read_text(encoding="utf-8").splitlines()) == 1


def test_failed_installer_preserves_active_release(update):
    run, _, prefix, _, launcher, work, _ = update
    if os.name == "nt":
        script = """param([string]$Version, [string]$Prefix)
[IO.File]::WriteAllLines((Join-Path $Prefix 'received.txt'), @($Version, $Prefix), [Text.Encoding]::UTF8)
exit 17
"""
    else:
        script = 'printf "%s\\n" "$2" "$4" > "$4/received.txt"\nexit 17\n'
    (work / "installer").write_text(script, encoding="utf-8")
    before = launcher.read_bytes()
    result = run()
    assert result.returncode == 2 and b"installer failed" in result.stderr
    assert launcher.read_bytes() == before
    assert not (prefix / ".snt-update").exists()
    received = (prefix / "received.txt").read_text(encoding="utf-8-sig").splitlines()
    assert received[0] == "v999.0.0"
    assert Path(received[1]).samefile(prefix)


def test_installs_with_latest_release_script_in_existing_unicode_prefix(update, source_root):
    run, _, prefix, executable, launcher, work, driver = update
    tag = "v999.0.0"
    if os.name == "nt":
        if os.environ.get("PROCESSOR_ARCHITECTURE") != "AMD64" or sys.maxsize <= 2**32:
            pytest.skip("Precompiled Windows releases require x64")
        suffix, system = "zip", "windows-x86_64"
    else:
        suffix = "tar.gz"
        system = {("Darwin", "arm64"): "macos-arm64", ("Linux", "x86_64"): "linux-x86_64"}.get(
            (platform.system(), platform.machine()))
        if system is None:
            pytest.skip("No precompiled CLI platform")
    archive = work / f"snt-{tag}-{system}.{suffix}"
    name = f"snt-{tag}-{system}/" + executable.name
    if os.name == "nt":
        with zipfile.ZipFile(archive, "w") as package:
            package.write(driver, name)
        script = (source_root / "packaging/installers/install-cli.ps1").read_text(encoding="utf-8")
        # The release's installer can change internally while retaining its arguments.
        escaped = str(archive).replace("'", "''")
        script = script.replace("$ErrorActionPreference = 'Stop'", f"$Archive = '{escaped}'\n$ErrorActionPreference = 'Stop'", 1)
        # Exercise installation without changing the test runner's user PATH.
        script = script.replace(
            "[Environment]::SetEnvironmentVariable('Path', $newPath, 'User')",
            "# User PATH changes are disabled in this offline fixture.",
        )
    else:
        with tarfile.open(archive, "w:gz") as package:
            data = b"#!/bin/sh\nprintf '999.0.0\\n'\n"
            member = tarfile.TarInfo(name)
            member.mode, member.size = 0o755, len(data)
            package.addfile(member, io.BytesIO(data))
        script = (source_root / "packaging/installers/install-cli.sh").read_text(encoding="utf-8")
        script = f"set -- \"$@\" --archive {shlex.quote(str(archive))}\n" + script
    (work / "installer").write_text(script, encoding="utf-8")
    result = run()
    assert result.returncode == 0, result.stdout + result.stderr
    assert b"Updated snt to v999.0.0" in result.stdout
    assert executable.read_bytes() == b"old release"
    target = executable.parent.parent / tag / executable.name
    assert target.is_file()
    if os.name == "nt":
        assert "v999.0.0" in launcher.read_text(encoding="ascii")
    else:
        assert launcher.resolve() == target.resolve()
    assert not (prefix / ".snt-update").exists()
    requests = (work / "requests.txt").read_text(encoding="utf-8").splitlines()
    assert requests[1] == f"https://raw.githubusercontent.com/scinumtools/snt3/{tag}/packaging/installers/install-cli." + (
        "ps1" if os.name == "nt" else "sh")
