.. _dip-limits:

Limits and compatibility
========================

DIP evaluates a declarative DIPL model into an environment. Its limits come
from the language, the persistence format, and the boundary between evaluated
data and executable host code.

Model and evaluation limits
---------------------------

- DIP evaluates declarations and expressions; it does not model chemistry,
  phase behavior, or application-specific validation beyond the rules encoded
  in DIPL, schemas, and host callbacks.
- Overrides must target existing values or supported collection items and may
  be registered only once per target. The replacement must satisfy the target's
  type, units, dimensions, and constraints.
- Schemas are registered before evaluation and are applied through DIPL. A
  DIPH5 snapshot contains evaluated data, not a reusable schema registry.
- Registered value and node callbacks execute during parsing. Their executable
  bodies are host code and are not persisted in DIPH5.

Persistence and comparison limits
---------------------------------

- The current implementation reads and writes DIPH5 v3 only. DIPH5 v2 and older
  files are legacy formats and require an older reader for migration.
- A v3 archive requires recoverable source bytes. The portable resolved
  configuration fingerprint is unavailable for unsupported value types.
- Project registrations are available in a live environment but are not stored
  in a DIPH5 snapshot.
- Dependency graphs are recorded only when enabled. If graph capture is not
  available, inspection reports that the graph was not recorded rather than
  inferring dependencies.
- Preview requires stable source files and pure host callbacks across both
  evaluations. A DIPH5 snapshot can be described but cannot be used as a
  preview input.

Projects, bundles, and reports
------------------------------

- DIPfile paths are relative to the manifest or the declaring DIPL file. A
  browser project bundle is limited to UTF-8 text within the DIPfile directory;
  missing files, path traversal, and escaping symlinks are errors.
- Reports generated from DIPH5 contain only values and provenance retained in
  the snapshot. They cannot reconstruct unsaved source text, executable
  function bodies, reusable schema definitions, or empty containers without
  value descendants.
- PDF report generation requires a local TeX compiler. Report support may be
  disabled at build time with ``ENABLE_SNT_REPORT=OFF``.

Interface compatibility
-----------------------

The C++ implementation is canonical. The Python, C ABI, Rust,
WebAssembly/JavaScript, and command-line pages state their available
operations, ownership rules, and binding-specific omissions. See the :doc:`DIP
interfaces <index>` section for those pages.
