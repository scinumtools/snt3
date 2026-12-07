# SNT3 native SDK

The native SDK is a relocatable install prefix containing the SNT3 C ABI,
static libraries, headers, and the exported CMake package. It is attached to
each GitHub release as:

```text
snt3-sdk-<tag>-<target>.tar.gz
snt3-sdk-<tag>-<target>.tar.gz.sha256
```

Targets are `x86_64-unknown-linux-gnu`, `aarch64-apple-darwin`,
`x86_64-pc-windows-msvc`, and `x86_64-pc-windows-gnu`.

## Requirements

The SDK does not bundle HDF5. Consumers need HDF5 C development libraries
that are ABI-compatible with the provider recorded in `SDK_MANIFEST.json`:

- Linux: system `libhdf5-dev` or an equivalent manylinux-compatible HDF5
- macOS: Homebrew `hdf5`
- Windows MSVC: `vcpkg install hdf5:x64-windows`
- Windows GNU: MSYS2 UCRT64 `mingw-w64-ucrt-x86_64-hdf5`

The DIP implementation is split into the HDF5-free `snt-dip` core and the
optional `snt-dip-hdf5` adapter. Consumers that parse DIPL can link `snt-dip`
alone; snapshot loading, DIPH5 comparison, adapters with snapshots, and the C
ABI additionally link `snt-dip-hdf5`. Rust builds reuse the SDK's `snt-dip` and
other archives but compile their own HDF5 adapter against the host HDF5, so the
precompiled adapter is never linked across HDF5 versions on same-host builds.
Cross-compiling uses the SDK adapter and requires matching target HDF5. This
also applies when the unpacked SDK is supplied through `SNT3_PREFIX`; ordinary
local install prefixes without `SDK_MANIFEST.json` are used as supplied.

The release SDK enables the C ABI, MAT, API, and DIP reports. Executables,
Python bindings, and tests are disabled. It uses the platform HDF5 provider
listed above rather than bundling HDF5. The Linux SDK is built inside
`manylinux_2_28` so it can be reused by the wheel build.

## CMake

```sh
export SNT3_PREFIX=/path/to/snt3-sdk-<tag>-<target>
cmake -S . -B build -DCMAKE_PREFIX_PATH="$SNT3_PREFIX"
cmake --build build
```

```cmake
find_package(snt CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE snt-c)
```

## Python bindings

Set `SNT3_PREBUILT_PREFIX` (or `-DSNT3_PREBUILT_PREFIX=...`) to reuse an
unpacked SDK while building only the Python extension. This mode requires the
Python binding and DIP reports, and disables the C ABI, executables, and tests:

```sh
export SNT3_PREBUILT_PREFIX=/path/to/snt3-sdk-<tag>-<target>
cmake -S . -B build-python -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DENABLE_BINDING_PYTHON=ON \
  -DENABLE_BINDING_C=OFF \
  -DENABLE_UNIT_TESTS=OFF \
  -DENABLE_EXEC_APPS=OFF \
  -DENABLE_EXEC_EXAMPLES=OFF \
  -DENABLE_EXEC_BENCHMARKS=OFF \
  -DENABLE_SNT_REPORT=ON
cmake --build build-python --target _snt --parallel 4
```

The wheel workflow unpacks the release SDK for its platform and reuses it for
every CPython version, instead of rebuilding the full native library stack 15
times.

## Rust

Point `scinumtools3-sys` at the unpacked SDK:

```sh
export SNT3_PREFIX=/path/to/snt3-sdk-<tag>-<target>
cargo build
```

This skips rebuilding the HDF5-independent native stack, but `scinumtools3-sys`
still compiles the small HDF5 adapter with CMake against the host HDF5. On
Windows MSVC, point `HDF5_ROOT` or `CMAKE_PREFIX_PATH` at the HDF5 installation
so CMake can find `hdf5.lib` and its headers. `SNT3_HDF5_LIB_DIR` and
`SNT3_HDF5_LIB_NAME` remain the fallback for ordinary install prefixes that do
not contain `SDK_MANIFEST.json`.

## Building an SDK locally

```sh
cmake -S . -B build-sdk -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/tmp/snt3-sdk \
  -DCMAKE_INSTALL_LIBDIR=lib \
  -DENABLE_BINDING_C=ON \
  -DENABLE_BINDING_PYTHON=OFF \
  -DENABLE_UNIT_TESTS=OFF \
  -DENABLE_EXEC_APPS=OFF \
  -DENABLE_EXEC_EXAMPLES=OFF \
  -DENABLE_EXEC_BENCHMARKS=OFF \
  -DENABLE_SNT_REPORT=ON \
  -DENABLE_MAT=ON \
  -DENABLE_API=ON
cmake --build build-sdk --target snt-c --parallel 4
cmake --install build-sdk

packaging/native-sdk/package.sh \
  /tmp/snt3-sdk x86_64-unknown-linux-gnu gcc system \
  dist LICENSE
```

The archive name and manifest version come directly from `CODE_VERSION` in
`settings.env`. The older explicit release-tag argument remains accepted as a
consistency check and must match that version. Set `SNT3_SETTINGS_FILE` when
using a packaging helper from another checkout; release workflows point it at
the settings belonging to the source they built.

The release workflow is `.github/workflows/release.yml`. It runs manually for
an existing draft release; the reusable SDK build is
`.github/workflows/_native-sdk.yml`. Packaging uses the helper from the workflow
commit, with a fallback to the tagged source. This lets packaging fixes apply
to an existing release tag without changing the native source being released.
The helper verifies the resulting archive before producing its checksum.

`build-sdk.yml` runs the same reusable SDK build manually. Other workflows can
call `_native-sdk.yml` directly and consume its `linux_x86_64`, `macos_arm64`,
`windows_msvc`, or `windows_gnu` artifact outputs. The Python wheel workflow
requires the Linux, macOS, and Windows SDK artifacts, and the crate workflow
uses the Linux artifact while retaining a source-build fallback.
