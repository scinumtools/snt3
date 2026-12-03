# Binding API consistency

All bindings must resemble the structure of the original public C++ API in
`include/snt/`. Treat that API as the reference when adding or changing bindings.

- Preserve the module hierarchy, including `snt::dip`, `snt::mat`, and `snt::puq`,
  using the target language's corresponding module or namespace conventions.
- Preserve class and object names, method names, and the roles of constructors,
  methods, arguments, and return values wherever the target language permits.
- For C, express the same hierarchy and object roles through consistent prefixes,
  opaque handles, and functions corresponding to C++ constructors and methods.
- Allow differences required by language conventions, ownership, error handling,
  or ABI constraints, and document meaningful differences and missing coverage.
- Reuse the native implementation and existing binding machinery. Avoid separate
  binding-specific behavior or parallel APIs when the C++ abstraction fits.
- Keep examples and documentation consistent across languages, demonstrating
  corresponding operations with corresponding module and object names.

Preserve compatibility when aligning existing APIs; retain compatibility aliases
or wrappers where practical.
