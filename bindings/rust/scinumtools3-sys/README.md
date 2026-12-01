# scinumtools3-sys

Raw declarations for the SNT3 C ABI. Use `scinumtools3` for the safe Rust API.

Starting with the next release, the crate includes the native SNT3 source and
builds it automatically with CMake. Users do not need to install SNT3
separately. A C++17 compiler, CMake, and HDF5 development libraries are still
required. HDF5 is linked
through `pkg-config`, or through `SNT3_HDF5_LIB_DIR` and
`SNT3_HDF5_LIB_NAME`.

To reuse an existing native installation, set `SNT3_PREFIX` to its install
prefix. For a source checkout, `SNT3_BUILD_DIR` can point to a CMake
build directory containing `lib/libsnt-*.a` and
`bindings/c/libsnt-c.a`. These settings skip the bundled build.
Prebuilt native SDK archives are attached to SNT3 GitHub releases as
`snt3-sdk-<tag>-<target>.tar.gz`; unpack one and set `SNT3_PREFIX` to the
unpacked directory.
On Linux, the CMake build records whether the native libraries use
`libstdc++` or `libc++` and where the compiler finds that runtime. Cargo
uses the same linker settings. For an older installation without this
metadata, set `SNT3_CXX_STDLIB=stdc++` or `SNT3_CXX_STDLIB=c++` to match its
compiler. If the runtime is outside standard library paths, also set
`SNT3_CXX_LIB_DIR` to its directory.
Windows GNU builds link `libstdc++` automatically; callers do not need to add
`-lstdc++` through `RUSTFLAGS`.
The bundled CMake build uses Cargo's requested parallelism, capped at four
compiler jobs to limit memory use. Set `SNT3_BUILD_JOBS` to a positive integer
to override the cap. Reusing an installed native library with `SNT3_PREFIX`
still avoids the native build entirely.

Set `SNT3_USE_BUNDLED=1` to test the crate's packaged native snapshot from a
source checkout. Normal checkout builds use the live source tree.

Use a native SNT3 build that includes the bulk array C ABI functions in
`snt/c/dip.h`; earlier 0.10.0 binaries lack these symbols.
