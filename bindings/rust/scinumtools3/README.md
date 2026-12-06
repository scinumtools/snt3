# scinumtools3

`scinumtools3::dip::pattern::{Extractor, Checker, Options, Pattern}` extracts HDF5 and
NetCDF-4 file structure as DIPL through the native HDF5 adapter, with no Rust
file-format dependencies. `Checker` validates a file against a saved pattern and
returns owned, typed differences or JSON. See the [pattern guide](../../../docs/source/modules/dip/patterns.rst).

Safe Rust access to SciNumTools3's DIPL, PUQ, MAT, and DIPH5 core through its
C ABI. The parser, validation, materials calculations, and HDF5 work run in
C++; Rust owns the handles and returns `Result` values.

The module hierarchy follows the C++ and Python APIs:

- `puq::Quantity` for physical quantities.
- `mat::{Element, Substance, Material, MatterSpec, Norm}` for native MAT objects.
- `dip::{DIP, Environment, Cursor, ValueNode, ValueNodeData}` for DIPL.

```rust,no_run
use scinumtools3 as snt;

let length = snt::puq::Quantity::new("3.048*m")?;
println!("{}", length.convert("US_ft")?.to_string()?);
let water = snt::mat::Substance::new("H2O")?;
println!("{}", water.get_component_mass()?.to_string()?);
let env = snt::dip::DIP::load("DIPfile")?;
let steps = env.cursor("simulation.steps")?.as_value::<i64>()?;
println!("steps = {steps}");
# Ok::<(), snt::Error>(())
```

`DIP::load` returns an `Environment` from a DIPfile, project directory, `.dip`,
`.dipl`, or `.diph5`. For composition, call `DIP::new`, `add_string`,
`add_source(name, path)`, `add_file`, `add_project`, and the schema/override
registration methods before `parse(self)`. Parsing consumes the parser and
returns the owning environment; cursors and nodes borrow that environment.
The original root-level `Project` and `Node` APIs remain available for
compatibility, including the old `Project::add_source(text)` convention.

Use `format_dip_source` with explicit `FormatOptions`, or `format_dip_file` to
apply the nearest DIPfile's formatter settings.

DIPL parsers start without optional native function collections. Call
`parser.load_functions("materials")?` to enable MAT functions, or use
`DIP::load_with_functions(path, &["materials"])` for a one-shot source/project
load. Repeated loads are harmless.

Register host functions before parsing with `dip::DIP::add_function_value` or
`add_function_nodes`. Closures receive a `FunctionContext` and a slice of
standard `ValueNode` arguments, including literals converted to unnamed nodes.
Read `.as_f64()`, `.units()`, `.metadata()`, and the usual array getters.
Value callbacks return `Result<ValueNodeData>`; node callbacks return
`Result<Vec<FunctionNode>>`. Captures are owned and automatically released;
callback errors and unwinding panics become parse errors.

```rust
use scinumtools3::dip::{DIP, ValueNodeData};
let mut parser = DIP::new()?;
parser.add_function_value("twice", |_, args| {
    Ok(ValueNodeData::from(args[0].as_f64()? * 2.0))
})?;
parser.add_string("answer float = twice(21)")?;
let env = parser.parse()?;
assert_eq!(env.get_node("answer")?.as_f64()?, 42.0);
# Ok::<(), scinumtools3::Error>(())
```

`ValueNodeData::from_node` copies primitive values and units, `with_units`
sets numerical units, and `with_shape` reshapes flattened vectors. C builders
validate shapes before copying the buffers. The new callbacks require the
matching native C ABI; rebuild any installation selected by `SNT3_PREFIX` or
`SNT3_BUILD_DIR` before using them.

MAT classes own native objects and expose typed quantity getters. The original
`mat::element`, `substance`, and `material` evaluation functions and
`MatResult::json()` remain available for complete canonical records.

Cargo first reuses a compatible cached SDK or downloads the SDK for the exact
crate version and Rust target. It verifies and caches that SDK, reuses its
HDF5-independent archives, and rebuilds only the DIP HDF5 adapter against the
host HDF5. Bundled source compilation is the fallback when no compatible SDK is
available. HDF5 development libraries are always required; same-host SDK builds
and source builds also need a C++17 compiler and CMake.
Use `SNT3_PREFIX` or `SNT3_BUILD_DIR` for an explicit installation/build, or
`SNT3_USE_SOURCE=1` to force native compilation. See the sys crate README for
offline mode, cache, mirrors, and HDF5 settings.
