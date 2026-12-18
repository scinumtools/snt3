.. _dip-python:

Python
======

Parse DIPL text or load a source, DIPfile project, or DIPH5 snapshot.
Optional function collections are disabled by default. Before parsing, call
``parser.load_functions("materials")`` to enable the MAT functions described
in :doc:`../basic-usage`. A one-shot source/project load accepts
``DIP.load(path, functions=["materials"])``.
Use ``parser.load_functions("hdf5")`` or ``DIP.load(path, functions=["hdf5"])``
for the HDF5 dataset/attribute functions documented in :doc:`../basic-usage`.

Basic examples
--------------

Parse a small parameter model and read a derived value:

.. code-block:: python

   from scinumtools3.dip import DIP

   parser = DIP()
   parser.add_string(
       "distance float = 12 m\n"
       "duration float = 3 s\n"
       "speed float = ({?distance} / {?duration}) m/s\n"
   )
   env = parser.parse()
   print(env["speed"].value, env["speed"].units)  # 4.0 m*s-1

Override an input before evaluation:

.. code-block:: python

   from scinumtools3.dip import DIP

   parser = DIP()
   parser.add_string("simulation.steps int = 100")
   parser.add_override_string("simulation.steps = 200")
   env = parser.parse()
   print(env["simulation.steps"].value)  # 200

Register a Python value callback using evaluated ``ValueNode`` arguments:

.. code-block:: python

   from scinumtools3.dip import DIP, ValueNodeData

   def calculate(env, scale, factor):
       return ValueNodeData(scale.value * factor.value, "cm")

   parser = DIP()
   parser.add_function_value("calculate", calculate)
   parser.add_string(
       "scale float = 10 cm\n"
       "result float = calculate({?scale}, 2) m\n"
   )
   env = parser.parse()
   print(env["result"].value)  # 0.2

Callbacks receive the environment followed by positional ``ValueNode``
arguments. They return ``ValueNodeData`` for value functions or a list of
``ValueNode`` objects for node-producing functions. Environment-only callbacks
remain supported for calls without explicit arguments.

Common workflows
----------------

.. list-table::
   :header-rows: 1

   * - Task
     - Call chain
     - Result
   * - Change one source assignment
     - ``EditSession``; ``value_edit_targets``; ``preview_value``; ``save_value``
     - Validated source file edit
   * - Load one artifact
     - ``DIP.load(path)``
     - ``Environment``
   * - Compose live inputs
     - ``DIP()``; ``add_string``/``add_file``/``add_project``; ``parse()``
     - ``Environment``
   * - Apply overrides before evaluation
     - ``add_override_string``/``add_override_file``; ``parse()``
     - ``Environment``
   * - Read a known path
     - ``env[path]``; ``value``, ``units``, ``metadata``
     - ``Cursor`` and value properties
   * - Discover values by path or tag
     - ``env.select(...)``; ``env.select_paths(...)``
     - ``list[ValueNode]``; ``list[str]``
   * - Describe or preview changes
     - ``describe``; ``preview`` with ``PreviewOverride``
     - ``Description``; ``PreviewResult``
   * - Persist or export
     - ``env.save``; ``env.generate(ExportFormat, path)``
     - DIPH5 or generated parameter file
   * - Generate a report
     - ``env.generate_report(ReportFormat, path, ...)``
     - Report file
   * - Compare snapshots
     - ``compare_diph5``; ``render_comparison``
     - ``Comparison``; rendered text
   * - Run an adapter
     - ``run_adapter_project(DIPfile, adapter, output, snapshot)``
     - Written paths and optional DIPH5 snapshot

.. code-block:: python

   from scinumtools3.dip import (
       DIP, ExportFormat, PreviewOverride, PreviewOverrideKind,
       compare_diph5, describe, preview, render_comparison,
   )

   env = DIP.load("DIPfile")                         # Environment
   speed = env["physics.speed"]                      # Cursor
   print(speed.value, speed.units)

   print(env.select_paths("?physics.", tags_all=["runtime"]))
   print(describe(env, "physics.speed").value_text)

   candidate = preview(
       "parameters.dip",
       [PreviewOverride(PreviewOverrideKind.Text, "physics.speed = 3 m/s")],
   )                                                 # PreviewResult
   print(candidate.candidate_valid, candidate.comparison.changed)

   env.save("run.diph5")
   env.generate(ExportFormat.JSON, "parameters.json")

   changes = compare_diph5("before.diph5", "run.diph5")
   print(render_comparison(changes, max_details=10))

``DIP.load()`` and the parser calls return native Python objects; no manual
cleanup is required. Invalid DIPL, missing paths, and failed writes raise
exceptions. Use ``diagnostic_from_exception(error)`` when structured parser
diagnostics are needed.

See the :doc:`Python binding guide <../../../integrations/python>` and
:doc:`Python API reference <../../../api/python_dip>` for environments,
cursors, adapters, comparison, and reports.

**DIPL developer tools.** ``format_source`` formats in-memory source,
``validate_text`` and ``validate_file`` return validation diagnostics, and
``lint_text``, ``lint_file``, and ``lint_environment`` return advisory lint
results. The ``scinumtools3.dip.tools`` module mirrors these helpers, and
``scinumtools3.dip.inspect`` groups the record-query and inspection names.
File-aware formatting with the nearest DIPfile's schema-backed settings is not
exposed; use ``snt dip format`` or the C++ API when that context is required.

Assignment editing
~~~~~~~~~~~~~~~~~~

Use ``scinumtools3.dip.EditSession(artifact,
allow_unset_setup_values=False)`` for a standalone source or DIPfile project.
The :ref:`native assignment editing rules <dip-value-editing>` apply unchanged.
For a file containing exactly ``steps int = 100``:

.. code-block:: python

   from scinumtools3.dip import EditSession

   session = EditSession("parameters.dip")
   target, = session.value_edit_targets("steps")
   candidate = session.preview_value(target.id, "200")
   print(candidate.candidate_valid)  # Output: True
   if candidate.candidate_valid:
       session.save_value(target.id, "200")

``value_edit_targets`` returns owned ``ValueEditTarget`` records. Inspect
``location.role``, ``document``, ``value_text``, and ``editable()`` to choose
among declarations, modifications, and overrides. ``preview_value`` returns
the existing ``PreviewResult`` with structured diagnostics and a comparison.
``save_value`` returns ``None`` or raises an exception; it revalidates even if
preview was skipped. All target IDs expire after a successful save.
Use ``ValueEditPolicy.ReplaceExpression`` as the third argument to either
method when replacing an expression or reference. Python owns the session
and result objects; no manual cleanup is required.

Current limitations and differences
-----------------------------------

Compared with the canonical C++ implementation:

- Python wraps parsing, inspection, callbacks, adapters, persistence, and
  reports, and assignment editing. ``EditSession`` exposes assignment operations
  and document reads; general document saves, project restructuring,
  ``ArchiveEditSession``, ``SetupSession``, and ``Experiment`` are not wrapped.
- Original block retention can be requested through ``DIP.load(...,
  retain_block_inputs=True)``. The Python ``parse()`` method only exposes the
  dependency-graph recording option.
- Python formats in-memory source with ``format_source`` and validates or lints
  text, files, and evaluated environments. File-aware formatting with nearest
  DIPfile settings remains limited to the CLI and C++ API.
- EXS composition graphs are available only through recorded DIP dependency
  events. Python does not expose a standalone EXS solver, operator registry,
  or settings API.

Binding reference
-----------------

This is a lookup index, not a sequence to read from top to bottom. Use
`Common workflows` above to choose a task, then find the exact Python name for
that task below. Properties are shown without parentheses; callable names
include their arguments. The linked API reference documents complete
signatures and result fields.

Parser and input registration
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

- ``DIP()`` and ``DIP.load(path, record_dependency_graph=False,
  retain_block_inputs=False)``.
- ``add_string(source_code)``, ``add_file(path, source_name="")``, and
  ``add_source(source_name, source_file)``.
- ``add_project(project_file)`` and ``add_unit(name, unit)``.
- ``add_schema_string(name, source_code)`` and
  ``add_schema_file(name, source_file)``.
- ``add_override_string(source_code)`` and ``add_override_file(source_file)``.
- ``add_function_value(name, callback)`` and ``add_function_nodes(name,
  callback)`` register callbacks called as ``callback(env, *arguments)``.
  Each explicit DIPL argument is a standard ``ValueNode``: a snapshot of a
  referenced node or an unnamed node inferred from a scalar literal. Read
  its ``value``, ``dtype``, ``shape``, ``units``, and ``metadata`` normally.
  Callbacks return ``ValueNodeData`` or a list of ``ValueNode`` objects,
  respectively. A callback accepting only ``env`` continues to work for
  argument-free calls.
- ``parse(record_dependency_graph=False)``, ``to_string()``, and the context
  manager methods ``enter()`` and ``exit()``.

Environment and persistence
~~~~~~~~~~~~~~~~~~~~~~~~~~~

- ``env[path]`` returns a ``Cursor``.
- ``env.nodes``, ``env.size``, ``env.schemas``, ``env.schema_manifest``,
  ``env.source_manifest``, and ``env.output_plan``.
- ``env.applied_schemas(path)`` and ``env.contributing_schema(path)``.
- ``env.select(...)``, ``env.select_paths(...)``, ``env.request_group(...)``,
  and ``env.request_value(path, to_units="", as_numpy=False)``.
- ``env.load(file)``, ``env.save(file)``, ``env.generate(format, file)``, and
  ``env.generate_report(format, file, ...)``.
- ``ExportFormat`` values ``CPP``, ``C``, ``FORTRAN``, ``RUST``, ``R``,
  ``JULIA``, ``JSON``, ``TOML``, and ``YAML``.
- ``ReportFormat`` values ``TEX``, ``PDF``, ``MARKDOWN``, ``RST``, ``HTML``,
  ``TYPST``, ``TEXT``, and ``JSON`` where report support is built.
- ``generate_report`` keywords ``input_label``, ``intro_file``,
  ``tex_compiler``, ``title``, ``author``, ``date``, ``version``, and
  ``include_cheatsheet``.
- ``env.to_string()``, ``str(env)``, and ``repr(env)``.

Cursor traversal
~~~~~~~~~~~~~~~~

- ``cursor[name]`` and ``cursor[index]``; ``name in cursor`` tests a named
  child.
- ``children()``, ``entries()``, ``entry_names()``, ``elements()``, ``items()``,
  and ``has_item(name)``.
- Properties ``path``, ``kind``, ``node_type``, ``shape``, ``value``, ``units``,
  ``metadata``, ``provenance``, ``link_source``, and ``link_target``.
- ``to_numpy()`` and ``to_string()``.

Selected value nodes
~~~~~~~~~~~~~~~~~~~~

- Properties ``name``, ``node_type``, ``dtype``, ``value``, ``units``, ``shape``,
  ``tags``, ``schema_id``, ``override``, ``metadata``, ``link_source``, and
  ``link_target``.
- ``to_numpy()`` and ``to_string()``.

Inspection
~~~~~~~~~~

- ``detect_artifact(path)``, ``open_artifact(path,
  record_dependency_graph=False)``, and ``reload_artifact(env, path, ...)``.
- ``inspect_value(env, path)``, ``inspect_values(env)``, and
  ``inspect_capabilities(env, path)``.
- ``inspect_dependency_graph(env)``, ``inspect_table(env, path)``, and
  ``inspect_tables(env)``.
- ``records(env, query)`` returns typed rows and ``records_text(env, query,
  format=RecordFormat.Tsv, header=False)`` emits TSV or NUL-separated cells.
- ``RecordFilter(field, value)``, ``RecordQuery(collection, ...)``,
  ``RecordField``, ``RecordItem``, ``RecordResult``, and ``RecordFormat``.
- ``read_value_slice(env, path, ranges, as_numpy=False)``.
- ``describe(env, path, max_value_elements=16)``,
  ``list_descriptions(env, query="?", ...)``, ``schema_hierarchy(env)``,
  ``override_contract(env, path)``, and ``preview(input, overrides, ...)``.
- ``diagnostic_from_exception(error)`` returns the structured diagnostic
  attached to a DIP exception, when present.
- ``ValueNode``, ``ValueNodeData``, ``CursorEntry``, ``PathKind``,
  ``ArtifactKind``, ``ValueChangeKind``, ``ValueChange``, ``ValueInspection``,
  and ``InspectionCapabilities``.
- ``CompositionKind``, ``OperationType``, ``CompositionNode``,
  ``CompositionGraph``, ``DependencyEventKind``, ``DependencyEdge``,
  ``DependencyEvent``, and ``DependencyGraph``.
- ``TableColumnInspection``, ``TableInspection``, ``SourceLocation``,
  ``DiagnosticSeverity``, and ``Diagnostic``.
- ``SemanticDescription``, ``OverrideTargetKind``, ``OverrideContract``,
  ``SemanticList``, ``SchemaMemberInspection``,
  ``MetadataConstraintInspection``, ``SchemaDefinitionInspection``,
  ``SchemaApplicationInspection``, ``SchemaValueAssociation``, and
  ``SchemaHierarchyInspection``.
- ``PreviewOverrideKind``, ``PreviewOverride``, and ``PreviewResult``.

DIPL developer tools
~~~~~~~~~~~~~~~~~~~~

- ``format_source(source, options=None) -> str`` applies in-memory canonical
  formatting. ``tools.format`` is the namespace-aligned alias.
- ``validate_text(source, source_name="<memory>", options=None)`` and
  ``validate_file(path, project=False)`` return ``ValidationResult``.
- ``lint_text(...)``, ``lint_file(path, project=False)``, and
  ``lint_environment(env, options=None)`` return ``LintResult``.
- ``FormatOptions``, ``ValidationOptions``, ``ValidationResult``,
  ``LintOptions``, and ``LintResult`` configure and describe those runs.
- ``scinumtools3.dip.inspect`` re-exports the inspection and record-query API;
  ``scinumtools3.dip.tools`` re-exports the formatter, validator, and linter.

Comparison, adapters, and command facade
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

- ``compare(before, after, options)``, ``compare_diph5(before, after,
  options)``, and ``render_comparison(result, max_details=50)``.
- ``ComparisonOptions`` fields ``scope`` and ``max_array_examples``;
  ``ComparisonScope.Effective`` and ``Full``.
- ``Adapter``, ``AdapterContext``, ``OutputPlan``, ``resolve_output_plan``,
  ``run_adapter``, ``run_adapter_project``, and ``run_adapter_snapshot``.
- ``Adapter.plan(env, context)``, ``plan_resolved(env, outputs, context)``,
  and ``describe_outputs(env, outputs)``.
- ``AdapterContext.add_text(path, text)``, ``add_binary(path, data)``, and
  ``add_stream(path, callback)``.
- ``OutputPlan.add_node``, ``replace_node``, ``add_value``, ``replace_value``,
  ``select``, and ``mappings``; ``OutputMapping`` exposes ``id``, ``target``,
  ``key``, ``source_path``, ``rule``, ``origin``, ``replacements``,
  ``dependencies``, ``active``, ``value``, and ``value_node``.
- ``ExistingOutputPolicy.Reject``, ``ReplaceRegistered``, and
  ``SyncRegistered``.
- ``scinumtools3.api.dip.DIPParse()`` provides ``argument_add(add_type,
  values)``, ``argument_request(path)``, ``argument_load(file)``,
  ``argument_save(file)``, ``argument_generate(format, file)``,
  ``argument_tags(tags)``, ``argument_print()``, ``argument_value(type="")``,
  and ``execute() -> str``.
- ``DIPCompare(before, after)`` provides ``set_options(options)``,
  ``set_max_details(count)``, ``compare() -> ComparisonResult``, and
  ``execute() -> str``.

Assignment editor
~~~~~~~~~~~~~~~~~

- ``EditSession(artifact, allow_unset_setup_values=False)``.
- ``contains_document(path) -> bool`` and ``document_text(path) -> str``.
- ``value_edit_targets(path) -> list[ValueEditTarget]``.
- ``preview_value(target, value, policy=ValueEditPolicy.LiteralOnly) -> PreviewResult``.
- ``save_value(target, value, policy=ValueEditPolicy.LiteralOnly) -> None``.
- ``ValueEditPolicy.LiteralOnly`` and ``ValueEditPolicy.ReplaceExpression``.
- ``ValueEditTarget`` read-only fields ``id``, ``path``, ``location``,
  ``document``, ``range``, ``value_text``, ``literal``, ``unavailable_reason``;
  ``editable() -> bool``. ``SourceRange`` exposes ``begin`` and ``end``.
- ``InspectedSourceLocation`` fields ``role``, ``source`` (``SourceInfo``),
  ``line``, ``logical_source_name``, ``logical_line``, ``modification_index``,
  ``embedded_registration``, and ``source_text_available``.
- ``SourceLocationRole`` values ``Source``, ``Declaration``, ``Modification``,
  ``Override``, ``Definition``, and ``Registration``.
