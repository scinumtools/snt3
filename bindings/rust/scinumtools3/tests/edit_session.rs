use scinumtools3::dip::{EditSession, SourceLocationRole, ValueEditPolicy};
use std::{
    fs,
    path::PathBuf,
    sync::atomic::{AtomicU64, Ordering},
    time::{SystemTime, UNIX_EPOCH},
};

struct Directory(PathBuf);
impl Directory {
    fn new() -> Self {
        static SEQUENCE: AtomicU64 = AtomicU64::new(0);
        let stamp = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap()
            .as_nanos();
        let path = std::env::temp_dir().join(format!(
            "snt edit μ 测试 {}-{stamp}-{}",
            std::process::id(),
            SEQUENCE.fetch_add(1, Ordering::Relaxed)
        ));
        fs::create_dir(&path).unwrap();
        Self(path)
    }
    fn file(&self, name: &str) -> PathBuf {
        self.0.join(name)
    }
}
impl Drop for Directory {
    fn drop(&mut self) {
        fs::remove_dir_all(&self.0).unwrap();
    }
}

#[test]
fn edits_explicit_project_assignment_preserving_bytes_and_owned_results() {
    let dir = Directory::new();
    fs::create_dir(dir.file("sources")).unwrap();
    fs::write(
        dir.file("DIPfile"),
        "code[]\n  file = \"sources/model μ.dip\"\noverrides[]\n  file = \"override μ.dip\"\n",
    )
    .unwrap();
    fs::write(
        dir.file("sources/model μ.dip"),
        "steps int = 100\r\ndependent int = ({?steps} * 2)\r\n",
    )
    .unwrap();
    fs::write(dir.file("override μ.dip"), "steps = 150 # keep\r\n").unwrap();
    let mut session = EditSession::new(fs::canonicalize(dir.file("DIPfile")).unwrap()).unwrap();
    let targets = session.value_edit_targets("steps").unwrap();
    assert_eq!(targets.len(), 2);
    let target = &targets[0];
    assert_eq!(target.location.role, SourceLocationRole::Override);
    assert!(target.editable() && target.literal);
    assert_eq!(target.document, "override μ.dip");
    assert!(session.contains_document(&target.document).unwrap());
    let text = session.document_text(&target.document).unwrap();
    assert_eq!(
        &text.as_bytes()[target.range.begin..target.range.end],
        b"150"
    );
    let preview = session.preview_value(target.id, "200").unwrap();
    assert!(preview.baseline_valid && preview.candidate_valid);
    assert_eq!(preview.comparison.changed, 2);
    assert!(preview
        .comparison
        .differences
        .iter()
        .any(|d| d.path == "dependent"));
    assert_eq!(
        fs::read(dir.file("override μ.dip")).unwrap(),
        b"steps = 150 # keep\r\n"
    );
    session.save_value(target.id, "200").unwrap();
    assert_eq!(
        fs::read(dir.file("override μ.dip")).unwrap(),
        b"steps = 200 # keep\r\n"
    );
    assert!(
        !session
            .preview_value(target.id, "300")
            .unwrap()
            .candidate_valid
    );
    let target = session.value_edit_targets("steps").unwrap()[0].clone();
    fs::write(dir.file("sources/model μ.dip"), "steps int = 1\n").unwrap();
    assert!(session.save_value(target.id, "300").is_err());
    drop(session);
    assert_eq!(targets[0].value_text, "150");
    assert_eq!(preview.comparison.changed, 2);
}

#[test]
fn invalid_values_policy_and_foreign_targets_remain_safe() {
    let dir = Directory::new();
    let path = dir.file("model μ.dipl");
    let original = "steps int = 1\n  !options [1, 2]\nref int = {?steps}\n";
    fs::write(&path, original).unwrap();
    let mut session = EditSession::new(&path).unwrap();
    let target = session.value_edit_targets("steps").unwrap()[0].clone();
    let foreign = EditSession::new(&path).unwrap();
    assert!(
        !foreign
            .preview_value(target.id, "2")
            .unwrap()
            .candidate_valid
    );
    for value in ["3", "\"wrong\"", "2\nother int = 9", "2 # hide", ""] {
        let result = session.preview_value(target.id, value).unwrap();
        assert!(!result.candidate_valid && !result.candidate_diagnostics.is_empty());
        assert!(!result.candidate_diagnostics[0].message.is_empty());
        assert!(session.save_value(target.id, value).is_err());
        assert_eq!(fs::read_to_string(&path).unwrap(), original);
    }
    assert!(session.preview_value(target.id, "2\0other").is_err());
    let target = session.value_edit_targets("ref").unwrap()[0].clone();
    assert!(
        !session
            .preview_value(target.id, "2")
            .unwrap()
            .candidate_valid
    );
    session
        .save_value_with_policy(target.id, "2", ValueEditPolicy::ReplaceExpression)
        .unwrap();
    assert_eq!(
        fs::read_to_string(&path).unwrap(),
        original.replace("{?steps}", "2")
    );
}
