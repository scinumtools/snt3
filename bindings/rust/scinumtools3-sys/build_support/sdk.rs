use serde_json::Value;
use sha2::{Digest, Sha256};
use std::{
    fs,
    io::Read,
    path::{Component, Path, PathBuf},
    process::Command,
    time::{SystemTime, UNIX_EPOCH},
};

pub const LIBRARIES: [&str; 9] = [
    "snt-c",
    "snt-api",
    "snt-dip",
    "snt-dip-hdf5",
    "snt-mat",
    "snt-puq",
    "snt-val",
    "snt-exs",
    "snt-core",
];
pub const HEADERS: [&str; 5] = ["dip.h", "puq.h", "mat.h", "pattern.h", "edit_session.h"];

pub struct Options {
    pub version: String,
    pub target: String,
    pub headers: PathBuf,
    pub cache: PathBuf,
    /// Release download root; a file:// mirror is also supported for offline distribution.
    pub base_url: String,
    pub offline: bool,
}

fn supported(target: &str) -> bool {
    matches!(
        target,
        "x86_64-unknown-linux-gnu"
            | "aarch64-apple-darwin"
            | "x86_64-pc-windows-msvc"
            | "x86_64-pc-windows-gnu"
    )
}

fn header(path: &Path) -> Result<String, String> {
    fs::read_to_string(path)
        .map(|text| text.replace("\r\n", "\n"))
        .map_err(|e| format!("{}: {e}", path.display()))
}

pub fn cache_key(options: &Options) -> Result<PathBuf, String> {
    if options.version.is_empty()
        || !options
            .version
            .chars()
            .all(|c| c.is_ascii_alphanumeric() || matches!(c, '.' | '-' | '+'))
    {
        return Err("invalid SDK version".into());
    }
    if !supported(&options.target) {
        return Err(format!("no release SDK target for {}", options.target));
    }
    let mut hash = Sha256::new();
    for name in HEADERS {
        hash.update(name);
        hash.update(header(&options.headers.join(name))?);
    }
    Ok(options
        .cache
        .join(format!("v{}", options.version))
        .join(&options.target)
        .join(format!("{:x}", hash.finalize())))
}

pub fn validate(prefix: &Path, options: &Options) -> Result<(), String> {
    let manifest: Value = serde_json::from_slice(
        &fs::read(prefix.join("SDK_MANIFEST.json")).map_err(|e| e.to_string())?,
    )
    .map_err(|e| e.to_string())?;
    for (field, expected) in [
        ("format", "snt3-native-sdk/1".to_owned()),
        ("version", options.version.clone()),
        ("release", format!("v{}", options.version)),
        ("target", options.target.clone()),
    ] {
        if manifest[field].as_str() != Some(&expected) {
            return Err(format!("SDK {field} does not match {expected}"));
        }
    }
    let runtime = manifest["cxx_runtime"].as_str().unwrap_or("");
    let valid_runtime = if options.target.ends_with("windows-msvc") {
        runtime == "msvc"
    } else if options.target.ends_with("windows-gnu") {
        runtime == "stdc++"
    } else if options.target.ends_with("apple-darwin") {
        matches!(runtime, "libc++" | "c++")
    } else {
        matches!(runtime, "stdc++" | "c++")
    };
    if !valid_runtime {
        return Err("SDK C++ runtime is incompatible with its target".into());
    }
    let msvc = options.target.ends_with("windows-msvc");
    for name in LIBRARIES {
        let filename = if msvc {
            format!("{name}.lib")
        } else {
            format!("lib{name}.a")
        };
        let path = prefix.join("lib").join(&filename);
        if !fs::metadata(&path).is_ok_and(|m| m.is_file() && m.len() > 0) {
            return Err(format!("SDK is missing {filename}"));
        }
        if !manifest["libraries"]
            .as_array()
            .is_some_and(|libs| libs.iter().any(|lib| lib.as_str() == Some(&filename)))
        {
            return Err(format!("SDK manifest does not declare {filename}"));
        }
    }
    for name in HEADERS {
        if header(&prefix.join("include/snt/c").join(name))? != header(&options.headers.join(name))?
        {
            return Err(format!("SDK C ABI header {name} differs from this crate"));
        }
    }
    if options.target.ends_with("linux-gnu") {
        let metadata = fs::read_to_string(prefix.join("lib/cmake/snt/snt-cxx-runtime.txt"))
            .map_err(|e| e.to_string())?;
        if metadata.lines().next() != Some(runtime) {
            return Err("SDK runtime metadata disagrees with its manifest".into());
        }
    }
    Ok(())
}

fn fetch(url: &str, path: &Path) -> Result<(), String> {
    // Rust opens native paths without losing Unicode characters to a child
    // program's argv encoding (notably Windows curl and tar under MSYS2).
    let file = fs::File::create(path).map_err(|e| e.to_string())?;
    let output = Command::new("curl")
        .args([
            "--fail",
            "--location",
            "--silent",
            "--show-error",
            "--connect-timeout",
            "5",
            "--max-time",
            "30",
        ])
        .arg(url)
        .stdout(file)
        .output()
        .map_err(|e| format!("curl is unavailable: {e}"))?;
    if !output.status.success() {
        return Err(format!(
            "SDK download failed: {}",
            String::from_utf8_lossy(&output.stderr).trim()
        ));
    }
    Ok(())
}

fn verify_checksum(archive: &Path, checksums: &Path, name: &str) -> Result<(), String> {
    let sums = fs::read_to_string(checksums).map_err(|e| e.to_string())?;
    let expected = sums
        .lines()
        .find_map(|line| {
            let mut words = line.split_whitespace();
            let hash = words.next()?;
            let filename = words.next()?;
            (filename.trim_start_matches('*') == name
                && hash.len() == 64
                && hash.bytes().all(|b| b.is_ascii_hexdigit()))
            .then_some(hash)
        })
        .ok_or_else(|| format!("no SHA-256 checksum for {name}"))?;
    let mut file = fs::File::open(archive).map_err(|e| e.to_string())?;
    let mut hash = Sha256::new();
    let mut buffer = [0; 65536];
    loop {
        let count = file.read(&mut buffer).map_err(|e| e.to_string())?;
        if count == 0 {
            break;
        }
        hash.update(&buffer[..count]);
    }
    if format!("{:x}", hash.finalize()) != expected.to_ascii_lowercase() {
        return Err("SDK SHA-256 checksum mismatch".into());
    }
    Ok(())
}

fn unpack(archive: &Path, destination: &Path, root: &str) -> Result<(), String> {
    // SDKs consist only of directories and regular files. Reject links and paths
    // outside the single package root before extracting into a new staging directory.
    let listing = Command::new("tar")
        .arg("-tzf")
        .arg("-")
        .stdin(fs::File::open(archive).map_err(|e| e.to_string())?)
        .output()
        .map_err(|e| e.to_string())?;
    if !listing.status.success() {
        return Err("cannot list SDK archive".into());
    }
    let names = std::str::from_utf8(&listing.stdout).map_err(|e| e.to_string())?;
    for name in names.lines() {
        if name.contains('\\') || name.contains(':') {
            return Err("unsafe SDK archive path".into());
        }
        let mut components = Path::new(name).components();
        if components.next() != Some(Component::Normal(root.as_ref()))
            || components.any(|part| !matches!(part, Component::Normal(_)))
        {
            return Err("unsafe SDK archive path".into());
        }
    }
    let listing = Command::new("tar")
        .arg("-tvzf")
        .arg("-")
        .stdin(fs::File::open(archive).map_err(|e| e.to_string())?)
        .output()
        .map_err(|e| e.to_string())?;
    if !listing.status.success()
        || !listing
            .stdout
            .split(|b| *b == b'\n')
            .filter(|l| !l.is_empty())
            .all(|l| matches!(l[0], b'-' | b'd'))
    {
        return Err("SDK archive contains links or unsupported entries".into());
    }
    fs::create_dir(destination).map_err(|e| e.to_string())?;
    let output = Command::new("tar")
        .arg("-xzf")
        .arg("-")
        .arg("--strip-components=1")
        .stdin(fs::File::open(archive).map_err(|e| e.to_string())?)
        .current_dir(destination)
        .output()
        .map_err(|e| e.to_string())?;
    if !output.status.success() {
        return Err(format!(
            "SDK extraction failed: {}",
            String::from_utf8_lossy(&output.stderr)
        ));
    }
    Ok(())
}

struct Staging(PathBuf);
impl Drop for Staging {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

/// A verified cache hit needs no network. Missing or unusable SDKs return an
/// explanation to the caller, which may fall back to compiling native source.
pub fn obtain(options: &Options) -> Result<PathBuf, String> {
    let prefix = cache_key(options)?;
    if prefix.is_dir() {
        validate(&prefix, options)?;
        return Ok(prefix);
    }
    if options.offline {
        return Err("offline mode and no matching cached SDK".into());
    }
    let parent = prefix.parent().unwrap();
    fs::create_dir_all(parent).map_err(|e| e.to_string())?;
    let staging_path = parent.join(format!(
        ".download-{}-{}",
        std::process::id(),
        SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map_err(|e| e.to_string())?
            .as_nanos()
    ));
    fs::create_dir(&staging_path).map_err(|e| e.to_string())?;
    let stage = Staging(staging_path);
    let name = format!("snt3-sdk-v{}-{}", options.version, options.target);
    let filename = format!("{name}.tar.gz");
    let archive = stage.0.join(&filename);
    let checksums = stage.0.join("SHA256SUMS");
    let url = format!(
        "{}/v{}",
        options.base_url.trim_end_matches('/'),
        options.version
    );
    if fetch(&format!("{url}/{filename}.sha256"), &checksums).is_err() {
        fetch(&format!("{url}/SHA256SUMS"), &checksums)?;
    }
    fetch(&format!("{url}/{filename}"), &archive)?;
    verify_checksum(&archive, &checksums, &filename)?;
    let unpacked = stage.0.join("unpacked");
    unpack(&archive, &unpacked, &name)?;
    validate(&unpacked, options)?;
    match fs::rename(&unpacked, &prefix) {
        Ok(()) => {}
        Err(_) if prefix.is_dir() => validate(&prefix, options)?, // Another Cargo build completed first.
        Err(error) => return Err(error.to_string()),
    }
    Ok(prefix)
}
