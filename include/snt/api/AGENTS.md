# SNT application API instructions

These rules apply to the installed `snt::api` interface and to the matching
implementations and bindings used by the CLI, REST server, MCP server, C ABI,
Python, and WebAssembly clients.

## Use command objects

- Model each application operation as a class. Construct it with the primary
  input, configure optional behavior with `argument_*()` methods, and run it
  with `execute()`.
- Constructors and argument setters configure state only. They may validate
  values or invalidate cached derived state, but they must not perform the
  operation or publish output.
- `execute()` performs the operation. It must return an immutable result or a
  self-contained output value. Repeating `execute()` with unchanged arguments
  must produce the same result unless the command documents a deliberate side
  effect such as saving or generating a file.
- Keep result records as data types. Do not add command configuration or
  alternate execution entry points to result structs.
- Do not add free `evaluate_*()` or `run_*()` functions as a parallel command
  API. Free functions remain appropriate for data conversion, serialization,
  and other stateless utilities.
- When a command belongs to the installed `snt-api` surface, declare it under
  `include/snt/api`. Internal commands may remain under `src/snt/api`, but they
  must follow the same lifecycle.

## Naming and application adapters

- Prefix command classes with the module acronym, for example `PUQEval`,
  `DIPParse`, `MATElement`, `MATSubstance`, and `MATMaterial`.
- Name argument setters after the corresponding command-line option, such as
  `argument_natural()`, `argument_normalization()`, and
  `argument_mass_density()`.
- CLI, REST, MCP, language bindings, and web adapters must call the same
  `snt::api` command object. Do not duplicate evaluation logic in an adapter.
- Python bindings expose the command classes directly. Convenience helpers may
  cover data conversion or canonical naming, but not replace the command
  lifecycle with free evaluation functions.

## Errors and coverage

- Invalid command configuration raises `snt::api::ArgumentException` with a
  message, details, and a corrective suggestion.
- Requested functionality missing from the build raises
  `snt::api::MissingException`.
- Every command change updates its C++ tests, bindings, user-facing examples,
  and generated API documentation in the same change.
