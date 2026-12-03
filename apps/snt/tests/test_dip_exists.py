"""Shell-friendly existence checks use path presence rather than value truthiness."""

import shutil
import subprocess

import pytest

from conftest import checked


MODEL = '''\
zero int = 0
disabled bool = false
empty str = ""
absent int = none
array int[2] = [1, 2]
distance float = 1 m
group
  value int = 7
empty_group
implied.child int = 3
items list
items[]
  value int = 9
mapping map
mapping[key]
  value int = 11
empty_list list
alias link = {?group}
'''


def assert_check(cli, inputs, path, status):
    result = cli("dip", "parse", *inputs, "--request", path, "--exists")
    checked(result, status)
    assert result.stdout == b""
    assert result.stderr == b""


def test_help_and_completion_include_exists(cli):
    for args in [("dip", "parse", "--help"), ("dip", "--help"),
                 ("completion", "bash"), ("completion", "zsh")]:
        assert "--exists" in checked(cli(*args))


def test_existing_and_missing_paths_in_live_input_and_snapshots(cli, tmp_path):
    source = tmp_path / "parameters μ with spaces.dipl"
    source.write_text(MODEL, encoding="utf-8")
    snapshot = tmp_path / "parameters μ with spaces.diph5"
    checked(cli("dip", "parse", "-i", "file", source, "--save", snapshot))
    for inputs in [("-i", "file", source), ("--load", snapshot)]:
        for path in ["zero", "disabled", "empty", "absent", "array", "distance",
                     "group", "group.value", "empty_group", "implied", "implied.child",
                     "items", "items[0]", "items[0].value", "mapping", "mapping[key]",
                     "mapping[key].value", "empty_list", "alias", "alias.value", "?absent"]:
            assert_check(cli, inputs, path, 0)
        for path in ["missing", "group.missing", "grou", "items[1]", "items[1].value",
                     "mapping[missing]", "mapping[missing].value", "array[0]", "alias.missing"]:
            assert_check(cli, inputs, path, 1)


def test_projects_overrides_and_named_sources(cli, tmp_path):
    source = tmp_path / "parameters.dipl"
    source.write_text("value int = 7\nempty_group\nonly.empty_group\n", encoding="utf-8")
    project = tmp_path / "DIPfile"
    project.write_text('code[]\n  file = "parameters.dipl"\n', encoding="utf-8")
    assert_check(cli, ("--project", project), "value", 0)
    assert_check(cli, ("--project", project), "missing", 1)
    assert_check(cli, ("--project", project, "-i", "override_string", "value = none"), "value", 0)
    inputs = ("-i", "source", "remote", source, "-i", "string", "alias link = {remote?value}")
    assert_check(cli, inputs, "remote?value", 0)
    assert_check(cli, inputs, "remote?empty_group", 0)
    assert_check(cli, inputs, "remote?only", 0)
    assert_check(cli, inputs, "remote?missing", 1)
    assert_check(cli, inputs, "unknown?value", 1)
    assert_check(cli, inputs, "alias", 0)


@pytest.mark.parametrize("options", [
    (), ("--request", ""), ("--request", "?"), ("--request", "group."),
    ("--request", "group..value"), ("--request", "items[]"),
    ("--request", "bad path"), ("--request", "items["),
    ("--request", "value", "--print"), ("--request", "value", "--value"),
    ("--request", "value", "--type", "integer"),
    ("--request", "value", "--type", ""),
    ("--request", "value", "--tags", "selected"),
    ("--request", "value", "--unknown"), ("--request", "value", "--exists", "true"),
])
def test_invalid_checker_options_return_two(cli, options):
    result = cli("dip", "parse", "-i", "string", MODEL, "--exists", *options)
    assert result.returncode == 2
    assert result.stdout == b""
    assert result.stderr


def test_input_errors_are_not_reported_as_missing_paths(cli, tmp_path):
    for inputs in [(), ("-i", "file", tmp_path / "missing.dipl"),
                   ("--load", tmp_path / "missing.diph5"),
                   ("-i", "string", "value int = invalid"),
                   ("-i", "string", "alias link = {?missing}")]:
        result = cli("dip", "parse", *inputs, "--request", "value", "--exists")
        assert result.returncode == 2
        assert result.stdout == b""
        assert result.stderr


def test_checker_rejects_writing_options_before_modifying_files(cli, tmp_path):
    output = tmp_path / "protected-output"
    output.write_bytes(b"keep this file")
    for option in [("--save", output), ("--generate", "json", output)]:
        result = cli("dip", "parse", "-i", "string", MODEL, "--request", "group", "--exists", *option)
        assert result.returncode == 2
        assert result.stdout == b""
        assert result.stderr
        assert output.read_bytes() == b"keep this file"


@pytest.mark.skipif(shutil.which("bash") is None, reason="Bash is unavailable")
def test_bash_if_uses_the_exit_status(snt_executable, tmp_path):
    source = tmp_path / "parameters with spaces.dipl"
    source.write_text("value int = none\n", encoding="utf-8")
    result = subprocess.run(
        ["bash", "-c", '''\
if "$1" dip parse -i file "$2" -r value --exists; then
    printf 'present\n'
fi
if "$1" dip parse -i file "$2" -r missing --exists; then
    exit 99
else
    printf 'missing\n'
fi
''', "snt-exists-test", str(snt_executable), str(source)],
        capture_output=True,
    )
    assert checked(result) == "present\nmissing\n"
    assert result.stderr == b""
