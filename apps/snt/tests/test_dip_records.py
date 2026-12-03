"""Record exports load once and preserve selected columns for shell consumers."""

import json
import shutil
import subprocess

import pytest

from conftest import checked


@pytest.fixture(params=["map", "list"])
def people(request, tmp_path):
    selectors = ["zoe", "ada"] if request.param == "map" else ["", ""]
    source = tmp_path / "people μ with spaces.dipl"
    source.write_text(
        f'persons[{selectors[0]}]\n'
        '  name str = "Zoë"\n'
        '  surname str = "Van de Berg"\n'
        '  age int = 42\n'
        '  active bool = false\n'
        '  duration float = 1.5 s\n'
        '  optional str = none\n'
        '  address.city str = "Prague"\n'
        f'persons[{selectors[1]}]\n'
        '  name str = "Ada"\n'
        '  surname str = ""\n'
        '  age int = 0\n'
        '  active bool = true\n',
        encoding="utf-8",
    )
    return source, request.param


def records(cli, source, *options):
    return cli("dip", "records", "--input", source, "--collection", "persons", *options)


def fields(*names):
    return tuple(value for name in names for value in ("--field", name))


def test_selected_columns_maps_lists_projects_and_snapshots(cli, people, tmp_path):
    source, kind = people
    columns = fields("name", "surname", "age")
    expected = "Zoë\tVan de Berg\t42\nAda\t\t0\n"
    assert checked(records(cli, source, *columns, "--format", "tsv")) == expected
    assert checked(records(cli, source, *columns, "--format", "tsv", "--header")) == "name\tsurname\tage\n" + expected
    assert checked(records(cli, source, *fields("age", "name", "age"), "--format", "tsv")) == "42\tZoë\t42\n0\tAda\t0\n"
    result = json.loads(checked(records(cli, source, *columns)))
    assert result["schema_version"] == "1"
    assert result["total"] == 2
    assert result["items"][0]["id"] == ("zoe" if kind == "map" else "0")
    assert result["items"][1]["fields"]["age"]["value"] == 0

    snapshot = tmp_path / "people μ with spaces.diph5"
    checked(cli("dip", "parse", "-i", "file", source, "--save", snapshot))
    assert checked(records(cli, snapshot, *columns, "--format", "tsv")) == expected
    project = tmp_path / "DIPfile"
    project.write_text('code[]\n  file = "people μ with spaces.dipl"\n', encoding="utf-8")
    assert checked(cli("dip", "records", "--project", project, "--collection", "persons",
                       *columns, "--format", "tsv")) == expected


def test_missing_none_bools_units_nested_fields_and_pagination(cli, people):
    source, _ = people
    assert checked(records(cli, source, *fields("optional", "missing", "active", "duration", "address.city"),
                           "--format", "tsv")) == "\t\tfalse\t1.5\tPrague\n\t\ttrue\t\t\n"
    result = records(cli, source, *fields("name", "optional", "missing"), "--format", "nul")
    checked(result)
    assert result.stdout == "Zoë\0\0\0Ada\0\0\0".encode()
    assert checked(records(cli, source, *fields("name"), "--format", "tsv",
                           "--where-eq", "address.city=Prague")) == "Zoë\n"
    assert checked(records(cli, source, *fields("name"), "--offset", "1", "--limit", "1",
                           "--format", "tsv")) == "Ada\n"
    assert checked(records(cli, source, *fields("name"), "--limit", "0", "--format", "tsv", "--header")) == "name\n"
    assert records(cli, source, *fields("name"), "--format", "nul", "--offset", "2").stdout == b""


def test_text_exports_are_not_silently_truncated(cli, tmp_path):
    source = tmp_path / "many.dipl"
    source.write_text("".join(f"persons[]\n  age int = {i}\n" for i in range(1005)), encoding="utf-8")
    result = records(cli, source, *fields("age"), "--format", "tsv")
    assert checked(result).splitlines() == [str(i) for i in range(1005)]
    assert len(checked(records(cli, source, *fields("age"), "--format", "tsv", "--limit", "1001")).splitlines()) == 1001
    result = records(cli, source, *fields("age"), "--format", "nul")
    checked(result)
    assert result.stdout == b"".join(str(i).encode() + b"\0" for i in range(1005))
    result = json.loads(checked(records(cli, source, *fields("age"))))
    assert result["total"] == 1005 and result["truncated"]
    assert len(result["items"]) == 100
    rejected = records(cli, source, "--limit", "1001")
    assert rejected.returncode == 2 and rejected.stdout == b"" and rejected.stderr


def test_special_characters_and_long_strings(cli, tmp_path):
    text = "tab\tand a newline\nback\\slash"
    long_text = "x" * 6000
    source = tmp_path / "special.dipl"
    source.write_text(f'persons[]\n  name str = """{text}"""\n  long str = "{long_text}"\n', encoding="utf-8")
    result = records(cli, source, *fields("name", "long"), "--format", "nul")
    checked(result)
    assert result.stdout == (text + "\0" + long_text + "\0").encode()
    escaped = text.replace("\\", "\\\\").replace("\t", "\\t").replace("\n", "\\n")
    assert checked(records(cli, source, *fields("name"), "--format", "tsv")) == escaped + "\n"


@pytest.mark.parametrize("options", [
    ("--format", "tsv"), ("--format", "nul"),
    ("--field", "name", "--header"), ("--field", "name", "--format", "nul", "--header"),
    ("--field", "name", "--format", "csv"), ("--field", "bad field", "--format", "tsv"),
])
def test_invalid_options_fail_without_output(cli, people, options):
    source, _ = people
    result = records(cli, source, *options)
    assert result.returncode == 2
    assert result.stdout == b"" and result.stderr


def test_array_errors_produce_no_partial_rows(cli, tmp_path):
    source = tmp_path / "arrays.dipl"
    source.write_text('persons[first]\n  age int = 30\npersons[second]\n  age int[1] = [40]\n', encoding="utf-8")
    for mode in ("tsv", "nul"):
        result = records(cli, source, *fields("age"), "--format", mode)
        assert result.returncode == 2 and result.stdout == b"" and result.stderr
    assert json.loads(checked(records(cli, source, *fields("age"))))["items"][1]["fields"]["age"]["value"] is None
    source.write_text("persons list\n", encoding="utf-8")
    assert checked(records(cli, source, *fields("age"), "--format", "tsv", "--header")) == "age\n"
    assert records(cli, source, *fields("age"), "--format", "nul").stdout == b""


@pytest.mark.skipif(shutil.which("bash") is None, reason="Bash is unavailable")
def test_bash_reads_complete_rows_with_empty_fields(snt_executable, people):
    source, _ = people
    result = subprocess.run(
        ["bash", "-c", r'''
while IFS= read -r -d '' name &&
      IFS= read -r -d '' surname &&
      IFS= read -r -d '' age; do
    printf '%s\0%s\0%s\0' "$name" "$surname" "$age"
done < <("$1" dip records --input "$2" --collection persons \
    --field name --field surname --field age --format nul)
''', "snt-records-test", str(snt_executable), str(source)],
        capture_output=True,
    )
    checked(result)
    assert result.stdout == b"".join(cell.encode() + b"\0" for cell in ["Zoë", "Van de Berg", "42", "Ada", "", "0"])
    assert result.stderr == b""
