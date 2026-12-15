# Command Line Interface for SciNumTools v3

`SNT` is the command-line interface for the `SciNumTools v3` scientific infrastructure platform.

It provides interface to:

PUQ — Physical Units & Quantities  
DIP — Dimensional Input Parameters  
MAT — Materials Properties

DIPL optional function collections are loaded explicitly for each parser or
command. Use `snt dip parse --functions materials -i file parameters.dip --print`
to enable the existing `mat_*` functions, or add `--functions materials` to
`snt report`. No optional collection is loaded by default. See the
[DIP guide](../../docs/source/modules/dip/basic-usage.rst) for binding APIs
and migration from automatic MAT registration.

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

The shared dispatcher, argument parser, help helpers, and integration-test
fixtures live in `apps/snt`. First-order command implementations live in sibling
folders: `snt-dip`, `snt-puq`, `snt-mat`, `snt-report`, `snt-update`, and
`snt-completion`, alongside the existing service and Hub folders. Each folder
registers its sources and command-specific build steps through its own
`CMakeLists.txt`; they all contribute to the same `snt` executable.

Extract HDF5 or NetCDF-4 structure as a DIPL data pattern with the existing
HDF5 dependency:

```bash
snt dip pattern extract observations.nc --format netcdf --output observations.dip
snt dip pattern extract results.h5 --include-values
snt dip pattern check results.h5 --pattern results.dip --json
```

Primitive patterns retain H5Jive's version-1 layout, including exact types/shapes,
`__attrs`, NetCDF `__dims`, and `= none` for omitted dataset values. Compound
and fixed-array types use reusable record schemas; metadata-only plans use
profile 2, while inline compound/fixed-array payloads use profile 3's dense
`__values list[...]` collections. Numeric variable-length payloads remain
metadata-only. All profile versions are supported by the checker.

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
