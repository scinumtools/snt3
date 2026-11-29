.. _api-limits:

Limits and compatibility
========================

The API module standardizes application-facing command flows; it does not
extend the capabilities of the modules underneath it.

- PUQ and most DIP commands return formatted text or JSON rather than native
  quantity, environment, or inspection objects. Use the native module APIs when
  the application needs typed in-memory results or operations outside the
  command surface.
- MAT commands return typed records, but they use the same MAT calculation and
  validation rules as the native library. The facade adds no second physics
  implementation.
- A command object is a request boundary, not a persistent environment. DIP
  persistence and comparison operate on explicit DIPH5 paths; loading cannot
  be combined with DIPL input arguments in the same parse command.
- Saving an environment overwrites an existing destination. Request and tag
  filters affect text output, not the complete environment written to DIPH5.
- MAT command support requires ``ENABLE_MAT``. DIP report support requires a
  build with report generation enabled, and PDF output requires a local TeX
  compiler.
- PUQ command headers and ``DIPParse`` are currently source-checkout
  interfaces under ``src/snt/api`` and are not installed. Their C++ examples
  need a matching checkout's ``src`` include directory. Installed applications
  can use native PUQ and DIP objects or the installed MAT command headers.
- The API module has no separate C ABI, Rust, or WebAssembly command facade.
  Those bindings expose their own module surfaces or use the native C++ API.

The canonical command pages above state the exact arguments and results. The
interface guides linked in the final section describe how those commands reach
Python applications, the CLI, REST, and MCP clients.
