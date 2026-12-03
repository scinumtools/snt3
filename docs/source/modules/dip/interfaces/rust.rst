.. _dip-rust:

Rust
====

``Project`` wraps the C ABI and returns ``Result`` values.

Basic examples
--------------

Parse text with the ``scinumtools3`` crate and read a typed value:

.. code-block:: rust

   use scinumtools3::Project;

   fn main() -> Result<(), Box<dyn std::error::Error>> {
       let mut project = Project::new()?;
       project.add_source("simulation.steps int = 100")?;
       project.parse()?;
       println!("{}", project.node("simulation.steps")?.as_i64()?);  // 100
       Ok(())
   }

Apply an override before evaluating a new project:

.. code-block:: rust

   use scinumtools3::Project;

   fn main() -> Result<(), Box<dyn std::error::Error>> {
       let mut project = Project::new()?;
       project.add_source("simulation.steps int = 100")?;
       project.add_override("simulation.steps = 200")?;
       project.parse()?;
       println!("{}", project.node("simulation.steps")?.as_i64()?);  // 200
       Ok(())
   }

Common workflows
----------------

.. list-table::
   :header-rows: 1

   * - Task
     - Call chain
     - Result
   * - Create an empty project
     - ``Project::new()``
     - ``Result<Project>``
   * - Load an artifact
     - ``Project::load(path)``
     - ``Result<Project>``
   * - Compose a project
     - ``add_source``, ``add_file``, ``add_project``, ``add_schema``,
       ``add_override``
     - ``Result<()>``
   * - Evaluate
     - ``parse()``
     - ``Result<()>``
   * - Register host functions
     - ``add_function_value(name, closure)`` or
       ``add_function_nodes(name, closure)`` before ``parse()``
     - Value data or named generated nodes
   * - Read a known value
     - ``node(path)``; ``as_i64``, ``as_f64``, ``as_string``, ...
     - ``Node<'_>``; typed ``Result<T>``
   * - Read a collection
     - ``as_i64_array`` and the other ``as_*_array`` methods; ``entries``
     - ``Vec<T>``; child nodes
   * - Persist or compare
     - ``save(path)``; ``compare_diph5(before, after)``
     - DIPH5 file; ``Comparison``
   * - Release resources
     - Drop the node and project
     - Automatic; no manual free function

.. code-block:: rust

   use scinumtools3::{compare_diph5, Project};

   fn main() -> Result<(), Box<dyn std::error::Error>> {
       let mut project = Project::new()?;                 // Project
       project.add_source(
           "simulation.steps int = 100\nsimulation.samples int[3] = [1, 2, 3]",
       )?;                                                // ()
       project.add_override("simulation.steps = 200")?;
       project.parse()?;                                  // ()

       let steps = project.node("simulation.steps")?;     // Node<'_>
       println!("{}", steps.as_i64()?);                   // i64
       println!("{:?}", project.node("simulation.samples")?.as_i64_array()?);

       project.save("run.diph5")?;
       let changes = compare_diph5("before.diph5", "run.diph5")?;
       println!("{} changed", changes.changed);
       Ok(())
   }

Host functions
~~~~~~~~~~~~~~

Callbacks receive a ``FunctionContext`` and a slice of ordinary ``Node``
arguments. Literals and references use the canonical C++ argument rules.
The nodes expose the existing typed getters, units, metadata, provenance, and
array shape. Use ``context.node(path)`` to read another already-evaluated local
value. These reads participate in native dependency recording.

.. code-block:: rust

   use scinumtools3::{Error, Project, ValueNodeData};

   fn main() -> scinumtools3::Result<()> {
       let mut project = Project::new()?;
       project.add_function_value("calculate", |_context, arguments| {
           if arguments.len() != 2 {
               return Err(Error("calculate expects two arguments".into()));
           }
           Ok(ValueNodeData::from(
               arguments[0].as_f64()? * arguments[1].as_f64()?
           ).with_units("cm"))
       })?;
       project.add_source(
           "scale float = 10 cm\nresult float = calculate({?scale}, 2) m\n"
       )?;
       project.parse()?;
       assert_eq!(project.node("result")?.as_f64()?, 0.2);
       Ok(())
   }

Value callbacks return ``Result<ValueNodeData>``. ``From`` implementations
accept booleans, ``i64``, ``u64``, ``f64``, strings, or vectors of those types.
Vectors are one-dimensional; ``with_shape`` supplies multidimensional shape,
and ``with_units`` adds numerical units. ``from_node`` copies primitive data
and units while preserving scalar/array distinction. The native builder checks
element counts and the destination's normal type, unit, and shape constraints.
Node callbacks return ``Result<Vec<FunctionNode>>``; construct each named node
with ``FunctionNode::new(path, data)``.

Closures implement ``Fn`` and own their captures (``'static``). They are
released automatically, including failed registrations. Context and argument
nodes are scoped to the invocation by Rust lifetimes. Closure errors and
unwinding panics become parse errors; builds using ``panic=abort`` retain
Rust's abort behavior. Executable callbacks are not persisted in DIPH5.

Register sources, schemas, overrides, and callbacks before ``parse()``. A project cannot
be reconfigured after evaluation; create a new ``Project`` instead. Nodes
borrow their project and must not outlive it. Native handles are released by
Rust's ``Drop`` implementation, including on error.

See the :doc:`Rust binding guide <../../../integrations/rust>` for overrides,
persistence, and comparison.

**DIPL developer tools.** Rust parsing validates the DIPL model and returns an
error for invalid input. Use ``format_dip_source`` and ``format_dip_file`` to
apply the native DIPL formatter; file formatting reads the nearest DIPfile's
format settings. The crate does not currently wrap the standalone validator or
linter; use ``snt dip validate`` and ``snt dip lint`` when those results are
needed. See the :doc:`DIPL developer tools <../../../integrations/devtools>`
page for the CLI workflow.

Current limitations and differences
-----------------------------------

Compared with the canonical C++ implementation:

- The safe crate wraps a subset of the C ABI. It has no native Inspector or
  semantic preview API, adapters, report/export helpers,
  editing sessions, guided setup, or experiment lifecycle.
- Safe callback result builders support the standard primitive types and
  arrays. Use the raw C result-copy helpers for exact native ``float128``
  storage or metadata on generated nodes. Absent values may be inspected as
  arguments; primitive Rust result builders require a present value.
- A Project is evaluated once. Register sources and overrides before
  ``parse()`` and create a new Project to evaluate a different configuration.
  Node handles borrow that project.
- The standalone validator and linter are not wrapped. Parsing validates the
  input; use ``snt dip validate`` and ``snt dip lint`` for those checks.

Binding reference
-----------------

This is a lookup index, not a sequence to read from top to bottom. Use
`Common workflows` above to choose a task, then find the exact Rust name
below. ``Result<T>`` means the call can fail; properties are shown without
parentheses and callable names include their arguments.

Project lifecycle
~~~~~~~~~~~~~~~~~

- ``Project::new()`` and ``Project::load(path)``.
- ``add_source(source)``, ``add_file(path)``, and ``add_project(path)``.
- ``add_schema(name, body)`` and ``add_override(body)``.
- ``add_function_value(name, closure)`` and ``add_function_nodes(name, closure)``.
- ``parse()``, ``node(path)``, ``save(path)``, and ``source_files()``.

Node access
~~~~~~~~~~~

- ``path()``, ``kind()``, ``value_type()``, and ``shape()``.
- ``has_value()`` and ``is_array()`` distinguish absent values and array declarations.
- ``as_bool()``, ``as_i64()``, ``as_u64()``, ``as_f64()``, and ``as_string()``.
- ``as_bool_array()``, ``as_i64_array()``, ``as_u64_array()``,
  ``as_f64_array()``, and ``as_string_array()``.
- ``units()``, ``metadata(name)``, ``provenance()``, and ``is_overridden()``.
- ``len()``, ``is_empty()``, ``value_len()``, and ``entries()``.

Callback data
~~~~~~~~~~~~~

- ``FunctionContext::node(path)`` returns a scoped ``Node`` snapshot.
- ``ValueNodeData::from(value)``, ``from_node(node)``, ``with_units(units)``,
  and ``with_shape(shape)`` build owned primitive result data.
- ``ValueNodeData`` exposes ``value``, ``shape``, and ``units``;
  ``FunctionValue`` variants are ``Bool``, ``Int``, ``UInt``, ``Float``, and
  ``String``, each containing a flattened vector.
- ``FunctionNode::new(path, data)`` builds a named output node;
  its fields are ``path`` and ``data``.

Comparison
~~~~~~~~~~

- ``compare_diph5(before, after)`` returns ``Comparison`` with ``added``,
  ``removed``, ``changed``, and ``differences``.
- ``Difference`` exposes ``path``, ``category``, ``kind``, ``fields``,
  ``before``, ``after``, ``changed_elements``, and ``example_indices``.

Formatting
~~~~~~~~~~

- ``format_dip_source(source, options)`` formats text with ``FormatOptions``.
- ``format_dip_file(path)`` uses the nearest DIPfile's format settings.
