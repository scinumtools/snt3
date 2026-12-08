from scinumtools3.dip import (
    DIP,
    FormatOptions,
    LintOptions,
    DiagnosticSeverity,
    format_source,
    lint_environment,
    lint_file,
    lint_text,
    validate_file,
    validate_text,
)
from scinumtools3.dip import tools


def test_format_validate_and_lint_text():
    options = FormatOptions()
    options.blank_lines_between_nodes = 0
    options.final_newline = False
    assert format_source("a int=1\n\nb int=2\n", options) == "a int = 1\nb int = 2"
    assert tools.format("a int=1\n", options).startswith("a int = 1")

    valid = validate_text("answer int = 42\n", "valid.dip")
    assert valid.valid
    assert valid.diagnostics == []

    invalid = validate_text(
        "first unknown_type = 1\nvalid int = 2\nsecond unknown_type = 3\n",
        "invalid.dip",
    )
    assert not invalid.valid
    assert [diagnostic.location.line for diagnostic in invalid.diagnostics] == [1, 3]

    lint = lint_text(
        'steps int = 8\n  ?visibility "public"\n',
        "advice.dip",
    )
    assert lint.input_valid
    assert not lint.clean
    assert lint.diagnostics[0].severity == DiagnosticSeverity.Warning
    assert lint.diagnostics[0].code == "dip.lint.public-description"

    disabled = LintOptions()
    disabled.require_public_descriptions = False
    assert lint_text('steps int = 8\n  ?visibility "public"\n', options=disabled).clean


def test_tools_accept_files_and_evaluated_environments(tmp_path):
    source = tmp_path / "model.dip"
    source.write_text('value int = 1\n  ?visibility "public"\n  ?descr "Public value"\n')
    assert validate_file(source).valid
    assert lint_file(source).clean

    parser = DIP()
    parser.add_string('value int = 1\n  ?visibility "public"\n')
    result = lint_environment(parser.parse())
    assert not result.clean
    assert result.diagnostics[0].node_path == "value"
