.. _dip-rust:

Rust
====

The ``dip`` module mirrors the C++ object model: ``DIP`` registers and parses
input, ``Environment`` owns evaluated data, ``Cursor`` selects paths, and
``ValueNode`` exposes typed values, units, and metadata. Rust operations return
``Result`` values; ``DIP::parse(self)`` consumes the parser so the returned
environment can own its native handles independently.

Basic examples
--------------

Parse text with the ``scinumtools3`` crate and read a typed value:

.. code-block:: rust

   use scinumtools3::dip::DIP;

   fn main() -> Result<(), Box<dyn std::error::Error>> {
       let mut parser = DIP::new()?;
       parser.add_string("simulation.steps int = 100")?;
       let env = parser.parse()?;
       println!("{}", env.get_node("simulation.steps")?.as_i64()?);  // 100
       Ok(())
   }

Apply an override before evaluating a new project:

.. code-block:: rust

   use scinumtools3::dip::DIP;

   fn main() -> Result<(), Box<dyn std::error::Error>> {
       let mut parser = DIP::new()?;
       parser.add_string("simulation.steps int = 100")?;
       parser.add_override_string("simulation.steps = 200")?;
       let env = parser.parse()?;
       println!("{}", env.get_node("simulation.steps")?.as_i64()?);  // 200
       Ok(())
   }

Common workflows
----------------

.. list-table::
   :header-rows: 1

   * - Task
     - Call chain
     - Result
   * - Change one source assignment
     - ``EditSession::new``; ``value_edit_targets``; ``preview_value``; ``save_value``
     - Owned records and validated source file edit
   * - Create an empty project
     - ``DIP::new()``
     - ``Result<DIP>``
   * - Load an artifact
     - ``DIP::load(path)``
     - ``Result<Environment>``
   * - Compose a project
     - ``add_string``, ``add_file``, ``add_project``, ``add_schema_string``,
       ``add_override_string``
     - ``Result<()>``
   * - Evaluate
     - ``parse()``
     - ``Result<Environment>``
   * - Register host functions
     - ``add_function_value(name, closure)`` or
       ``add_function_nodes(name, closure)`` before ``parse()``
     - Value data or named generated nodes
   * - Read a known value
     - ``get_node(path)``; ``as_i64``, ``as_f64``, ``as_string``, ...
     - ``ValueNode<'_>``; typed ``Result<T>``
   * - Read a collection
     - ``cursor(path)``; ``entries`` or the ``as_*_array`` methods
     - ``Vec<T>``; child nodes
   * - Persist or compare
     - ``save(path)``; ``compare_diph5(before, after)``
     - DIPH5 file; ``Comparison``
   * - Export or report
     - ``generate(ExportFormat, path)``;
       ``generate_report(ReportFormat, path, ...)``
     - Generated parameter or report file
   * - Release resources
     - Drop the node and project
     - Automatic; no manual free function

.. code-block:: rust

   use scinumtools3::dip::{compare_diph5, DIP};

   fn main() -> Result<(), Box<dyn std::error::Error>> {
       let mut parser = DIP::new()?;                 // DIP
       parser.add_string(
           "simulation.steps int = 100\nsimulation.samples int[3] = [1, 2, 3]",
       )?;                                                // ()
       parser.add_override_string("simulation.steps = 200")?;
       let env = parser.parse()?;                          // Environment

       let steps = env.get_node("simulation.steps")?;     // ValueNode<'_>
       println!("{}", steps.as_i64()?);                   // i64
       println!("{:?}", env.get_node("simulation.samples")?.as_i64_array()?);

       env.save("run.diph5")?;
       let changes = compare_diph5("before.diph5", "run.diph5")?;
       println!("{} changed", changes.changed);
       Ok(())
   }

Host functions
~~~~~~~~~~~~~~

Callbacks receive a ``FunctionContext`` and a slice of ordinary ``ValueNode``
arguments. Literals and references use the canonical C++ argument rules.
The nodes expose the existing typed getters, units, metadata, provenance, and
array shape. Use ``context.node(path)`` to read another already-evaluated local
value. These reads participate in native dependency recording.

.. code-block:: rust

   use scinumtools3::{dip::{DIP, ValueNodeData}, Error};

   fn main() -> scinumtools3::Result<()> {
       let mut parser = DIP::new()?;
       parser.add_function_value("calculate", |_context, arguments| {
           if arguments.len() != 2 {
               return Err(Error("calculate expects two arguments".into()));
           }
           Ok(ValueNodeData::from(
               arguments[0].as_f64()? * arguments[1].as_f64()?
           ).with_units("cm"))
       })?;
       parser.add_string(
           "scale float = 10 cm\nresult float = calculate({?scale}, 2) m\n"
       )?;
       let env = parser.parse()?;
       assert_eq!(env.get_node("result")?.as_f64()?, 0.2);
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

Register strings, named sources, schemas, overrides, and callbacks on ``DIP``
before ``parse()``. Parsing consumes that builder and returns ``Environment``.
Nodes and cursors borrow the environment and must not outlive it. Native handles are released by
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

Assignment editing
~~~~~~~~~~~~~~~~~~

The ``dip::EditSession`` wrapper calls the native source editor through the
C ABI. The :ref:`native assignment editing rules <dip-value-editing>` apply.
For a file containing exactly ``steps int = 100``:

.. code-block:: rust

   use scinumtools3::dip::EditSession;

   fn main() -> scinumtools3::Result<()> {
       let mut session = EditSession::new("parameters.dip")?;
       let targets = session.value_edit_targets("steps")?;
       assert_eq!(targets.len(), 1);
       let candidate = session.preview_value(targets[0].id, "200")?;
       println!("{}", candidate.candidate_valid); // Output: true
       if candidate.candidate_valid {
           session.save_value(targets[0].id, "200")?;
       }
       Ok(())
   }

Queries return owned target records; previews return owned diagnostics and
comparisons. ``Drop`` releases native handles. A failed candidate is
``Ok(PreviewResult { candidate_valid: false, .. })``; construction, ABI
argument errors, and failed saves return ``Err``. Use
``preview_value_with_policy`` or ``save_value_with_policy`` with
``ValueEditPolicy::ReplaceExpression`` to replace expressions. Successful
saves invalidate every target ID, so query again before the next edit.

Current limitations and differences
-----------------------------------

Compared with the canonical C++ implementation:

- The safe crate wraps a subset of the C ABI. It has no native Inspector or
  override preview API, adapters, archived-source editing, guided setup, or
  experiment lifecycle. ``EditSession`` covers assignment editing and document
  reads; general document saves and project restructuring are not exposed.
- Edit target source identity exposes ``source_name`` and ``source_path``
  rather than the complete native source fingerprint. Assignment previews
  have no accepted override targets, so ``PreviewResult`` omits that field.
- ``Environment::generate`` and the report methods call the native generators.
  Report calls require a native build with ``ENABLE_SNT_REPORT``; bundled Rust
  builds disable report support and return the native disabled error.
- Safe callback result builders support the standard primitive types and
  arrays. Use the raw C result-copy helpers for exact native ``float128``
  storage or metadata on generated nodes. Absent values may be inspected as
  arguments; primitive Rust result builders require a present value.
- A ``DIP`` is consumed by ``parse()``. Register inputs first; use a new
  parser to evaluate another configuration. Nodes borrow the resulting environment.
- ``Environment::cursor(path)`` is fallible; ``Cursor::as_value::<T>()`` is
  the Rust counterpart of C++ ``env[path].as<T>()``. Indexing is kept fallible
  rather than hiding native errors in an indexing operator.
- The standalone validator and linter are not wrapped. Parsing validates the
  input; use ``snt dip validate`` and ``snt dip lint`` for those checks.

Binding reference
-----------------

This is a lookup index, not a sequence to read from top to bottom. Use
`Common workflows` above to choose a task, then find the exact Rust name
below. ``Result<T>`` means the call can fail; properties are shown without
parentheses and callable names include their arguments.

DIPL objects and lifecycle
~~~~~~~~~~~~~~~~~~~~~~~~~~

- ``dip::DIP::new()`` creates a parser; ``DIP::load(path)`` and
  ``Environment::load(path)`` return evaluated environments.
- ``DIP::add_string(text)``, ``add_file(path)``, ``add_project(path)``,
  ``add_source(name, path)``, and ``add_unit(name, expression)``.
- ``add_schema_string(name, body)`` and ``add_override_string(body)``.
- ``add_function_value(name, closure)`` and ``add_function_nodes(name, closure)``.
- ``load_functions("materials")`` explicitly enables the optional materials
  collection before parsing; no optional collections are enabled by default.
  ``DIP::load_with_functions(path, &["materials"])`` selects collections for
  a one-shot source or project load. Repeated loads are harmless.
  Use ``load_functions("hdf5")`` for the HDF5 dataset/attribute collection
  described in :doc:`../basic-usage`; calls work directly and in expressions.
- ``parse(self)`` returns ``Environment`` and consumes the parser.
- ``Environment::get_node(path)``, ``cursor(path)``, ``save(path)``, and
  ``source_files()``.
- ``Environment::generate(ExportFormat, path)``.
- ``Environment::generate_report(ReportFormat, path)`` and
  ``generate_report_with_options(ReportFormat, path, &ReportOptions)``.
- ``Cursor::get_node()`` and ``as_value::<T>()``; cursor methods also expose
  the value-node reads listed below.
- ``FromValueNode`` implements scalar and vector conversions for ``bool``,
  ``i64``, ``u64``, ``f64``, and ``String``.

The original root-level ``Project`` remains available for compatibility. Its
``add_source(text)``, ``add_schema``, ``add_override``, and in-place ``parse``
retain their previous behavior; new code should use the module API above.
Root-level ``Node`` remains a compatibility name for ``dip::ValueNode``.

Node access
~~~~~~~~~~~

- ``path()``, ``kind()``, ``value_type()``, and ``shape()``.
- ``get_value()`` returns ``ValueNodeData``; ``get_units()`` returns
  ``Option<puq::Quantity>``. The original ``units()`` string getter remains available.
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

Export and reports
~~~~~~~~~~~~~~~~~~

- ``ExportFormat`` values ``Cpp``, ``C``, ``Fortran``, ``Rust``, ``R``,
  ``Julia``, ``Json``, ``Toml``, and ``Yaml``.
- ``ReportFormat`` values ``Tex``, ``Pdf``, ``Markdown``, ``Rst``, ``Html``,
  ``Typst``, ``Text``, and ``Json`` when native report support is built.
- ``ReportOptions`` fields ``input_label``, ``intro_file``, ``tex_compiler``,
  ``title``, ``author``, ``date``, and ``version``.

Formatting
~~~~~~~~~~

- ``format_dip_source(source, options)`` formats text with ``FormatOptions``.
- ``format_dip_file(path)`` uses the nearest DIPfile's format settings.

Assignment editor
~~~~~~~~~~~~~~~~~

All names are under ``scinumtools3::dip``:

- ``EditSession::new(artifact) -> Result<EditSession>`` and
  ``EditSession::with_options(artifact, allow_unset_setup_values)``.
- ``contains_document(path) -> Result<bool>`` and ``document_text(path) -> Result<String>``.
- ``value_edit_targets(&mut self, path) -> Result<Vec<ValueEditTarget>>``.
- ``preview_value(id, value) -> Result<PreviewResult>`` and
  ``preview_value_with_policy(id, value, ValueEditPolicy)``.
- ``save_value(&mut self, id, value) -> Result<()>`` and
  ``save_value_with_policy(id, value, ValueEditPolicy)``.
- ``ValueEditPolicy::LiteralOnly`` (default) and ``ReplaceExpression``.
- ``ValueEditTarget`` fields ``id``, ``path``, ``document``, ``range``,
  ``value_text``, ``literal``, ``unavailable_reason``, ``location``;
  ``editable() -> bool``. ``SourceRange`` fields ``begin``, ``end``.
- ``InspectedSourceLocation`` fields ``role``, ``source_name``, ``source_path``,
  ``line``, ``logical_source_name``, ``logical_line``, ``modification_index``,
  ``embedded_registration``, and ``source_text_available``.
- ``SourceLocationRole`` variants ``Source``, ``Declaration``, ``Modification``,
  ``Override``, ``Definition``, and ``Registration``.
- ``PreviewResult`` fields ``baseline_valid``, ``candidate_valid``,
  ``baseline_diagnostics``, ``candidate_diagnostics``, and ``comparison``.
- ``Diagnostic`` fields ``severity``, ``code``, ``message``, ``details``,
  ``suggestion``, ``node_path``, ``location``, ``origin``;
  ``DiagnosticSeverity`` variants ``Info``, ``Warning``, ``Error``;
  ``SourceLocation`` fields ``source`` and ``line``. Optional fields use ``Option``.
