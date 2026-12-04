# Rust native-build portability

Follow the repository Windows rules and `bindings/AGENTS.md`. These rules
cover the safe crate, C ABI/sys crate, build helper, SDK handling, and tests.

## Paths and generated code

- Keep paths as `Path`/`PathBuf` and environment paths as `OsString` where
  possible. Pass `Command` arguments individually; do not construct shell
  commands or strip `\\?\` from canonical paths to work around an FFI bug.
- C ABI path strings are UTF-8. Keep the corresponding C++ boundary conversion
  through the native UTF-8 path helpers; Rust-side conversion alone did not fix
  Windows formatting, imports, and DIPH5 save/load.
- In SDK download/archive code, open files in Rust and attach them as process
  stdin/stdout; use `Command::current_dir()` for extraction/staging. Windows
  and MSYS2 can select tools with incompatible Unicode filename handling.
  Preserve the `snt sdk μ ...` test paths and checksum/archive validation.
- Escape generated `include!()` filenames as Rust string literals, as the
  existing build-helper tests do with debug string formatting. Interpolating
  `Path::display()` inside quotes leaves Windows backslashes unescaped.
- Use `std::env::consts::EXE_SUFFIX` for generated test executables. Negative
  compilation tests must assert the intended rustc diagnostic, not merely a
  failure that could have come from a malformed include path.
- Temporary fixture names need a per-process counter or similarly reliable
  uniqueness in addition to PID/time; parallel tests have collided on Windows.
- Run Rust tests with their default parallel scheduling. A diagnostic run with
  `--test-threads=1` is not sufficient validation: it previously hid shared
  native unit-system state that caused wrong units and a macOS crash in CI.

## Toolchains, linking, and build modes

- Keep Windows MSVC and GNU/UCRT64 as separate supported configurations. Match
  Rust's target, native compiler, HDF5 installation, SDK target/runtime, and
  dependency triplet. Do not substitute vcpkg MSVC libraries into a GNU build.
- GNU/UCRT64 uses its GCC toolchain and `stdc++`; MSVC does not use that link
  setting. Preserve native C++ runtime metadata and target-specific library
  selection instead of assuming every platform uses Linux's runtime.
- Preserve static-library dependency order in `scinumtools3-sys/build.rs`:
  callers precede their dependencies. In particular, DIP now depends on MAT
  when enabled, so the HDF5 adapter (`snt-dip` or `snt-dip-hdf5`),
  `snt-dip-base`, and `snt-mat` must remain in that order on the manual link
  line. `snt-dip-base` contains the HDF5-independent DIP implementation.
- When a same-host SDK is selected, `build.rs` must rebuild `snt-dip-hdf5`
  from the adapter sources against the host HDF5 and must not link the SDK's
  prebuilt `snt-dip` archive. An explicit `SNT3_PREFIX` containing
  `SDK_MANIFEST.json` follows the same rule. Cross-compiling, and ordinary
  local install prefixes without that manifest, may use a supplied prebuilt
  adapter, with the caller or target SDK responsible for matching HDF5.
- Preserve SDK-first selection and the bundled-source fallback. Changes to SDK
  or packaging logic must exercise cache reuse and the actual bundled build;
  `SNT3_USE_BUNDLED=1` must not silently use the checkout. Cross-compiling source
  requires appropriate target support, not host-native library substitution.
- When checking changes against an existing local native build, use
  `SNT3_BUILD_DIR` to avoid unrelated downloads/rebuilds. This does not replace
  the source and bundled coverage in the Windows CI jobs.

References: `8e3cd237` (generated Rust paths, executable suffixes, diagnostics),
`062f40a1` (temporary collisions), `87565c66` (GNU/UCRT64 runtime and bundled
tests), `c55d6a61` (C ABI UTF-8 boundary), and `bc814189` (SDK-first builds).
