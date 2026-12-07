# Windows portability

These instructions apply across the repository, including public headers,
native implementations, CLI applications, bindings, generators, tests, and CI.
They capture recurring Windows failures from this repository's history.

## Native code and generated C++

- Keep code compatible with the project's C++17 configuration and MSVC as well
  as GCC and Clang. Include the standard headers a translation unit actually
  uses; do not rely on another compiler's transitive includes or a test PCH.
- Preserve MSVC's `/utf-8` compilation flag. It controls source encoding, not
  runtime filename or command-line conversions.
- Protect code exposed to Windows headers from `min`/`max` macros: define
  `NOMINMAX` before including those headers, or use `(std::min)` and `(std::max)`
  where macros may already be defined.
- MSVC has crashed with C1001 on nested generic lambda visitors in templated
  MAT callback registration. Prefer the named getters and typed descriptors in
  `src/snt/dip/functions/mat.cpp` for that pattern. Simplify the triggering
  construct when diagnosing an internal compiler error; preserve its behavior
  and tests rather than disabling the feature on Windows.
- Generated embedded documentation must keep the byte-array representation in
  `apps/snt-dip/generate_dip_docs.py`. Large C++ string literals and combined
  initializers previously exceeded MSVC limits; splitting chapters into
  separate string literals alone did not resolve every failure.

## Paths, process arguments, and byte output

- Keep filesystem operations on `std::filesystem::path`. Decode UTF-8 text with
  `snt::core::path_from_utf8()` and encode path text with `path_to_utf8()` or
  `generic_path_to_utf8()` from `src/snt/core/path.h`. Do not send UTF-8 through
  implicit narrow path constructors or `path::string()` at API boundaries.
  See `src/snt/AGENTS.md` for the detailed contract.
- Preserve the Windows CLI's `wmain` entry point and explicit UTF-16 to UTF-8
  argument conversion. Fixing filesystem paths alone does not protect Unicode
  DIPL text passed as command-line input.
- A Unicode-capable parent process does not guarantee that an external tool
  decodes filename arguments correctly. With `curl`/`tar` and SDK archives,
  prefer native file handles for stdin/stdout and a native working directory
  over passing absolute Unicode filenames. Retain Unicode test directories.
- GNU tar can interpret a Windows drive-letter archive path as a remote host.
  Stream archives through stdin/stdout and use the shell's working directory
  instead of passing Windows-native paths to tar's archive or `-C` options.
- Use explicit UTF-8 encoding for Python text files. Quote subprocess
  arguments structurally, and escape filenames for the destination format
  when generating source code or JSON; path separator replacement is not
  source-language escaping.
- For exact bytes, use binary files and Windows binary stdout where needed
  (`_setmode(_fileno(stdout), _O_BINARY)`). This applies to formatter output,
  NUL-delimited records, and binary payloads; text mode can rewrite LF bytes.
- Normalize CRLF or path separators in tests only when the contract permits
  either representation. Byte-preserving output must be compared as bytes.
  Source hashes must use the bytes actually written to disk, not a string
  that may have undergone newline translation.

## Lifetimes, sizes, and regression tests

- Close streams and HDF5 objects before deleting, renaming, or replacing their
  files. Use scopes/RAII and release datasets, groups, and attributes as well as
  the file handle. Unix allowing removal of an open file is not portable.
- Keep fixed-width persisted integers separate from in-memory `size_t`.
  Read HDF5 data using the matching buffer type, range-check conversion with
  the existing checked-size helpers, and check products/additions before
  allocating buffers. Windows x86 must reject oversized data without truncation.
- Path-sensitive tests must include spaces and non-ASCII names, canonical
  paths, relative project imports, and affected save/load operations. Do not
  remove those cases or strip Windows extended-path prefixes to make CI pass.
- Use unique temporary names that remain unique under concurrent tests;
  timestamp resolution alone has caused collisions. Use bounded monotonic
  deadlines for process/service startup and contention rather than assuming
  a fixed number of short retries works on Windows.
- Probe the shell used by Bash integration tests. On Windows, `which("bash")`
  can find the WSL launcher even when no distribution exists; prefer Git Bash
  and verify it can execute a command before running native CLI shell tests.
- For relevant native/build changes, keep coverage in `ci-build.yml` for
  Windows MSVC x64 and x86, and in `ci-rust.yml` for Rust MSVC and GNU/UCRT64.
  A successful macOS/Linux check is not Windows verification. Run the affected
  local checks when Windows is unavailable and state which Windows checks
  remain pending; do not claim a new Windows run passed without its results.

## Historical references

- `7e4ed43c`, `c55d6a61`, `8a0a1caf`: UTF-8 native paths, C ABI paths, and wide CLI arguments.
- `ec4a144c`, `18ac741a`, `21cc97d0`, `b911287b`: generated literal limits, explicit includes, and Windows macros.
- `98639643`, `cf325c38`, `92b38473`: exact stdout bytes, newline handling, and hashing disk bytes.
- `5bc6a5c5`, `7b1f5695`, `5bf1cf50`: open-file cleanup, HDF5 lifetimes, and checked 32-bit sizes.
- `062f40a1`, `56393cd3`: temporary-name collisions and Windows process-startup timing.

The MAT C1001 and SDK Unicode child-process failures diagnosed in the Windows
jobs for commit `1d4d236e` also inform the callback and subprocess rules above.

# Function collection documentation

When adding or changing a DIPL function collection, update the shared collection
catalog in the Sphinx native guide. Follow the joint catalog and peer-section
structure required by `docs/AGENTS.md`.

# Sphinx feature matrices

The PUQ, MAT, DIP, API, EXS, and VAL landing-page feature matrices are generated
from `docs/source/_data/feature_matrix.json` by the `feature-matrix` directive.
The catalog is the source of truth: update it, including stable feature IDs,
descriptions, examples, and language/application interface links, in the same
change whenever implementation support changes. Do not hand-edit a rendered
matrix. The matrix is the landing page's interface reference, so these modules
do not also have a separate `Interfaces` section. Follow the full matrix rules
in `docs/AGENTS.md`.

# Language specification boundary

DIPL and PUEL specifications describe language syntax and semantics, with
implementation-neutral examples. Put particular implementation APIs, bindings,
build options, concrete function collections, and implementation limits in the
Sphinx documentation. Update a language specification when language rules change.
