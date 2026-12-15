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

## Why SNT3?

Scientific software often begins with a small configuration file, then grows
into values spread across input files, unit conversions, validation code,
derived constants, and undocumented assumptions. That makes a model harder to
review, reproduce, and safely reuse in another tool or language.

DIPL was created to make the parameter definition itself the authoritative
model interface. It keeps physical units, types, constraints, hierarchical
structure, references, expressions, metadata, and provenance together, then
exposes one evaluated and validated environment to every part of an
application. The result is less duplicated glue code and a clearer boundary
between a scientific model's assumptions and its implementation.

### Main modules

- **[PUQ](https://scinumtools.github.io/snt3/modules/puq/index.html)** — Physical quantities, dimensional arithmetic, unit conversion, uncertainties, and arrays.
- **[MAT](https://scinumtools.github.io/snt3/modules/mat/index.html)** — Elements, chemical formulas, mixtures, and dimensional material properties.
- **[DIP](https://scinumtools.github.io/snt3/modules/dip/index.html)** — Typed parameter models with units, schemas, constraints, expressions, overrides, and provenance.

**Other modules:** [EXS](https://scinumtools.github.io/snt3/modules/exs/index.html)
for extensible expressions, [VAL](https://scinumtools.github.io/snt3/modules/val/index.html)
for typed scalars and arrays, [CORE](https://scinumtools.github.io/snt3/modules/core/index.html)
for shared utilities, and [API](https://scinumtools.github.io/snt3/modules/api/index.html)
for application commands and services.

Start from any [module landing page](https://scinumtools.github.io/snt3/modules/index.html).
PUQ, MAT, DIP, API, EXS, and VAL open with a runnable native example, common
workflows, and an implementation feature matrix; CORE uses a reduced guide
without a feature matrix. The matrix shows whether a feature is complete,
restricted, or unavailable through C++, Python, C, Rust, WebAssembly/JavaScript,
the CLI, GUI Viewer, REST, MCP, and CMake, with anchored details and examples
below the table.

Use the native [C++17 APIs](https://scinumtools.github.io/snt3/api/index.html),
[Python](https://scinumtools.github.io/snt3/modules/dip/interfaces/python.html),
[Rust](https://scinumtools.github.io/snt3/modules/dip/interfaces/rust.html),
experimental [C bindings](https://scinumtools.github.io/snt3/modules/dip/interfaces/c.html),
or [JavaScript / WebAssembly](https://scinumtools.github.io/snt3/modules/dip/interfaces/web.html)
in the browser.

[Static parameter generation](https://scinumtools.github.io/snt3/modules/dip/generation.html)
also produces Fortran and Julia source, alongside C++, C, Rust, JSON, and YAML.
These generated files can be used without a DIPL parser at runtime.

### Tools and workflows

- **[Command line](https://scinumtools.github.io/snt3/integrations/cli.html)** — Calculate, convert, query, compare, export, and prepare experiments with `snt`.
- **[Parameter Viewer](https://scinumtools.github.io/snt3/integrations/viewer.html)** — Browse and edit projects, inspect dependencies and provenance, and review overrides visually.
- **[DIPL developer tools](https://scinumtools.github.io/snt3/integrations/devtools.html)** — Format, validate, and lint parameter definitions.
- **[CMake integration](https://scinumtools.github.io/snt3/integrations/cmake.html)** — Use validated DIPL values while configuring a build.
- **[REST](https://scinumtools.github.io/snt3/integrations/rest.html) and [MCP](https://scinumtools.github.io/snt3/integrations/mcp.html)** — Expose the same scientific operations to services, scripts, and AI agents.
- **[Docker](https://scinumtools.github.io/snt3/integrations/docker.html)** — Container environments for Python, development, REST, and MCP. [Image recipes](packaging/docker/README.md).
- **[Adapters](https://scinumtools.github.io/snt3/modules/dip/adapters.html) and [SNT Hub](https://scinumtools.github.io/snt3/integrations/hub.html)** — Generate a solver's native inputs and work with pinned scientific-code examples.

### Worth discovering

- **Turn a data file into a checkable specification.** Extract an HDF5 or NetCDF-4 file's structure as an editable DIPL pattern, then validate other files against it. [Patterns](https://scinumtools.github.io/snt3/modules/dip/patterns.html).
- **Get a setup questionnaire or form from the same model.** Mark selected parameters with `!setup`; the CLI and viewer use their descriptions, options, units, and validation rules. [Guide](https://scinumtools.github.io/snt3/integrations/viewer.html#guided-setup) · [Example](examples/dip/GuidedSetup).
- **Review a change before applying it.** Preview overrides, compare evaluated values, and trace recorded dependencies back to source declarations. [Guide](https://scinumtools.github.io/snt3/modules/dip/inspection.html) · [Example](examples/dip/InspectionGraph).
- **Bring scientific data into parameter expressions.** Explicitly load `materials` or `hdf5` functions to derive settings from material properties, datasets, or attributes. [Function collections](https://scinumtools.github.io/snt3/modules/dip/basic-usage.html#dip-function-collections).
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

Use the [C++ APIs](https://scinumtools.github.io/snt3/modules/dip/getting-started.html):

```cpp
#include <snt/puq/quantity.h>
#include <snt/mat/substance.h>
#include <snt/dip/dip.h>
#include <snt/dip/cursor.h>
#include <cstdint>
#include <iostream>

int main() {
  snt::puq::Quantity length("3.048*m");
  std::cout << length.convert("US_ft").to_string() << "\n";

  const snt::mat::Substance water("H2O");
  std::cout << water.get_component_mass().to_string() << "\n";

  auto env = snt::dip::DIP::load("parameters.dip");
  std::cout << env["simulation.fluid.density"].as<double>() << "\n";
  std::cout << env["simulation.time.steps"].as<int64_t>() << "\n";
}
```

Use the same objects from [Python](https://scinumtools.github.io/snt3/modules/dip/interfaces/python.html):

```python
from scinumtools3.puq import Quantity
from scinumtools3.mat import Substance
from scinumtools3.dip import DIP

length = Quantity(3.048, "m").convert("US_ft")
print(length.to_string())

water = Substance("H2O")
print(water.component_mass.to_string())

env = DIP.load("parameters.dip")
print(env["simulation.fluid.density"].value)
print(env["simulation.time.steps"].value)
```

Or [Rust](https://scinumtools.github.io/snt3/modules/dip/interfaces/rust.html), after `cargo add scinumtools3`:

```rust
use scinumtools3 as snt;

fn main() -> snt::Result<()> {
    let length = snt::puq::Quantity::new("3.048*m")?;
    println!("{}", length.convert("US_ft")?.to_string()?);

    let water = snt::mat::Substance::new("H2O")?;
    println!("{}", water.get_component_mass()?.to_string()?);

    let env = snt::dip::DIP::load("parameters.dip")?;
    println!("{}", env.cursor("simulation.fluid.density")?.as_value::<f64>()?);
    println!("{}", env.cursor("simulation.time.steps")?.as_value::<i64>()?);
    Ok(())
}
```

Or inspect the same model from the command line:

```console
$ snt puq convert "3.048*m" ft -s SI -S US
10*ft
$ snt mat substance "H2O" --field formula_mass
18.015286*u
$ snt dip parse -i file parameters.dip -r simulation.fluid.density --print
density = 998.2 kg*m-3
```

See the corresponding [C example](examples/dip/CBinding) and
[CMake integration](#build-integration). Load a `DIPfile` to combine project
inputs, or a `.diph5` archive to restore evaluated values.

## Installation

See the [detailed installation guide](https://scinumtools.github.io/snt3/installation.html)
for platform-specific commands, dependencies, offline installation, and source builds.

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
curl -fsSL https://raw.githubusercontent.com/scinumtools/snt3/main/packaging/installers/install-cli.sh | sh
```

The installer downloads a multi-platform release bundle (`.tar.gz` or `.zip`)
and extracts the build for the current system. To pass installer options, use
`sh -s -- --version vX.Y.Z` or `sh -s -- --prefix /path/to/prefix` at the end of
the pipeline. Use `sh -s -- --uninstall` to remove releases installed this way.

On Windows x86-64, use the [PowerShell installer](packaging/installers/install-cli.ps1).
Run it with `-Uninstall` to remove its installation. The precompiled CLI
bundle includes the desktop viewer.

After installing a release that includes the updater, run `snt update` to
install the latest stable release, or `snt update --check` to check without
installing. The updater fetches the selected release's installer automatically
and reuses your installation prefix. Package-manager installations should be
updated through their package manager.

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
