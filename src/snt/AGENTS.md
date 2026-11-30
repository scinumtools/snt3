# C++ source portability instructions

These rules apply to `src/snt` and its subdirectories. Nested `AGENTS.md`
files add module-specific rules without weakening this path contract.

## Treat filesystem paths as UTF-8 text at boundaries

- Keep `std::filesystem::path` for filesystem operations, traversal, and
  comparison. Convert to text only at serialization, API, diagnostic, or
  metadata boundaries.
- Use `snt::core::path_to_utf8()` and
  `snt::core::generic_path_to_utf8()` from `src/snt/core/path.h` when text is
  required. Use `snt::core::path_from_utf8()` when constructing a path from
  DIPL, JSON, HDF5, CLI, or C ABI text.
- Never use `path::string()` or `path::generic_string()` for stored paths,
  project metadata, diagnostics, JSON, HDF5 attributes, or API responses.
  On Windows these convert through the active ANSI code page and throw for
  names containing characters such as Greek, CJK, or emoji.
- Never construct a path implicitly from UTF-8 text with
  `std::filesystem::path(value)`. On Windows use `u8path()` through
  `path_from_utf8()` instead.
- APIs that accept only `const char*` for a filename, including HDF5 calls,
  must receive UTF-8 bytes from `path_to_utf8()` and must be exercised on
  Windows MSVC as well as Windows GNU and Unix.

## Regression coverage

- Path-sensitive changes require tests containing spaces and non-ASCII
  directory and filename components.
- Cover canonical paths, relative project imports, formatting, and DIPH5
  save/load where those entry points are affected.
- Do not paper over Windows failures by stripping `\\?\` prefixes or by
  passing native narrow paths through ANSI APIs. Fix the UTF-8 boundary.
