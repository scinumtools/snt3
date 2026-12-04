use std::{
    env, fs,
    path::{Path, PathBuf},
    process::Command,
};

#[path = "build_support/sdk.rs"]
mod sdk;

fn env_flag(name: &str) -> bool {
    env::var(name).is_ok_and(|value| !matches!(value.as_str(), "" | "0" | "false" | "no"))
}

fn run(command: &mut Command) {
    let status = command
        .status()
        .expect("Failed to run CMake; install CMake to build SNT3");
    assert!(status.success(), "Native SNT3 build failed with {status}");
}

fn native_build_jobs() -> String {
    if let Ok(value) = env::var("SNT3_BUILD_JOBS") {
        let jobs = value
            .parse::<usize>()
            .expect("SNT3_BUILD_JOBS must be a positive integer");
        assert!(jobs > 0, "SNT3_BUILD_JOBS must be a positive integer");
        return jobs.to_string();
    }
    // Cargo supplies NUM_JOBS; cap the independent CMake build to avoid
    // exhausting memory while other Cargo jobs are active.
    env::var("NUM_JOBS")
        .ok()
        .and_then(|value| value.parse::<usize>().ok())
        .filter(|jobs| *jobs > 0)
        .unwrap_or(2)
        .min(4)
        .to_string()
}

fn native_source() -> (PathBuf, &'static str) {
    let package = PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap());
    let bundled = package.join("vendor/snt3");
    let checkout = package.ancestors().nth(3).unwrap().to_path_buf();
    // In the repo, use live sources unless a packaging check requests the snapshot.
    // A downloaded crate always uses its bundled snapshot.
    if !env_flag("SNT3_USE_BUNDLED") && checkout.join("CMakeLists.txt").is_file() {
        (checkout, "snt3-checkout-build")
    } else if bundled.join("CMakeLists.txt").is_file() {
        (bundled, "snt3-bundled-build")
    } else {
        panic!("SNT3 source is missing from the crate; set SNT3_PREFIX or SNT3_BUILD_DIR");
    }
}

fn build_native() -> PathBuf {
    let (source, build_name) = native_source();
    if env::var("HOST").ok() != env::var("TARGET").ok() {
        panic!("Cross-compiling bundled SNT3 requires SNT3_PREFIX or SNT3_BUILD_DIR");
    }
    // Watch source inputs, not the whole checkout: Cargo's own target/ lives there.
    for relative in [
        "CMakeLists.txt",
        "settings.env",
        "cmake",
        "src",
        "include",
        "bindings/c",
        "external/nlohmann",
    ] {
        println!("cargo:rerun-if-changed={}", source.join(relative).display());
    }
    let build = PathBuf::from(env::var_os("OUT_DIR").unwrap()).join(build_name);
    run(Command::new("cmake")
        .arg("-S")
        .arg(&source)
        .arg("-B")
        .arg(&build)
        .arg("-DCMAKE_BUILD_TYPE=Release")
        .arg("-DENABLE_BINDING_C=ON")
        .arg("-DENABLE_BINDING_PYTHON=OFF")
        .arg("-DENABLE_UNIT_TESTS=OFF")
        .arg("-DENABLE_EXEC_APPS=OFF")
        .arg("-DENABLE_EXEC_EXAMPLES=OFF")
        .arg("-DENABLE_EXEC_BENCHMARKS=OFF")
        .arg("-DENABLE_SNT_REPORT=OFF")
        .arg("-DENABLE_MAT=ON")
        .arg("-DENABLE_API=ON"));
    run(Command::new("cmake")
        .arg("--build")
        .arg(&build)
        .arg("--config")
        .arg("Release")
        .arg("--target")
        .arg("snt-c")
        .arg("--parallel")
        .arg(native_build_jobs()));
    build
}

struct DipAdapterBuild {
    library_dir: PathBuf,
    hdf5_link: PathBuf,
}

fn build_dip_adapter(source: &Path, build_name: &str) -> DipAdapterBuild {
    let package = PathBuf::from(env::var_os("CARGO_MANIFEST_DIR").unwrap());
    let cmake_source = package.join("cmake/dip-adapter");
    let build = PathBuf::from(env::var_os("OUT_DIR").unwrap())
        .join(format!("snt3-dip-adapter-{build_name}"));
    for path in [
        cmake_source.join("CMakeLists.txt"),
        source.join("cmake/snt-dip-hdf5.cmake"),
        source.join("src"),
        source.join("include"),
    ] {
        println!("cargo:rerun-if-changed={}", path.display());
    }
    run(Command::new("cmake")
        .arg("-S")
        .arg(&cmake_source)
        .arg("-B")
        .arg(&build)
        .arg("-DCMAKE_BUILD_TYPE=Release")
        .arg(format!("-DSNT3_SOURCE_DIR={}", source.display()))
        .arg(format!(
            "-DSNT3_CODE_VERSION={}",
            env::var("CARGO_PKG_VERSION").unwrap()
        )));
    run(Command::new("cmake")
        .arg("--build")
        .arg(&build)
        .arg("--config")
        .arg("Release")
        .arg("--target")
        .arg("snt-dip-hdf5")
        .arg("--parallel")
        .arg(native_build_jobs()));
    let filename = if env::var("CARGO_CFG_TARGET_ENV").as_deref() == Ok("msvc") {
        "snt-dip-hdf5.lib"
    } else {
        "libsnt-dip-hdf5.a"
    };
    for directory in [
        build.join("lib"),
        build.join("lib/Release"),
        build.join("Release"),
        build.clone(),
    ] {
        if directory.join(filename).is_file() {
            return DipAdapterBuild {
                library_dir: directory,
                hdf5_link: build.join("hdf5-link.txt"),
            };
        }
    }
    panic!(
        "SNT3 HDF5 adapter build did not produce {filename} under {}",
        build.display()
    );
}

enum NativeLocation {
    Build(PathBuf),
    Prefix(PathBuf),
    Sdk {
        prefix: PathBuf,
        adapter: DipAdapterBuild,
    },
}

fn select_native() -> NativeLocation {
    if let Some(build) = env::var_os("SNT3_BUILD_DIR") {
        return NativeLocation::Build(build.into());
    }
    if let Some(prefix) = env::var_os("SNT3_PREFIX") {
        let prefix = PathBuf::from(prefix);
        if prefix.join("SDK_MANIFEST.json").is_file() {
            if env::var("HOST").ok() != env::var("TARGET").ok() {
                println!(
                    "cargo:warning=Cross-compiling with the SDK HDF5 adapter; target HDF5 must match it"
                );
                return NativeLocation::Prefix(prefix);
            }
            let (source, build_name) = native_source();
            let adapter = build_dip_adapter(&source, &build_name);
            return NativeLocation::Sdk { prefix, adapter };
        }
        return NativeLocation::Prefix(prefix);
    }
    if !env_flag("SNT3_USE_BUNDLED") && !env_flag("SNT3_USE_SOURCE") {
        let (source, build_name) = native_source();
        let headers = source.join("bindings/c/include/snt/c");
        for name in ["dip.h", "puq.h", "mat.h"] {
            println!("cargo:rerun-if-changed={}", headers.join(name).display());
        }
        let cargo_home = env::var_os("CARGO_HOME")
            .map(PathBuf::from)
            .or_else(|| {
                env::var_os("HOME")
                    .or_else(|| env::var_os("USERPROFILE"))
                    .map(|p| PathBuf::from(p).join(".cargo"))
            })
            .unwrap_or_else(|| PathBuf::from(env::var_os("OUT_DIR").unwrap()));
        let options = sdk::Options {
            version: env::var("CARGO_PKG_VERSION").unwrap(),
            target: env::var("TARGET").unwrap(),
            headers,
            cache: env::var_os("SNT3_SDK_CACHE")
                .map(PathBuf::from)
                .unwrap_or_else(|| cargo_home.join("snt3/sdk")),
            base_url: env::var("SNT3_SDK_BASE_URL")
                .unwrap_or_else(|_| "https://github.com/scinumtools/snt3/releases/download".into()),
            offline: env_flag("SNT3_SDK_OFFLINE") || env_flag("CARGO_NET_OFFLINE"),
        };
        match sdk::obtain(&options) {
            Ok(prefix) => {
                println!(
                    "cargo:warning=Using precompiled SNT3 SDK: {}",
                    prefix.display()
                );
                if env::var("HOST").ok() != env::var("TARGET").ok() {
                    println!(
                        "cargo:warning=Cross-compiling with the SDK HDF5 adapter; target HDF5 must match it"
                    );
                    return NativeLocation::Prefix(prefix);
                }
                let adapter = build_dip_adapter(&source, &build_name);
                return NativeLocation::Sdk { prefix, adapter };
            }
            Err(reason) => {
                println!("cargo:warning=SNT3 SDK unavailable ({reason}); building native source")
            }
        }
    }
    NativeLocation::Build(build_native())
}

fn library_name(path: &Path) -> Option<String> {
    let filename = path.file_name()?.to_str()?;
    let filename = filename.strip_prefix("lib").unwrap_or(filename);
    let name = filename.split('.').next()?;
    (!name.is_empty()).then(|| name.to_owned())
}

fn link_hdf5_from_cmake(path: &Path) -> bool {
    let Ok(contents) = fs::read_to_string(path) else {
        return false;
    };
    let mut linked = false;
    for line in contents
        .lines()
        .map(str::trim)
        .filter(|line| !line.is_empty())
    {
        if let Some(directory) = line.strip_prefix("libdir=") {
            if !directory.is_empty() {
                println!("cargo:rustc-link-search=native={directory}");
            }
        } else if let Some((kind, library)) = ["static_library=", "shared_library=", "library="]
            .iter()
            .find_map(|prefix| line.strip_prefix(prefix).map(|value| (*prefix, value)))
        {
            let library = Path::new(library);
            if let Some(directory) = library.parent().filter(|path| !path.as_os_str().is_empty()) {
                println!("cargo:rustc-link-search=native={}", directory.display());
            }
            if let Some(name) = library_name(library) {
                match kind {
                    "static_library=" => println!("cargo:rustc-link-lib=static={name}"),
                    "shared_library=" => println!("cargo:rustc-link-lib=dylib={name}"),
                    _ => println!("cargo:rustc-link-lib={name}"),
                }
                linked = true;
            }
        } else if let Some(name) = line.strip_prefix("name=") {
            if !name.is_empty() {
                println!("cargo:rustc-link-lib={name}");
                linked = true;
            }
        }
    }
    if !linked {
        println!(
            "cargo:warning=CMake did not record HDF5 link libraries in {}",
            path.display()
        );
    }
    linked
}

fn main() {
    for name in [
        "SNT3_PREFIX",
        "SNT3_BUILD_DIR",
        "SNT3_HDF5_LIB_DIR",
        "SNT3_HDF5_LIB_NAME",
        "SNT3_CXX_STDLIB",
        "SNT3_CXX_LIB_DIR",
        "SNT3_BUILD_JOBS",
        "SNT3_USE_BUNDLED",
        "SNT3_USE_SOURCE",
        "HDF5_DIR",
        "HDF5_ROOT",
        "CMAKE_PREFIX_PATH",
        "SNT3_SDK_CACHE",
        "SNT3_SDK_BASE_URL",
        "SNT3_SDK_OFFLINE",
        "CARGO_NET_OFFLINE",
        "CARGO_HOME",
    ] {
        println!("cargo:rerun-if-env-changed={name}");
    }
    if env::var_os("DOCS_RS").is_some() {
        return;
    }

    let (runtime_file, library_dirs, source_adapter, hdf5_link) = match select_native() {
        NativeLocation::Build(build) => {
            let dirs = ["bindings/c", "bindings/c/Release", "lib", "lib/Release"]
                .map(|relative| build.join(relative));
            (
                build.join("snt-cxx-runtime.txt"),
                dirs.to_vec(),
                false,
                None,
            )
        }
        NativeLocation::Prefix(prefix) => {
            let lib = if prefix.join("lib").is_dir() {
                prefix.join("lib")
            } else {
                prefix.join("lib64")
            };
            (
                lib.join("cmake/snt/snt-cxx-runtime.txt"),
                vec![lib],
                false,
                None,
            )
        }
        NativeLocation::Sdk { prefix, adapter } => {
            let lib = if prefix.join("lib").is_dir() {
                prefix.join("lib")
            } else {
                prefix.join("lib64")
            };
            (
                lib.join("cmake/snt/snt-cxx-runtime.txt"),
                vec![adapter.library_dir, lib],
                true,
                Some(adapter.hdf5_link),
            )
        }
    };
    for dir in &library_dirs {
        println!("cargo:rustc-link-search=native={}", dir.display());
    }
    if runtime_file.is_file() {
        println!("cargo:rerun-if-changed={}", runtime_file.display());
    }

    // snt-c is static, so the dependent archives must follow it on the link line.
    // With a precompiled SDK, the HDF5 adapter is rebuilt against the host HDF5;
    // the SDK's snt-dip archive is intentionally not linked.
    let mut libraries = vec!["snt-c", "snt-api"];
    libraries.push(if source_adapter {
        "snt-dip-hdf5"
    } else {
        "snt-dip"
    });
    libraries.extend([
        "snt-dip-base",
        "snt-mat",
        "snt-puq",
        "snt-val",
        "snt-exs",
        "snt-core",
    ]);
    for name in libraries {
        println!("cargo:rustc-link-lib=static={name}");
        // rustc bundles these archives into the sys rlib. Rebuild that rlib
        // after an explicit native build/prefix changes, not just Rust edits.
        let filename = if env::var("CARGO_CFG_TARGET_ENV").as_deref() == Ok("msvc") {
            format!("{name}.lib")
        } else {
            format!("lib{name}.a")
        };
        for dir in &library_dirs {
            let archive = dir.join(&filename);
            if archive.is_file() {
                println!("cargo:rerun-if-changed={}", archive.display());
            }
        }
    }
    let linked_from_cmake = hdf5_link
        .as_deref()
        .is_some_and(|path| link_hdf5_from_cmake(path));
    if !linked_from_cmake {
        if let Some(dir) = env::var_os("SNT3_HDF5_LIB_DIR") {
            println!(
                "cargo:rustc-link-search=native={}",
                PathBuf::from(dir).display()
            );
            println!(
                "cargo:rustc-link-lib={}",
                env::var("SNT3_HDF5_LIB_NAME").unwrap_or_else(|_| "hdf5".into())
            );
        } else {
            let result = Command::new("pkg-config")
                .args(["--libs", "hdf5"])
                .output()
                .expect("pkg-config is needed to find HDF5; set SNT3_HDF5_LIB_DIR to override it");
            assert!(result.status.success(), "pkg-config could not find HDF5");
            for flag in String::from_utf8_lossy(&result.stdout).split_whitespace() {
                if let Some(path) = flag.strip_prefix("-L") {
                    println!("cargo:rustc-link-search=native={path}");
                } else if let Some(name) = flag.strip_prefix("-l") {
                    println!("cargo:rustc-link-lib={name}");
                }
            }
        }
    }
    match env::var("CARGO_CFG_TARGET_OS").as_deref() {
        Ok("macos") => println!("cargo:rustc-link-lib=c++"),
        Ok("windows") if env::var("CARGO_CFG_TARGET_ENV").as_deref() == Ok("gnu") => {
            println!("cargo:rustc-link-lib=stdc++")
        }
        Ok("linux") => {
            let runtime_metadata = fs::read_to_string(&runtime_file).ok();
            if let Some(metadata) = &runtime_metadata {
                for directory in metadata.lines().skip(1) {
                    if PathBuf::from(directory).is_dir() {
                        println!("cargo:rustc-link-search=native={directory}");
                    }
                }
            }
            if let Some(directory) = env::var_os("SNT3_CXX_LIB_DIR") {
                println!(
                    "cargo:rustc-link-search=native={}",
                    PathBuf::from(directory).display()
                );
            }
            let runtime = env::var("SNT3_CXX_STDLIB").unwrap_or_else(|_| {
                runtime_metadata
                    .as_ref()
                    .and_then(|value| value.lines().next().map(str::to_owned))
                    .unwrap_or_else(|| {
                        println!(
                            "cargo:warning=No C++ runtime metadata at {}; assuming stdc++. Set SNT3_CXX_STDLIB if the native library uses libc++.",
                            runtime_file.display()
                        );
                        "stdc++".to_owned()
                    })
            });
            assert!(
                runtime == "stdc++" || runtime == "c++",
                "Unsupported C++ runtime {runtime:?}; expected stdc++ or c++"
            );
            println!("cargo:rustc-link-lib={runtime}");
        }
        _ => {}
    }
}
