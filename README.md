[![Build](https://github.com/scinumtools/snt3/actions/workflows/ci-build.yml/badge.svg)](https://github.com/scinumtools/snt3/actions/workflows/ci-build.yml)
[![Rust](https://github.com/scinumtools/snt3/actions/workflows/ci-rust.yml/badge.svg)](https://github.com/scinumtools/snt3/actions/workflows/ci-rust.yml)
[![Coverage](https://github.com/scinumtools/snt3/actions/workflows/ci-coverage.yml/badge.svg)](https://github.com/scinumtools/snt3/actions/workflows/ci-coverage.yml)
[![Docs](https://github.com/scinumtools/snt3/actions/workflows/ci-docs.yml/badge.svg)](https://github.com/scinumtools/snt3/actions/workflows/ci-docs.yml)

[![GitHub release](https://img.shields.io/github/v/release/scinumtools/snt3?include_prereleases)](https://github.com/scinumtools/snt3/releases)
[![Codecov](https://img.shields.io/codecov/c/github/scinumtools/snt3?color=7B61A8)](https://codecov.io/github/scinumtools/snt3)
[![License: MIT](https://img.shields.io/badge/License-MIT-yellow.svg)](LICENSE)
![C++17](https://img.shields.io/badge/C%2B%2B-17-00897B.svg?logo=c%2B%2B&logoColor=white)
![Compilers](https://img.shields.io/badge/Compilers-GCC%2011%2B%20%7C%20Clang%2015%2B%20%7C%20MSVC%202022-00897B)
[![Documentation](https://img.shields.io/badge/docs-online-blue)](https://scinumtools.github.io/snt3/)

# Scientific Numerical Tools v3 `{?SNT3}`

**Physical quantities, material calculations, and validated parameters for scientific software.**

*Focus on your science. Leave the parameter plumbing to SciNumTools.*

SNT3 is a C++17 toolkit for keeping units, types, constraints, dependencies,
and provenance together. Define a parameter model once, then use its evaluated
values from your application, scripts, build system, or interactive tools.

[Quick example](#quick-example) · [Installation](#installation) ·
[Documentation](https://scinumtools.github.io/snt3/) ·
[Examples](https://scinumtools.github.io/snt3/examples/index.html) ·
[Benchmarks](https://github.com/scinumtools/snt-bench)

Its common formats connect the ecosystem:

- **[PUEL](https://scinumtools.github.io/snt3/puel/index.html)** describes physical quantities, units, and uncertainties.
- **[DIPL](https://scinumtools.github.io/snt3/dipl/index.html)** describes typed parameters, relationships, and validation rules.
- **[DIPH5](https://scinumtools.github.io/snt3/diph5/index.html)** preserves evaluated parameters, source text, provenance, and optional experiment records and results in HDF5.

[![SciNumTools architecture: scientific parameter models connect to the C++ core, DIPH5 archives, language bindings, and application interfaces.](docs/img/snt-schema-readme-v14/diagram.png)](https://scinumtools.github.io/snt3/modules/index.html)

## Main modules

| Module | What it provides |
|--------|------------------|
| **[PUQ](https://scinumtools.github.io/snt3/modules/puq/index.html)** | Physical quantities, dimensional arithmetic, unit conversion, uncertainties, and arrays. |
| **[MAT](https://scinumtools.github.io/snt3/modules/mat/index.html)** | Elements, chemical formulas, mixtures, and dimensional material properties. |
| **[DIP](https://scinumtools.github.io/snt3/modules/dip/index.html)** | Typed parameter models with units, schemas, constraints, expressions, overrides, and provenance. |

**Other modules:**

- **[EXS](https://scinumtools.github.io/snt3/modules/exs/index.html)** — extensible expressions with custom types, operators, and named functions.
- **[VAL](https://scinumtools.github.io/snt3/modules/val/index.html)** — typed scalars and multidimensional arrays, arithmetic, and casting.
- **[CORE](https://scinumtools.github.io/snt3/modules/core/index.html)** — shared types, formatting, and diagnostics.
- **[API](https://scinumtools.github.io/snt3/modules/api/index.html)** — application commands shared by the CLI and services.

## Supported languages

| Language | Integration |
|----------|-------------|
| **[C++17](https://scinumtools.github.io/snt3/api/index.html)** | Native module APIs and CMake targets. |
| **[Python](https://scinumtools.github.io/snt3/modules/dip/interfaces/python.html)** | PUQ, MAT, and DIP objects, NumPy arrays, and the application API. |
| **[C](https://scinumtools.github.io/snt3/modules/dip/interfaces/c.html)** | Experimental PUQ, MAT, and DIP bindings with opaque handles. |
| **[Rust](https://scinumtools.github.io/snt3/modules/dip/interfaces/rust.html)** | Safe PUQ, MAT, and DIP APIs over the C ABI, plus build-time parameter generation. |
| **[JavaScript / WebAssembly](https://scinumtools.github.io/snt3/integrations/web.html)** | Browser-side DIPL parsing and inspection, PUQ conversion, and MAT calculations. |

[Static parameter generation](https://scinumtools.github.io/snt3/modules/dip/generation.html)
also produces Fortran and Julia source, alongside C++, C, Rust, JSON, and YAML.
These generated files can be used without a DIPL parser at runtime.

## Tools and workflows

| Tool | What you can do |
|------|-----------------|
| **[Command line](https://scinumtools.github.io/snt3/integrations/cli.html)** | Calculate, convert, query, compare, export, and prepare experiments with `snt`. |
| **[Parameter Viewer](https://scinumtools.github.io/snt3/integrations/viewer.html)** | Browse and edit projects, inspect dependencies and provenance, and review overrides visually. |
| **[DIPL developer tools](https://scinumtools.github.io/snt3/integrations/devtools.html)** | Format, validate, and lint parameter definitions. |
| **[CMake integration](https://scinumtools.github.io/snt3/integrations/cmake.html)** | Use validated DIPL values while configuring a build. |
| **[REST](https://scinumtools.github.io/snt3/integrations/rest.html) and [MCP](https://scinumtools.github.io/snt3/integrations/mcp.html)** | Expose the same scientific operations to services, scripts, and AI agents. |
| **[Adapters](https://scinumtools.github.io/snt3/modules/dip/adapters.html) and [SNT Hub](https://scinumtools.github.io/snt3/integrations/hub.html)** | Generate a solver's native inputs and work with pinned scientific-code examples. |

[![Parameter Viewer showing a scientific parameter project.](docs/img/snt-view-readme.png)](https://scinumtools.github.io/snt3/integrations/viewer.html)

## Worth discovering

- **Turn a data file into a checkable specification.** Extract an HDF5 or NetCDF-4 file's structure as an editable DIPL pattern, then validate other files against it. [Patterns](https://scinumtools.github.io/snt3/modules/dip/patterns.html).
- **Get a setup questionnaire or form from the same model.** Mark selected parameters with `!setup`; the CLI and viewer use their descriptions, options, units, and validation rules. [Guide](https://scinumtools.github.io/snt3/integrations/viewer.html#guided-setup) · [Example](examples/dip/GuidedSetup).
- **Review a change before applying it.** Preview overrides, compare evaluated values, and trace recorded dependencies back to source declarations. [Guide](https://scinumtools.github.io/snt3/modules/dip/inspection.html) · [Example](examples/dip/InspectionGraph).
- **Bring scientific data into parameter expressions.** Explicitly load `materials` or `hdf5` functions to derive settings from material properties, datasets, or attributes. [Function collections](https://scinumtools.github.io/snt3/modules/dip/basic-usage.html#function-collections).
- **Keep the inputs with the experiment.** DIPH5 stores exact contributing DIPL source bytes, ordered overrides, and evaluated values, with optional execution and result records. [Guide](https://scinumtools.github.io/snt3/modules/dip/persistence.html) · [Example](examples/dip/DIPH5Experiment).
- **Generate the parameter documentation from the evaluated model.** Export reports with values, units, constraints, overrides, and provenance to HTML, PDF, TeX, Markdown, and other formats. [Guide](https://scinumtools.github.io/snt3/modules/dip/report.html) · [Example](examples/dip/CreateReport).

Keep the [DIPL & PUEL quick reference](docs/dipl/cheatsheet/dipl-cheatsheet.pdf)
nearby while writing a model.

## Quick example

Save this as `parameters.dip`:

```dipl
simulation
  fluid
    density float = 998.2 kg/m3
      !condition ({.} > 0 kg/m3)
    viscosity float = 1.003e-3 Pa*s
  time
    timestep float = 1e-3 s
    end float = 10 s
    steps int = ({?simulation.time.end} / {?simulation.time.timestep})
  boundary[inlet]
    velocity float[3] = [1.0, 0.0, 0.0] m/s
  solver
    type str = "steady"
      !options ["steady", "transient"]
```

Read the evaluated values from Python:

```python
from scinumtools3.dip import DIP

env = DIP.load("parameters.dip")
print(env["simulation.fluid.density"].value)
print(env["simulation.time.steps"].value)
```

Or inspect the same model from the command line:

```console
$ snt dip parse -i file parameters.dip -r simulation.fluid.density --print
density = 998.2 kg*m-3
```

The same model works with the native [C++](https://scinumtools.github.io/snt3/modules/dip/getting-started.html),
[C](examples/dip/CBinding), and [Rust](https://scinumtools.github.io/snt3/modules/dip/interfaces/rust.html)
APIs. Load a `DIPfile` to combine project inputs, or a `.diph5` archive to
restore evaluated values.

## Installation

[![PyPI](https://img.shields.io/pypi/v/scinumtools3?label=PyPI&color=orange)](https://pypi.org/project/scinumtools3/)
[![Conda Version](https://img.shields.io/conda/vn/conda-forge/scinumtools3?label=conda&color=orange)](https://anaconda.org/conda-forge/scinumtools3)
[![vcpkg](https://img.shields.io/vcpkg/v/scinumtools3?label=vcpkg)](https://vcpkg.io/en/package/scinumtools3.html)
[![Homebrew version](https://img.shields.io/badge/dynamic/regex?url=https%3A%2F%2Fraw.githubusercontent.com%2Fscinumtools%2Fhomebrew-tap%2Fmain%2FFormula%2Fscinumtools3.rb&search=refs%2Ftags%2F%28v%5B%5E%2F%22%20%5D%2B%29%5C.tar%5C.gz&replace=%241&label=homebrew&color=orange)](https://github.com/scinumtools/homebrew-tap/blob/main/Formula/scinumtools3.rb)
[![crates.io](https://img.shields.io/crates/v/scinumtools3.svg)](https://crates.io/crates/scinumtools3)

For Python, install from PyPI with `pip install scinumtools3` or from
conda-forge with `conda install conda-forge::scinumtools3`.

For Rust, add the safe runtime crate with `cargo add scinumtools3`, or the
build-script helper with `cargo add --build scinumtools3-build`.
Rust reuses or downloads a matching native SDK when available; HDF5 development
libraries are required. See the [native binding setup](bindings/rust/scinumtools3-sys/README.md)
for source builds, existing installations, caching, and offline use.

For C++, use `vcpkg install scinumtools3`. On macOS, use
`brew tap scinumtools/tap` followed by `brew install scinumtools3`.

To install the precompiled `snt` command without administrator rights on
Linux x86-64 or macOS ARM64, run:

```sh
curl -fsSLO https://raw.githubusercontent.com/scinumtools/snt3/main/packaging/installers/install-cli.sh
sh install-cli.sh
```

The installer downloads a multi-platform release bundle (`.tar.gz` or `.zip`)
and extracts the build for the current system. Run `sh install-cli.sh --uninstall` to remove
releases installed this way.

On Windows x86-64, use the [PowerShell installer](packaging/installers/install-cli.ps1).
Run it with `-Uninstall` to remove its installation. The precompiled CLI
bundle includes the desktop viewer.

After installing a release that includes the updater, run `snt update` to
install the latest stable release, or `snt update --check` to check without
installing. The updater fetches the selected release's installer automatically
and reuses your installation prefix. Package-manager installations should be
updated through their package manager.

See the [installation guide](https://scinumtools.github.io/snt3/installation.html)
for Windows commands, offline installation, Conan, and source builds.
[Docker images](packaging/docker/README.md) cover development, Python, REST, and MCP.

## Build integration

Link the installed native modules and query configuration values during CMake configuration:

```cmake
find_package(snt CONFIG REQUIRED)

snt_dip_get(
    FILE parameters.dip
    PATH simulation.time.steps
    TYPE INTEGER
    OUTPUT SIMULATION_STEPS
)

add_executable(my_app main.cpp)
target_link_libraries(my_app PRIVATE snt-dip-hdf5 snt-mat)
```

See the [CMake example](examples/dip/CMakeIntegration) for a complete consumer.

## Scientific code integration

<a href="https://scinumtools.github.io/snt3/initiative.html"><img align="left" src="docs/img/snt-initiative-readme.png" alt="A validated parameter model is translated into a scientific code's native input file" width="180" height="180" hspace="16"></a>

SNT can provide an optional parameter layer for established scientific codes.
A project-specific adapter translates a validated DIPL model into the code's
native inputs. [Read about the initiative](https://scinumtools.github.io/snt3/initiative.html)
and explore the [SNT Hub registry](https://scinumtools.github.io/snt-hub/#registry).

```bash
mkdir study && cd study
snt hub list
snt hub fetch PROJECT
snt hub examples
snt hub setup EXAMPLE
```

Choose names from `list` and `examples`. Setup prepares inputs in
`runs/EXAMPLE`; see the [Hub guide](https://scinumtools.github.io/snt3/integrations/hub.html)
for prerequisites and optional build/run recipes.

<br clear="left">

For AI-assisted setup, the [MCP server](https://scinumtools.github.io/snt3/integrations/mcp.html)
lets an assistant validate, inspect, compare, and export parameter models.
Try the [UsingMCP example](examples/dip/UsingMCP). Scientific review remains
necessary to judge the model's physical assumptions.

## Built with SciNumTools

- **[Nuclide Atlas](https://github.com/vrtulka23/nuclide-atlas)** — a unit-aware nuclear-isotope database and decay-chain calculator using DIPL for validated data, scenarios, and build configuration.
- **[H5Jive](https://github.com/vrtulka23/h5jive)** — a Rust desktop explorer for HDF5 and NetCDF data using SNT3 bindings and DIPL for catalogs, settings, and resource limits.

See [more applications and examples](https://scinumtools.github.io/snt3/examples/index.html).

## Development and license

SNT3 is the compiled successor to [SciNumTools v2](https://github.com/scinumtools/snt2).
Contributions and issue reports are welcome: see [CONTRIBUTING.md](CONTRIBUTING.md).
Released under the [MIT License](LICENSE).
