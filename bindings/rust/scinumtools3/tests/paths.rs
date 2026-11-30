use scinumtools3::{format_dip_file, Project};
use std::{
    fs,
    path::PathBuf,
    time::{SystemTime, UNIX_EPOCH},
};

fn temporary_dir() -> PathBuf {
    let stamp = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap()
        .as_nanos();
    let path = std::env::temp_dir().join(format!("snt3-paths-{}-{stamp}", std::process::id()));
    fs::create_dir_all(&path).unwrap();
    path
}

#[test]
fn canonical_paths_support_spaces_unicode_and_relative_imports() {
    let directory = temporary_dir();
    let root = directory.join("project with spaces").join("Δεδομένα");
    fs::create_dir_all(root.join("nested project")).unwrap();
    fs::create_dir_all(root.join("shared project")).unwrap();
    fs::write(
        root.join("DIPfile"),
        "diplfile[]\n  file = \"nested project/DIPfile\"\ncode[]\n  file = \"main source.dip\"\n",
    )
    .unwrap();
    fs::write(root.join("main source.dip"), "root_value int = 1\n").unwrap();
    fs::write(
        root.join("nested project/DIPfile"),
        "diplfile[]\n  file = \"../shared project/DIPfile\"\ncode[]\n  file = \"../nested source.dip\"\n",
    )
    .unwrap();
    fs::write(root.join("nested source.dip"), "nested_value int = 2\n").unwrap();
    fs::write(
        root.join("shared project/DIPfile"),
        "code[]\n  file = \"shared source.dip\"\n",
    )
    .unwrap();
    fs::write(
        root.join("shared project/shared source.dip"),
        "shared_value int = 3\n",
    )
    .unwrap();

    let canonical_directory = fs::canonicalize(&root).unwrap();
    let loaded = Project::load(&canonical_directory).unwrap();
    assert_eq!(loaded.node("root_value").unwrap().as_i64().unwrap(), 1);
    assert_eq!(loaded.node("nested_value").unwrap().as_i64().unwrap(), 2);
    assert_eq!(loaded.node("shared_value").unwrap().as_i64().unwrap(), 3);

    assert_eq!(
        format_dip_file(root.join("main source.dip")).unwrap(),
        "root_value int = 1\n"
    );
    let archive = root.join("saved Δεδομένα.diph5");
    loaded.save(&archive).unwrap();
    let restored = Project::load(&archive).unwrap();
    assert_eq!(restored.node("root_value").unwrap().as_i64().unwrap(), 1);

    let canonical_manifest = fs::canonicalize(root.join("DIPfile")).unwrap();
    let mut composed = Project::new().unwrap();
    composed.add_project(&canonical_manifest).unwrap();
    composed.parse().unwrap();
    assert_eq!(composed.node("nested_value").unwrap().as_i64().unwrap(), 2);

    let canonical_source = fs::canonicalize(root.join("main source.dip")).unwrap();
    let source = Project::load(canonical_source).unwrap();
    assert_eq!(source.node("root_value").unwrap().as_i64().unwrap(), 1);

    fs::remove_dir_all(directory).unwrap();
}
