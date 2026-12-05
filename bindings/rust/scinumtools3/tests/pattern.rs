use scinumtools3::dip::pattern::Checker;
use scinumtools3::{
    dip::pattern::{Extractor, Options},
    Project,
};
use std::{
    fs,
    path::PathBuf,
    sync::atomic::{AtomicU64, Ordering},
};

struct Work(PathBuf);
impl Work {
    fn new() -> Self {
        static SEQUENCE: AtomicU64 = AtomicU64::new(0);
        let path = std::env::temp_dir().join(format!(
            "snt pattern μ Δοκιμή {} {}",
            std::process::id(),
            SEQUENCE.fetch_add(1, Ordering::Relaxed)
        ));
        fs::create_dir(&path).unwrap();
        Self(path)
    }
}
impl Drop for Work {
    fn drop(&mut self) {
        fs::remove_dir_all(&self.0).unwrap();
    }
}

#[test]
fn hdf5_extraction_uses_native_code_and_owned_results() {
    let work = Work::new();
    let file = work.0.join("snapshot café.diph5");
    let mut project = Project::new().unwrap();
    project
        .add_source("measurement float64[2] = [1.25, 2.5]\n")
        .unwrap();
    project.parse().unwrap();
    project.save(&file).unwrap();
    let mut command = Extractor::new(fs::canonicalize(&file).unwrap()).unwrap();
    assert_eq!(command.formats().unwrap(), vec!["netcdf4", "hdf5"]);
    command.argument_format("hdf5").unwrap();
    let result = command.execute().unwrap();
    assert_eq!(result.format(), "hdf5");
    assert_eq!(
        fs::canonicalize(result.source()).unwrap(),
        fs::canonicalize(&file).unwrap()
    );
    assert!(result.to_dipl().contains("measurement float64[2] = none"));
    command
        .argument_options(Options {
            include_dataset_values: true,
            ..Options::default()
        })
        .unwrap();
    let values = command.execute().unwrap();
    drop(command);
    assert!(values
        .to_dipl()
        .contains("measurement float64[2] = [1.25, 2.5]"));
    let contract = work.0.join("contract Δοκιμή.dip");
    fs::write(&contract, values.to_dipl()).unwrap();
    let mut checker = Checker::new(&file, &contract).unwrap();
    checker.argument_max_differences(1).unwrap();
    assert!(checker.execute().unwrap().matches());
    let changed = values.to_dipl().replace(
        "measurement float64[2] = [1.25, 2.5]",
        "measurement float64[2] = [9.25, 2.5]",
    );
    fs::write(&contract, changed).unwrap();
    let report = checker.execute().unwrap();
    drop(checker);
    assert!(!report.matches());
    assert_eq!(report.differences().unwrap()[0].category, "value");
    let mut parsed = Project::new().unwrap();
    parsed.add_source(&values.to_dipl()).unwrap();
    parsed.parse().unwrap();
}

#[test]
fn configure_does_not_open_files_and_errors_cross_the_abi() {
    let work = Work::new();
    let file = work.0.join("classic.nc");
    let mut command = Extractor::new(&file).unwrap();
    assert!(command.argument_format("fits").is_err());
    assert!(command
        .argument_options(Options {
            max_bytes: 0,
            ..Options::default()
        })
        .is_err());
    fs::write(&file, b"CDF\x01").unwrap();
    assert!(command
        .execute()
        .err()
        .unwrap()
        .0
        .contains("Classic NetCDF"));
}
