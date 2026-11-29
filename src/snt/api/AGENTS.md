# API implementation instructions

Follow the command-object contract in `include/snt/api/AGENTS.md`.

- Keep each public declaration and implementation aligned: constructors and
  `argument_*()` methods configure state, and `execute()` performs the work.
- Keep the same lifecycle in PUQ, DIP, MAT, and future `snt::api` modules.
- Do not introduce free-function aliases for operations that should be command
  objects.
- When an API command changes, update every caller and binding that shares it:
  CLI, REST, MCP, C ABI, Python, WebAssembly, tests, and documentation.
