from pathlib import Path

import pytest

from scinumtools3.dip import EditSession, SourceLocationRole, ValueEditPolicy


def project(tmp_path):
    root = tmp_path / "project μ 测试 with spaces"
    root.mkdir()
    (root / "sources").mkdir()
    (root / "DIPfile").write_text(
        'code[]\n  file = "sources/model μ.dip"\n'
        'overrides[]\n  file = "override μ.dip"\n', encoding="utf-8"
    )
    source = root / "sources/model μ.dip"
    source.write_bytes(b"steps int = 100\r\ndependent int = ({?steps} * 2)\r\n")
    override = root / "override μ.dip"
    override.write_bytes(b"steps = 150 # preserve\r\n")
    return root, source, override


def test_project_assignment_selection_preview_and_preserved_bytes(tmp_path):
    root, source, override = project(tmp_path)
    session = EditSession((root / "DIPfile").resolve())
    targets = session.value_edit_targets("steps")
    assert [t.location.role for t in targets] == [
        SourceLocationRole.Override, SourceLocationRole.Declaration
    ]
    target = targets[0]
    assert target.editable() and target.literal
    assert target.document == "override μ.dip"
    assert Path(target.location.source.path).samefile(override)
    assert target.location.logical_line == 1
    assert session.document_text(target.document).encode()[target.range.begin:target.range.end] == b"150"
    preview = session.preview_value(target.id, "200")
    assert preview.baseline_valid and preview.candidate_valid
    assert {d.path for d in preview.comparison.differences} == {"steps", "dependent"}
    assert override.read_bytes() == b"steps = 150 # preserve\r\n"
    session.save_value(target.id, "200")
    assert override.read_bytes() == b"steps = 200 # preserve\r\n"
    assert source.read_bytes().startswith(b"steps int = 100\r\n")
    assert not session.preview_value(target.id, "300").candidate_valid
    # Display records are independent of session lifetime and mutation.
    del session
    assert target.value_text == "150" and preview.comparison.changed == 2


def test_rejects_invalid_values_foreign_targets_and_changed_project_inputs(tmp_path):
    root, source, override = project(tmp_path)
    session = EditSession(root / "DIPfile")
    target = session.value_edit_targets("steps")[0]
    foreign = EditSession(root / "DIPfile")
    assert not foreign.preview_value(target.id, "200").candidate_valid
    for replacement in ['"wrong"', '200\nother int = 9', '200 # hide', '']:
        preview = session.preview_value(target.id, replacement)
        assert not preview.candidate_valid and preview.candidate_diagnostics
        assert preview.candidate_diagnostics[0].message
        with pytest.raises(Exception):
            session.save_value(target.id, replacement)
    source.write_bytes(b"steps int = 10\r\ndependent int = ({?steps} * 2)\r\n")
    with pytest.raises(RuntimeError, match="changed on disk"):
        session.save_value(target.id, "200")
    assert override.read_bytes() == b"steps = 150 # preserve\r\n"


def test_expression_policy_multiline_strings_and_unavailable_targets(tmp_path):
    source = tmp_path / "model μ.dipl"
    source.write_bytes(b'base int = 2\r\nref int = {?base}\r\ntext str = "old" # keep\r\n')
    session = EditSession(source)
    target = session.value_edit_targets("ref")[0]
    assert not target.literal
    assert not session.preview_value(target.id, "4").candidate_valid
    session.save_value(target.id, "4", ValueEditPolicy.ReplaceExpression)
    target = session.value_edit_targets("text")[0]
    session.save_value(target.id, '"""new\r\nμ text"""')
    assert source.read_bytes() == 'base int = 2\r\nref int = 4\r\ntext str = """new\r\nμ text""" # keep\r\n'.encode()
    source.write_text("value int\n  !setup\n", encoding="utf-8")
    session = EditSession(source, allow_unset_setup_values=True)
    target = session.value_edit_targets("value")[0]
    assert not target.editable() and target.unavailable_reason
    assert not session.preview_value(target.id, "1").candidate_valid
