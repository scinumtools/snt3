# scinumtools3

Safe Rust access to SciNumTools3's DIPL, PUQ, MAT, and DIPH5 core through its
C ABI. The parser, validation, materials calculations, and HDF5 work run in
C++; Rust owns the handles and returns `Result` values.

```rust,no_run
use scinumtools3::Project;

let project = Project::load("DIPfile")?;
let steps = project.node("simulation.steps")?.as_i64()?;
println!("steps = {steps}");
# Ok::<(), scinumtools3::Error>(())
```

`Project::load` accepts a DIPfile, a project directory containing DIPfile,
a standalone `.dip` or `.dipl` source, or a `.diph5` archive. For manually
registered sources, use `Project::new`, `add_source`/`add_file`/`add_project`,
and `parse`. The C binding currently remains experimental, so the Rust crate
has the same 0.x compatibility expectations.

Use `format_dip_source` with explicit `FormatOptions`, or `format_dip_file` to
apply the nearest DIPfile's formatter settings.

Register host functions before parsing with `Project::add_function_value` or
`add_function_nodes`. Closures receive a `FunctionContext` and a slice of
standard `Node` arguments, including literals converted to unnamed nodes.
Read `.as_f64()`, `.units()`, `.metadata()`, and the usual array getters.
Value callbacks return `Result<ValueNodeData>`; node callbacks return
`Result<Vec<FunctionNode>>`. Captures are owned and automatically released;
callback errors and unwinding panics become parse errors.

```rust
use scinumtools3::{Project, ValueNodeData};
let mut project = Project::new()?;
project.add_function_value("twice", |_, args| {
    Ok(ValueNodeData::from(args[0].as_f64()? * 2.0))
})?;
project.add_source("answer float = twice(21)")?;
project.parse()?;
assert_eq!(project.node("answer")?.as_f64()?, 42.0);
# Ok::<(), scinumtools3::Error>(())
```

`ValueNodeData::from_node` copies primitive values and units, `with_units`
sets numerical units, and `with_shape` reshapes flattened vectors. C builders
validate shapes before copying the buffers. The new callbacks require the
matching native C ABI; rebuild any installation selected by `SNT3_PREFIX` or
`SNT3_BUILD_DIR` before using them.

MAT records are available through `scinumtools3::mat`. The typed output is
returned as canonical JSON by `MatResult::json()`, so the crate keeps all
native fields without an additional JSON dependency.

Cargo first reuses a compatible cached SDK or downloads the SDK for the exact
crate version and Rust target. It verifies and caches that SDK so the native
libraries need not be rebuilt across projects. Bundled source compilation is
the fallback when no compatible SDK is available. HDF5 development libraries
are always required; a C++17 compiler and CMake are needed only for source builds.
Use `SNT3_PREFIX` or `SNT3_BUILD_DIR` for an explicit installation/build, or
`SNT3_USE_SOURCE=1` to force native compilation. See the sys crate README for
offline mode, cache, mirrors, and HDF5 settings.
