use scinumtools3::{format_dip_file, format_dip_source, FormatOptions};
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
    let path = std::env::temp_dir().join(format!("snt3-format-{}-{stamp}", std::process::id()));
    fs::create_dir_all(&path).unwrap();
    path
}

#[test]
fn format_source_uses_explicit_options() {
    let options = FormatOptions {
        blank_lines_between_nodes: 0,
        final_newline: false,
    };
    assert_eq!(
        format_dip_source("a int=1\n\nb int=2\n", options).unwrap(),
        "a int = 1\nb int = 2"
    );
    assert_eq!(
        format_dip_source("a int=1\n", FormatOptions::default()).unwrap(),
        "a int = 1\n"
    );
}

#[test]
fn format_file_uses_nearest_project_options() {
    let directory = temporary_dir();
    fs::write(
        directory.join("DIPfile"),
        "format\n  blank_lines_between_nodes int = 0\n  final_newline bool = false\ncode[]\n  file = \"source.dip\"\n",
    )
    .unwrap();
    fs::write(directory.join("source.dip"), "a int=1\n\nb int=2\n").unwrap();

    let formatted = format_dip_file(directory.join("source.dip")).unwrap();
    assert_eq!(formatted, "a int = 1\nb int = 2");

    fs::remove_dir_all(directory).unwrap();
}
