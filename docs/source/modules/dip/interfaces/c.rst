.. _dip-c:

C ABI
=====

Create a parser, register sources, and request values through the opaque DIP
handle.

Basic examples
--------------

Parse text and read one value. Link these C examples against ``snt-c``:

.. code-block:: c

   #include <snt/c/dip.h>
   #include <stdio.h>

   int main(void) {
       snt_dip* parser = NULL;
       snt_dip_error error = {0};
       char value[128];
       int failed = snt_dip_parser_create(&parser, &error) ||
                    snt_dip_parser_add_string(parser, "steps int = 100", &error) ||
                    snt_dip_parser_parse(parser, &error) ||
                    snt_dip_parser_get(parser, "steps", value, sizeof(value), &error);
       if (failed) fprintf(stderr, "%s\n", error.message);
       else puts(value);  /* 100 */
       snt_dip_parser_free(parser);
       return failed;
   }

Register an override before parsing:

.. code-block:: c

   #include <snt/c/dip.h>
   #include <stdio.h>

   int main(void) {
       snt_dip* parser = NULL;
       snt_dip_error error = {0};
       char value[128];
       int failed = snt_dip_parser_create(&parser, &error) ||
                    snt_dip_parser_add_string(parser, "steps int = 100", &error) ||
                    snt_dip_parser_add_override_string(parser, "steps = 200", &error) ||
                    snt_dip_parser_parse(parser, &error) ||
                    snt_dip_parser_get(parser, "steps", value, sizeof(value), &error);
       if (failed) fprintf(stderr, "%s\n", error.message);
       else puts(value);  /* 200 */
       snt_dip_parser_free(parser);
       return failed;
   }

Common workflows
----------------

.. list-table::
   :header-rows: 1

   * - Task
     - Call chain
     - Result
   * - Create and evaluate
     - ``snt_dip_parser_create``; ``add_*``; ``snt_dip_parser_parse``
     - Owned ``snt_dip*`` and success status
   * - Read a scalar as text
     - ``snt_dip_parser_get``
     - Caller-owned buffer
   * - Traverse a hierarchy
     - ``snt_dip_environment_get_node``; ``get_size``; ``get_entry``
     - Owned ``snt_dip_node*`` handles
   * - Read typed values or arrays
     - ``snt_dip_node_get_*`` and ``snt_dip_node_copy_*_array``
     - C scalar or caller-owned array
   * - Register host functions
     - ``snt_dip_parser_add_function_value`` or ``add_function_nodes``;
       read argument nodes; fill the callback result
     - Computed value or generated nodes during parsing
   * - Persist, export, or report
     - ``snt_dip_environment_save``; ``generate``; ``generate_report``
     - DIPH5, generated source, or report file
   * - Compare snapshots
     - ``snt_dip_compare_files``; ``comparison_summary``; ``comparison_get``
     - Owned ``snt_dip_comparison*`` and borrowed entries
   * - Release owned objects
     - ``snt_dip_node_free``; ``snt_dip_comparison_free``;
       ``snt_dip_parser_free``
     - No result; free nodes before their parser

.. code-block:: c

   snt_dip* dip = NULL;
   snt_dip_error error = {0};
   int failed = snt_dip_parser_create(&dip, &error) ||
                snt_dip_parser_add_string(dip, "steps int = 100", &error) ||
                snt_dip_parser_parse(dip, &error) ||
                snt_dip_environment_save(dip, "run.diph5", &error);
   if (failed) {
       fprintf(stderr, "%s\n", error.message);
   } else {
       snt_dip_comparison* changes = NULL;
       size_t added = 0, removed = 0, changed = 0;
       if (snt_dip_compare_files("before.diph5", "run.diph5",
               SNT_DIP_COMPARE_EFFECTIVE, 3, &changes, &error) == 0) {
           snt_dip_comparison_summary(changes, &added, &removed, &changed, &error);
           printf("%zu changed\n", changed);
           snt_dip_comparison_free(changes);
       }
   }
   snt_dip_parser_free(dip);

Host functions
~~~~~~~~~~~~~~

Register value or node callbacks before parsing. The core applies the same
argument rules, reference resolution, units, and target validation as C++.
Callbacks run synchronously. Read arguments using the standard node getters:

.. code-block:: c

   static int twice(const snt_dip_function_context* context,
                    snt_dip_function_result* result, void* user_data) {
       snt_dip_error error = {0};
       snt_dip_node* argument = NULL;
       int64_t value = 0;
       if (snt_dip_function_argument_count(context) != 1) {
           snt_dip_function_result_set_error(result, "twice expects one argument", &error);
           return 1;
       }
       int status = snt_dip_function_argument(context, 0, &argument, &error);
       if (!status) status = snt_dip_node_get_int64(argument, &value, &error);
       snt_dip_node_free(argument);
       if (status) return status;
       if (value > INT64_MAX / 2 || value < INT64_MIN / 2) {
           snt_dip_function_result_set_error(result, "integer overflow", &error);
           return 1;
       }
       value *= 2;
       return snt_dip_function_result_set_value(
           result, SNT_DIP_VALUE_INT64, &value, 1, NULL, 0, NULL, &error);
   }

Register ``twice`` with
``snt_dip_parser_add_function_value(dip, "twice", twice, NULL, NULL, &error)``
and evaluate ``answer int = twice(21)`` to obtain ``42``.

The callback context and result builder are borrowed for the invocation.
``snt_dip_function_argument`` and ``snt_dip_function_get_node`` return owned,
independent value-node snapshots. Free them with ``snt_dip_node_free``; these
snapshots may outlive both callback and parser. References retain units, shape,
type, and metadata; literals produce unnamed nodes. ``get_node`` reads an
already-evaluated local value and participates in dependency recording.

Return zero after setting a value result or appending generated nodes.
Result builders copy all buffers. Rank zero means a scalar with one value;
array dimensions must multiply to the supplied element count. Supported
primitive buffers are ``int`` booleans, ``int64_t``, ``uint64_t``, ``double``,
or an array of UTF-8 string pointers. Empty arrays allow a null value buffer.
The ``*_from_node`` builders preserve existing native data; copying a complete
node also preserves its metadata. Explicit ``none`` nodes may be read as
arguments with ``snt_dip_node_has_value``.

On failure, return nonzero; ``snt_dip_function_result_set_error`` copies a
custom diagnostic. Callback code must not throw or unwind across C, and must
not reenter parsing on the same parser. Registration takes ownership of
``user_data`` only on success. Its optional destroy function runs once after
all native owners of the registration are released. Functions are executable
host state and are not restored from DIPH5.

Every node returned by ``snt_dip_node_get_child``, ``get_item``, ``get_element``,
or ``get_entry`` is independently owned. Free it with ``snt_dip_node_free``
before the parser. Comparison strings and index pointers borrow the comparison
handle and remain valid only until ``snt_dip_comparison_free``.

See the :doc:`C binding guide <../../../integrations/c>` and
:doc:`C API reference <../../../api/c_dip>`.

**DIPL developer tools.** The C ABI parses and evaluates DIPL and reports
parser diagnostics through ``snt_dip_error``. It does not currently expose
formatter, validator, or linter entry points. Use the CLI or the C++ tools for
those operations.

Current limitations and differences
-----------------------------------

Compared with the canonical C++ implementation:

- The ABI exposes opaque parser and node handles, typed scalar/array getters,
  metadata, host callbacks, persistence, export, reports, and snapshot comparison. It does not
  expose adapters, semantic descriptions/previews, or the
  C++ editing, guided-setup, and experiment classes.
- Dependency graphs can be recorded for persistence and reports, but the ABI
  has no graph-traversal interface.
- Standalone formatter, validator, and linter entry points are absent; parsing
  reports validation errors. Use the CLI or C++ tooling API for source tools.
  Callers manage buffers and free handles; errors use return codes.

Binding reference
-----------------

This is a lookup index, not a sequence to read from top to bottom. Use
`Common workflows` above to choose a task, then find the exact C function
below. Integer-returning calls return zero on success. Output handles and
buffers are passed by pointer; a nonzero result reports ``code`` and
``message`` through ``snt_dip_error``.

Parser and input registration
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

- ``snt_dip_parser_create(&dip, &error)`` and ``snt_dip_parser_free(dip)``.
- ``snt_dip_parser_add_string`` and ``snt_dip_parser_add_file``.
- ``snt_dip_parser_add_source(dip, name, path, &error)`` registers a named
  source; ``snt_dip_parser_add_unit`` registers a named unit.
- ``snt_dip_parser_add_schema_string``, ``snt_dip_parser_add_schema_file``,
  ``snt_dip_parser_add_override_string``, and
  ``snt_dip_parser_add_override_file``.
- ``snt_dip_parser_add_project``, ``snt_dip_parser_parse``, and
  ``snt_dip_parser_parse_with_graph``.
- ``snt_dip_parser_get(dip, path, buffer, capacity, &error)`` and
  ``snt_dip_environment_get_node(dip, path, &node, &error)``.

Host function callbacks
~~~~~~~~~~~~~~~~~~~~~~~

- ``snt_dip_parser_load_functions(parser, "materials", &error)`` explicitly
  enables the optional materials collection before parsing. No optional
  collections are enabled by default; repeated loads are harmless.
  The name ``"hdf5"`` enables dataset and attribute reads from the HDF5 adapter;
  see :doc:`../basic-usage` for signatures and raw-read behavior.
- ``snt_dip_parser_add_function_value`` and ``snt_dip_parser_add_function_nodes``
  register a ``snt_dip_function_callback`` with optional
  ``snt_dip_function_destroy`` and user data.
- ``snt_dip_function_argument_count`` returns the positional argument count.
- ``snt_dip_function_argument`` and ``snt_dip_function_get_node`` return owned
  snapshots readable with the standard node API.
- ``snt_dip_function_result_set_value`` and
  ``snt_dip_function_result_set_value_from_node`` supply value results.
- ``snt_dip_function_result_add_node`` and
  ``snt_dip_function_result_add_node_from_node`` append named node results.
- ``snt_dip_function_result_set_error`` copies a callback diagnostic.

Node hierarchy and values
~~~~~~~~~~~~~~~~~~~~~~~~~

- ``snt_dip_node_get_kind``, ``snt_dip_node_get_node_type``,
  ``snt_dip_node_get_path``, and ``snt_dip_node_get_link_target``.
- ``snt_dip_node_get_child``, ``snt_dip_node_get_item``,
  ``snt_dip_node_get_key``, ``snt_dip_node_get_element``, and
  ``snt_dip_node_get_entry``.
- ``snt_dip_node_get_size``, ``snt_dip_node_get_type``,
  ``snt_dip_node_get_shape``, and ``snt_dip_node_get_value_size``.
- ``snt_dip_node_has_value`` distinguishes ``none`` from a present value;
  ``snt_dip_node_is_array`` distinguishes array declarations from scalars.
- ``snt_dip_node_get_bool``, ``snt_dip_node_get_int64``,
  ``snt_dip_node_get_uint64``, ``snt_dip_node_get_double``, and
  ``snt_dip_node_get_string``.
- ``snt_dip_node_get_bool_at``, ``snt_dip_node_get_int64_at``,
  ``snt_dip_node_get_uint64_at``, ``snt_dip_node_get_double_at``, and
  ``snt_dip_node_get_string_at``.
- ``snt_dip_node_copy_bool_array``, ``snt_dip_node_copy_int64_array``,
  ``snt_dip_node_copy_uint64_array``, ``snt_dip_node_copy_double_array``, and
  ``snt_dip_node_copy_string_array`` copy whole arrays.
- ``snt_dip_node_get_provenance``, ``snt_dip_node_get_metadata``,
  ``snt_dip_node_has_metadata``, ``snt_dip_node_get_metadata_list_size``, and
  ``snt_dip_node_get_metadata_list_item``.
- ``snt_dip_node_has_units``, ``snt_dip_node_get_units``,
  ``snt_dip_node_is_overridden``, and ``snt_dip_node_free``.

Options, persistence, export, and comparison
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

- ``snt_dip_node_get_option_count``, ``snt_dip_node_get_option_value``,
  ``snt_dip_node_get_option_label``, and ``snt_dip_node_get_option_units``.
- ``snt_dip_parser_is_overridden``, ``snt_dip_environment_load``, and
  ``snt_dip_environment_save``.
- ``snt_dip_environment_get_source_count``,
  ``snt_dip_environment_get_source_path``, and
  ``snt_dip_environment_get_source_name``.
- ``snt_dip_environment_generate``,
  ``snt_dip_environment_generate_report``, and
  ``snt_dip_environment_generate_report_with_options``.
- ``snt_dip_compare_files``, ``snt_dip_comparison_summary``,
  ``snt_dip_comparison_count``, ``snt_dip_comparison_get``,
  ``snt_dip_comparison_render_text``, and ``snt_dip_comparison_free``.

Pass ``SNT_DIP_COMPARE_EFFECTIVE`` or ``SNT_DIP_COMPARE_FULL`` to comparisons.
Generated parameter lists use the ``SNT_DIP_EXPORT_*`` constants and reports
use the ``SNT_DIP_REPORT_*`` constants; ``snt_dip_difference.kind`` is one of
``SNT_DIP_DIFFERENCE_ADDED``, ``REMOVED``, or ``CHANGED``.
