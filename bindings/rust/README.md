# Rust binding

This Cargo workspace contains the raw `scinumtools3-sys` C ABI declarations
and the safe `scinumtools3` API. The Rust layer owns native handles and
translates errors; SNT3's C++ core parses and evaluates DIPL and reads/writes
DIPH5.

The safe crate mirrors native modules and core type names:
`scinumtools3::puq::Quantity`, `mat::{Element, Substance, Material}`,
and `dip::{DIP, Environment, Cursor, ValueNode}`. Rust uses `new`,
`Result`/`?`, and ownership. `DIP::parse(self)` returns an `Environment`;
the previous flat `Project` API is retained for compatibility.

For a local source build:

```sh
cmake -S . -B build-rust -DENABLE_BINDING_C=ON \
  -DENABLE_BINDING_PYTHON=OFF -DENABLE_UNIT_TESTS=OFF \
  -DENABLE_EXEC_APPS=OFF -DENABLE_EXEC_EXAMPLES=OFF \
  -DENABLE_SNT_REPORT=OFF
cmake --build build-rust --target snt-c
SNT3_BUILD_DIR="$PWD/build-rust" cargo test --manifest-path bindings/rust/Cargo.toml
```

Without an explicit `SNT3_PREFIX` or `SNT3_BUILD_DIR`, Cargo first reuses or
downloads the compatible native SDK for the exact crate version and target.
It verifies checksums, manifest, and C ABI headers and caches the SDK across
projects. The SDK supplies the HDF5-independent native archives; Cargo builds
only the DIP HDF5 adapter against the host HDF5. Bundled source compilation is
the fallback when no compatible SDK is available. HDF5 development libraries
are required in all modes. Same-host SDK use and source builds also require
CMake and a C++17 compiler; cross-compiling uses the target SDK adapter and
requires matching target HDF5. Set `SNT3_USE_SOURCE=1` when testing native
changes in this checkout. See the [sys crate setup](scinumtools3-sys/README.md)
for offline mode, cache location, mirrors, and HDF5 discovery.

Run `python3 bindings/rust/scinumtools3-sys/prepare_vendor.py` and then set
`SNT3_USE_BUNDLED=1` for `cargo test` to exercise the packaged native snapshot
instead of the live checkout.

When a GitHub release is published, the release workflow checks out its tag,
checks the tag against `CODE_VERSION` in `settings.env`, and publishes the
crates with that version. For a manual run, enter an existing published release
tag in Actions. The workflow builds the Rust binding and native libraries from
the current `main` branch, then assigns the entered tag's version to all three
crates. This permits publishing crates for an earlier release tag from newer
source. In either mode, it updates the Cargo versions and lockfile in its
checkout, runs the Rust tests, and publishes `scinumtools3-sys`,
`scinumtools3`, then `scinumtools3-build` in dependency order. Before
publishing, it snapshots the native source into the sys crate and verifies
that the packaged crate builds without an external SNT3 installation.
Configure the repository secret
`CRATES_IO_TOKEN` with a crates.io API token authorized to publish all three
crates. For an initial publication, use a token that can create the crates;
later tokens may be scoped to the existing crates.

The published crates use the selected release version even if the Cargo
manifests in the source still have the previous version. Run
`python3 bindings/rust/sync_version.py --write` only if you want local
Cargo metadata to reflect a new SNT3 version before release.

The native installation must include the bulk array C ABI functions added
with this binding; the original SNT3 0.10.0 libraries do not include them.
A crate published manually as 0.10.0 from newer `main` source needs the
newer native C ABI, despite its 0.10.0 crate version. The system SNT3 C ABI
remains experimental.
