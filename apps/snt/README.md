# Command Line Interface for SciNumTools v3

`SNT` is the command-line interface for the `SciNumTools v3` scientific infrastructure platform.

It provides interface to:

PUQ — Physical Units & Quantities  
DIP — Dimensional Input Parameters  
MAT — Materials Properties

This executable is built together with the `SNT` library and provides the command-line interface implemented in the `src/snt/api` and `include/snt/api` directories.

## Example of use

``` bash
snt puq convert "12*statA" "A" -s ESU -S SI -Q "I"
# 4.00277e-9*A

snt dip parse \
    -i file parameters.dip \
    -r "?family.father" \
    --print
# father = 184 cm
```

For more help and examples use the following:

``` bash
snt -h
snt puq -h
snt dip -h
snt mat -h
snt mcp -h
snt update --help
```

Use `snt update` to upgrade an installation made by the CLI installer to the
latest stable release. `snt update --check` checks availability without
installing and also works for package-manager and source builds.

The optional [MCP adapter](../snt-mcp/README.md) exposes DIPL inspection,
override previews, exports, reports, and PUQ operations to AI clients through
`snt mcp`, using stdio or Streamable HTTP.

For configure-time build switches, use the [DIPL CMake integration](../../bindings/cmake/README.md).
The CLI's `--value` mode returns a single unitless scalar for scripts:

```bash
snt dip parse --input file config.dip --request build.python --value --type bool
```

Generate static parameters directly from a DIPL file (supported formats are
`cpp`, `c`, `fortran`, `rust`, `julia`, `json`, and `yaml`):

```bash
snt dip parse --input file config.dip --generate cpp parameters.hpp
```
