use scinumtools3::dip::{ExportFormat, ReportFormat, ReportOptions, DIP};
use std::{
    fs,
    path::PathBuf,
    sync::atomic::{AtomicU64, Ordering},
    time::{SystemTime, UNIX_EPOCH},
};

fn temporary_dir() -> PathBuf {
    let stamp = SystemTime::now()
        .duration_since(UNIX_EPOCH)
        .unwrap()
        .as_nanos();
    temporary_dir_with_stamp(stamp)
}

fn temporary_dir_with_stamp(stamp: u128) -> PathBuf {
    // Parallel tests can see the same Windows clock tick.
    static COUNTER: AtomicU64 = AtomicU64::new(0);
    let count = COUNTER.fetch_add(1, Ordering::Relaxed);
    let path = std::env::temp_dir().join(format!(
        "snt3-export-{}-{stamp}-{count}",
        std::process::id()
    ));
    fs::create_dir(&path).unwrap();
    path
}

#[test]
fn parallel_export_directories_are_unique_with_the_same_timestamp() {
    let directories: Vec<_> = (0..8)
        .map(|_| std::thread::spawn(|| temporary_dir_with_stamp(0)))
        .collect::<Vec<_>>()
        .into_iter()
        .map(|thread| thread.join().unwrap())
        .collect();
    let unique: std::collections::HashSet<_> = directories.iter().collect();
    assert_eq!(unique.len(), directories.len());

    for (index, directory) in directories.iter().enumerate() {
        fs::write(directory.join("owner"), index.to_string()).unwrap();
    }
    for (index, directory) in directories.iter().enumerate() {
        assert_eq!(
            fs::read_to_string(directory.join("owner")).unwrap(),
            index.to_string()
        );
        fs::remove_dir_all(directory).unwrap();
    }
}

#[test]
fn exports_parameters_after_parse() {
    let directory = temporary_dir();
    let mut parser = DIP::new().unwrap();
    parser.add_string("answer int = 42\n").unwrap();
    let env = parser.parse().unwrap();

    let json = directory.join("parameters.json");
    env.generate(ExportFormat::Json, &json).unwrap();
    let content = fs::read_to_string(&json).unwrap();
    assert!(content.contains("answer"));
    assert!(content.contains("42"));

    let rust = directory.join("parameters.rs");
    env.generate(ExportFormat::Rust, &rust).unwrap();
    assert!(fs::read_to_string(&rust).unwrap().contains("answer"));
    fs::remove_dir_all(directory).unwrap();
}

#[test]
fn generates_reports_when_native_support_is_available() {
    let directory = temporary_dir();
    let env = DIP::load({
        let source = directory.join("model.dip");
        fs::write(&source, "answer int = 42\n").unwrap();
        source
    })
    .unwrap();
    let report = directory.join("report.md");
    let options = ReportOptions {
        title: Some("Rust export report".into()),
        author: Some("SNT tests".into()),
        ..Default::default()
    };
    match env.generate_report_with_options(ReportFormat::Markdown, &report, &options) {
        Ok(()) => {
            let content = fs::read_to_string(&report).unwrap();
            assert!(content.contains("answer"));
        }
        Err(error) => {
            let message = error.to_string().to_lowercase();
            assert!(
                message.contains("report") || message.contains("disabled"),
                "{message}"
            );
        }
    }
    fs::remove_dir_all(directory).unwrap();
}
