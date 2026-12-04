# scinumtools3-sys

Raw declarations for the SNT3 C ABI. Use `scinumtools3` for the safe Rust API.

The crate first uses a compatible precompiled SDK for its exact release version
and Rust target. It reuses the SDK's HDF5-independent native archives and C ABI
headers, then rebuilds only the DIP HDF5 adapter against the host HDF5. It
reuses a verified cached SDK or downloads
`snt3-sdk-v<crate-version>-<target>.tar.gz` from the SNT3 GitHub release.
Downloads are checked against the release's SHA-256 checksum. The manifest,
target, runtime, static libraries, and C ABI headers must match before linking.
SDKs for other versions are never substituted. The shared cache lives under
`$CARGO_HOME/snt3/sdk` (normally `~/.cargo/snt3/sdk`), keyed by version, target,
and C ABI headers. Only complete, validated downloads enter the cache.

When a matching SDK is unavailable, the bundled native source is compiled
with CMake as a fallback. SDK use requires `curl` and `tar` for the first
download; a cache hit requires neither. Same-host SDK builds use CMake and a
C++17 compiler for the adapter; cross-compiling uses the target SDK adapter
instead. All modes require HDF5 development libraries. Same-host SDK builds use
CMake to discover HDF5, including `HDF5_ROOT` and `CMAKE_PREFIX_PATH`, and
record its complete link interface. Source and supplied-prefix builds use
`pkg-config`, or `SNT3_HDF5_LIB_DIR` and `SNT3_HDF5_LIB_NAME`, as the link
fallback.

To reuse an existing native installation, set `SNT3_PREFIX` to its install
prefix. For a source checkout, `SNT3_BUILD_DIR` can point to a CMake
build directory containing `lib/libsnt-*.a` and
`bindings/c/libsnt-c.a`. These settings skip the full bundled build.
Prebuilt native SDK archives are attached to SNT3 GitHub releases as
`snt3-sdk-<tag>-<target>.tar.gz`; unpack one and set `SNT3_PREFIX` to the
unpacked directory. A prefix containing `SDK_MANIFEST.json` uses the hybrid
SDK path and rebuilds the adapter against the host HDF5; an ordinary local
install without that manifest is used as supplied.

Selection order is `SNT3_BUILD_DIR`, `SNT3_PREFIX`, then the cached/downloaded
release SDK, and finally native source compilation. Explicit paths are honored
as supplied; the caller is responsible for matching their version and ABI.
Available SDK targets are Linux x86-64 GNU, macOS ARM64, and Windows x86-64
MSVC or GNU. Other targets fall back to source. Cross-compiling requires either
a matching SDK or an explicit target-native installation/build and target HDF5.

Additional controls:

- `SNT3_USE_SOURCE=1` skips SDK lookup and builds native source (the live tree
  when working in this repository).
- `SNT3_USE_BUNDLED=1` skips SDK lookup and forces the packaged source snapshot,
  including in a source checkout.
- `SNT3_SDK_CACHE` changes the shared SDK cache directory.
- `SNT3_SDK_BASE_URL` changes the release download root for a mirror, such as
  `https://mirror.example/snt3/releases/download`; local `file://` mirrors are
  supported. The root must contain `v<version>/<archive>` and its `.sha256`
  sidecar or `SHA256SUMS`.
- `SNT3_SDK_OFFLINE=1` disables downloads and uses a matching cached SDK or the
  source fallback. `CARGO_NET_OFFLINE=true` also disables SDK downloads.
  Cargo's command-line `--offline` alone does not control external build tools;
  use one of these environment settings when networking must be disabled.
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

For native development and CI, use `SNT3_USE_SOURCE=1` so local implementation
changes are tested rather than a release SDK. The packaged source fallback
remains available when an SDK cannot be downloaded or validated.

Use a native SNT3 build that includes the bulk array C ABI functions in
`snt/c/dip.h`; earlier 0.10.0 binaries lack these symbols.
