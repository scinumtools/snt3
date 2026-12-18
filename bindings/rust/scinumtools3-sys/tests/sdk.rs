#[path = "../build_support/sdk.rs"]
mod sdk;

use serde_json::json;
use sha2::{Digest, Sha256};
use std::{
    fs,
    path::{Path, PathBuf},
    process::Command,
    sync::atomic::{AtomicU64, Ordering},
    time::{SystemTime, UNIX_EPOCH},
};

struct Fixture {
    root: PathBuf,
    options: sdk::Options,
    prefix: PathBuf,
}
impl Drop for Fixture {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.root);
    }
}

fn file_url(path: &Path) -> String {
    let path = path.to_string_lossy().replace('\\', "/");
    let mut url = if path.starts_with('/') {
        "file://".to_owned()
    } else {
        "file:///".to_owned()
    };
    for byte in path.bytes() {
        if byte.is_ascii_alphanumeric() || b"/-_.:~".contains(&byte) {
            url.push(byte as char);
        } else {
            url.push_str(&format!("%{byte:02X}"));
        }
    }
    url
}

impl Fixture {
    fn new() -> Self {
        static NEXT_FIXTURE: AtomicU64 = AtomicU64::new(0);
        let root = std::env::temp_dir().join(format!(
            "snt sdk μ {}-{}-{}",
            std::process::id(),
            SystemTime::now()
                .duration_since(UNIX_EPOCH)
                .unwrap()
                .as_nanos(),
            NEXT_FIXTURE.fetch_add(1, Ordering::Relaxed)
        ));
        let headers = root.join("headers");
        fs::create_dir_all(&headers).unwrap();
        for name in sdk::HEADERS {
            fs::write(headers.join(name), format!("// {name}\n")).unwrap();
        }
        let options = sdk::Options {
            version: "0.11.1".into(),
            target: "aarch64-apple-darwin".into(),
            headers,
            cache: root.join("cache"),
            base_url: file_url(&root.join("mirror")),
            offline: false,
        };
        Self {
            prefix: root.join("sdk"),
            root,
            options,
        }
    }
    fn populate(&self) {
        fs::create_dir_all(self.prefix.join("include/snt/c")).unwrap();
        fs::create_dir_all(self.prefix.join("lib/cmake/snt")).unwrap();
        for name in sdk::HEADERS {
            fs::copy(
                self.options.headers.join(name),
                self.prefix.join("include/snt/c").join(name),
            )
            .unwrap();
        }
        let msvc = self.options.target.ends_with("windows-msvc");
        let libraries: Vec<_> = sdk::LIBRARIES
            .iter()
            .map(|name| {
                if msvc {
                    format!("{name}.lib")
                } else {
                    format!("lib{name}.a")
                }
            })
            .collect();
        for name in &libraries {
            fs::write(self.prefix.join("lib").join(name), b"fake static library").unwrap();
        }
        let runtime = if msvc {
            "msvc"
        } else if self.options.target.ends_with("apple-darwin") {
            "libc++"
        } else {
            "stdc++"
        };
        fs::write(
            self.prefix.join("lib/cmake/snt/snt-cxx-runtime.txt"),
            format!("{runtime}\n"),
        )
        .unwrap();
        self.manifest(json!({"format":"snt3-native-sdk/1", "version":self.options.version, "release":format!("v{}", self.options.version),
            "target":self.options.target, "cxx_runtime":runtime, "libraries":libraries}));
    }
    fn manifest(&self, value: serde_json::Value) {
        fs::write(self.prefix.join("SDK_MANIFEST.json"), value.to_string()).unwrap();
    }
    fn package(&self) -> PathBuf {
        let release = self
            .root
            .join("mirror")
            .join(format!("v{}", self.options.version));
        fs::create_dir_all(&release).unwrap();
        let stem = format!("snt3-sdk-v{}-{}", self.options.version, self.options.target);
        let staged = self.root.join(&stem);
        fs::rename(&self.prefix, &staged).unwrap();
        let archive = release.join(format!("{stem}.tar.gz"));
        assert!(Command::new("tar")
            .arg("-czf")
            .arg("-")
            .arg(&stem)
            .current_dir(&self.root)
            .stdout(fs::File::create(&archive).unwrap())
            .status()
            .unwrap()
            .success());
        fs::rename(staged, &self.prefix).unwrap();
        let filename = archive.file_name().unwrap().to_str().unwrap();
        let digest = format!("{:x}", Sha256::digest(fs::read(&archive).unwrap()));
        fs::write(
            release.join(format!("{filename}.sha256")),
            format!("{digest}  {filename}\n"),
        )
        .unwrap();
        archive
    }
}

#[test]
fn download_verified_sdk_and_reuse_cache_offline() {
    let mut f = Fixture::new();
    f.populate();
    f.package();
    let prefix = sdk::obtain(&f.options).unwrap();
    assert_eq!(prefix, sdk::cache_key(&f.options).unwrap());
    fs::remove_dir_all(f.root.join("mirror")).unwrap();
    f.options.offline = true;
    assert_eq!(sdk::obtain(&f.options).unwrap(), prefix);
}

#[test]
fn cached_sdk_with_only_pre_pattern_headers_is_rejected() {
    let mut f = Fixture::new();
    f.populate();
    fs::remove_file(f.prefix.join("include/snt/c/pattern.h")).unwrap();
    assert!(sdk::validate(&f.prefix, &f.options)
        .unwrap_err()
        .contains("pattern.h"));
    let cached = sdk::cache_key(&f.options).unwrap();
    fs::create_dir_all(cached.parent().unwrap()).unwrap();
    fs::rename(&f.prefix, &cached).unwrap();
    f.options.offline = true;
    assert!(sdk::obtain(&f.options).unwrap_err().contains("pattern.h"));
}

#[test]
fn editing_header_is_required_and_invalidates_sdk_cache() {
    let mut f = Fixture::new();
    f.populate();
    fs::remove_file(f.prefix.join("include/snt/c/edit_session.h")).unwrap();
    assert!(sdk::validate(&f.prefix, &f.options)
        .unwrap_err()
        .contains("edit_session.h"));
    let cached = sdk::cache_key(&f.options).unwrap();
    fs::create_dir_all(cached.parent().unwrap()).unwrap();
    fs::rename(&f.prefix, &cached).unwrap();
    f.options.offline = true;
    assert!(sdk::obtain(&f.options)
        .unwrap_err()
        .contains("edit_session.h"));
    fs::write(
        f.options.headers.join("edit_session.h"),
        b"// new editing ABI\n",
    )
    .unwrap();
    assert_ne!(sdk::cache_key(&f.options).unwrap(), cached);
}

#[test]
fn pattern_header_changes_invalidate_sdk_cache() {
    let mut f = Fixture::new();
    f.populate();
    let cached = sdk::cache_key(&f.options).unwrap();
    fs::create_dir_all(cached.parent().unwrap()).unwrap();
    fs::rename(&f.prefix, &cached).unwrap();
    fs::write(f.options.headers.join("pattern.h"), b"// new pattern ABI\n").unwrap();
    assert_ne!(sdk::cache_key(&f.options).unwrap(), cached);
    f.options.offline = true;
    assert!(sdk::obtain(&f.options).unwrap_err().contains("offline"));
}

#[test]
fn missing_sdk_and_offline_cache_miss_allow_source_fallback() {
    let mut f = Fixture::new();
    assert!(sdk::obtain(&f.options).unwrap_err().contains("download"));
    assert!(!sdk::cache_key(&f.options).unwrap().exists());
    f.options.offline = true;
    assert!(sdk::obtain(&f.options).unwrap_err().contains("offline"));
}

#[test]
fn checksum_is_verified_before_extraction() {
    let f = Fixture::new();
    f.populate();
    let archive = f.package();
    fs::write(&archive, b"corrupt download").unwrap();
    assert!(sdk::obtain(&f.options)
        .unwrap_err()
        .contains("checksum mismatch"));
    assert!(!sdk::cache_key(&f.options).unwrap().exists());
    let parent = sdk::cache_key(&f.options)
        .unwrap()
        .parent()
        .unwrap()
        .to_owned();
    assert_eq!(fs::read_dir(parent).unwrap().count(), 0);
}

#[test]
fn release_checksums_file_is_supported() {
    let f = Fixture::new();
    f.populate();
    let archive = f.package();
    let sidecar = archive.with_file_name(format!(
        "{}.sha256",
        archive.file_name().unwrap().to_str().unwrap()
    ));
    fs::rename(sidecar, archive.parent().unwrap().join("SHA256SUMS")).unwrap();
    sdk::obtain(&f.options).unwrap();
}

#[test]
fn validate_all_published_targets_and_reject_incomplete_sdk() {
    for target in [
        "aarch64-apple-darwin",
        "x86_64-unknown-linux-gnu",
        "x86_64-pc-windows-msvc",
        "x86_64-pc-windows-gnu",
    ] {
        let mut f = Fixture::new();
        f.options.target = target.into();
        f.populate();
        sdk::validate(&f.prefix, &f.options).unwrap();
        let filename = if target.ends_with("windows-msvc") {
            "snt-c.lib"
        } else {
            "libsnt-c.a"
        };
        fs::remove_file(f.prefix.join("lib").join(filename)).unwrap();
        assert!(sdk::validate(&f.prefix, &f.options)
            .unwrap_err()
            .contains(filename));
    }
}

#[test]
fn mismatched_manifest_or_abi_is_never_cached() {
    for field in [
        "version",
        "target",
        "format",
        "release",
        "cxx_runtime",
        "header",
    ] {
        let f = Fixture::new();
        f.populate();
        if field == "header" {
            fs::write(f.prefix.join("include/snt/c/dip.h"), b"old ABI").unwrap();
        } else {
            let mut manifest: serde_json::Value =
                serde_json::from_slice(&fs::read(f.prefix.join("SDK_MANIFEST.json")).unwrap())
                    .unwrap();
            manifest[field] = json!("wrong");
            f.manifest(manifest);
        }
        f.package();
        assert!(sdk::obtain(&f.options).is_err(), "{field}");
        assert!(!sdk::cache_key(&f.options).unwrap().exists());
    }
}

#[test]
fn incompatible_cached_sdk_is_rejected_and_header_changes_use_a_different_key() {
    let f = Fixture::new();
    f.populate();
    f.package();
    let prefix = sdk::obtain(&f.options).unwrap();
    fs::write(prefix.join("include/snt/c/dip.h"), b"corrupt cached header").unwrap();
    assert!(sdk::obtain(&f.options).unwrap_err().contains("differs"));
    fs::write(f.options.headers.join("dip.h"), b"new ABI").unwrap();
    assert_ne!(prefix, sdk::cache_key(&f.options).unwrap());
}

#[test]
fn windows_line_endings_do_not_change_header_compatibility() {
    let f = Fixture::new();
    f.populate();
    fs::write(f.prefix.join("include/snt/c/dip.h"), b"// dip.h\r\n").unwrap();
    sdk::validate(&f.prefix, &f.options).unwrap();
}

#[test]
fn unsupported_target_has_no_sdk_lookup() {
    let mut f = Fixture::new();
    f.options.target = "aarch64-unknown-linux-musl".into();
    assert!(sdk::obtain(&f.options)
        .unwrap_err()
        .contains("no release SDK target"));
}

#[test]
#[cfg(unix)]
fn archive_links_are_rejected() {
    let f = Fixture::new();
    f.populate();
    std::os::unix::fs::symlink("/tmp", f.prefix.join("escape")).unwrap();
    f.package();
    assert!(sdk::obtain(&f.options).unwrap_err().contains("links"));
}
