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

- Linux: system `libhdf5-dev`
- macOS: Homebrew `hdf5`
- Windows MSVC: `vcpkg install hdf5:x64-windows`
- Windows GNU: MSYS2 UCRT64 `mingw-w64-ucrt-x86_64-hdf5`

The SDK is built with the same minimal CMake configuration as the Rust crate:
C ABI, MAT, and API enabled; executables, reports, Python bindings, and tests
disabled.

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

## Rust

Point `scinumtools3-sys` at the unpacked SDK:

```sh
export SNT3_PREFIX=/path/to/snt3-sdk-<tag>-<target>
cargo build
```

This skips the bundled CMake build. On Windows MSVC, HDF5 is not discovered
through `pkg-config`; set `SNT3_HDF5_LIB_DIR` to the directory containing
`hdf5.lib` and, if the library name differs, `SNT3_HDF5_LIB_NAME`.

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
  -DENABLE_SNT_REPORT=OFF \
  -DENABLE_MAT=ON \
  -DENABLE_API=ON
cmake --build build-sdk --target snt-c --parallel 4
cmake --install build-sdk

packaging/native-sdk/package.sh \
  /tmp/snt3-sdk v0.11.1 x86_64-unknown-linux-gnu gcc system \
  dist LICENSE
```

The release workflow is `.github/workflows/release-native-sdk.yml`. It runs
when a release is published, or manually for an existing non-draft release
tag that already contains this packaging helper.
