# C binding

Scientific file extraction is available through `snt/c/pattern.h`, mapping
`snt::dip::pattern::Extractor` to an owned command and independent result.
It supports HDF5 and NetCDF-4 through the existing native HDF5 adapter.
See the [pattern guide](../../docs/source/modules/dip/patterns.rst).

The C binding provides opaque handles over the public SNT C++ classes. Include
``snt/c/puq.h`` for PUQ operations, ``snt/c/dip.h`` for DIPL parsing, and
``snt/c/mat.h`` for native MAT objects and typed records.
The interface supports expression evaluation, unit conversion, formatted
output, explicit destruction, and C-compatible error reporting.

DIPL parsers start without optional function collections. Call
`snt_dip_parser_load_functions(parser, "materials", &error)` before parsing
to enable MAT functions. Repeated loads are harmless; errors use the usual
status/error contract.

Native MAT constructors `snt_mat_element_create`, `snt_mat_substance_create`,
and `snt_mat_material_create` correspond to C++ `Element`, `Substance`, and
`Material`. Their mass getters return owned `snt_puq_quantity` handles, shared
with PUQ conversion and formatting. `snt_mat_matter_spec` borrows optional
quantities for `*_set_matter`; inputs are copied and validated by the native
object. Unknown derived matter quantities return NULL on success. Free MAT
objects with the matching `*_free` function and quantities with
`snt_puq_quantity_free`.

The existing MAT evaluation functions return owned records containing the canonical typed
JSON representation. Query the required buffer with `snt_mat_result_json` and
a null buffer, copy the record into a sufficient buffer, and release it with
`snt_mat_result_free`. Optional matter arguments are PUQ quantity expressions.

Override bodies can be registered with `snt_dip_parser_add_override_string`.
`snt_dip_parser_add_override_file` reads such a body from a file and retains
its source path. `snt_dip_parser_is_overridden` reads the effective flag
after parsing or loading DIPH5. All three use the usual status/error contract.

`snt_dip_format_source` formats DIPL text with explicit options, while
`snt_dip_format_file` reads the nearest DIPfile's format settings. Both use the
usual required-buffer query and return UTF-8 text.

Register DIPL host callbacks with `snt_dip_parser_add_function_value` or
`snt_dip_parser_add_function_nodes` before parsing. Callbacks receive a scoped
context and result builder. Use `snt_dip_function_argument` or
`snt_dip_function_get_node` to obtain owned snapshots, readable with the same
node getters below. These snapshots may outlive the parser. Build values or
named nodes with `snt_dip_function_result_*`; all buffers are copied. The
`*_from_node` helpers preserve native data and, for node copies, metadata.
Return nonzero on failure and use `snt_dip_function_result_set_error` for a
copied diagnostic. User-data ownership transfers only on successful
registration; the optional destroy function runs once when the last native
owner is released. Never throw or unwind across the C ABI.

## Typed DIPL reads

After parsing or loading an environment, `snt_dip_environment_get_node`
returns an owned, read-only node handle. Free every node handle with
`snt_dip_node_free` before freeing its parser. Node handles store a path and
resolve it against the parser's current environment.

Use `snt_dip_node_get_kind` and `snt_dip_node_get_size` to inspect the tree.
`snt_dip_node_get_entry` traverses groups, maps, and lists in recorded order;
it returns a child handle and a name for groups and maps, or an empty name for
list elements. Pass a null result pointer to request only a name. Groups also
expose named children, maps expose sorted keys and keyed items, and lists
expose indexed elements. `snt_dip_node_get_type` and the typed getters read
primitive values and flattened array elements. `snt_dip_node_get_value_size`
returns the scalar/array element count; typed `_at` getters read an element by
zero-based index. Array dimensions are available through `snt_dip_node_get_shape`.

`snt_dip_node_get_node_type` returns the DIPL node type name independently of
the primitive value type. For links, `snt_dip_node_get_link_target` returns the
source name and target path; the source is empty for a local link. Traversal
through a link keeps the requested alias path while reads resolve to the
canonical target.

```c
snt_dip_node *node = NULL;
snt_dip_error error = {0};
if (snt_dip_environment_get_node(dip, "simulation.steps", &node, &error) == 0) {
    int64_t steps = 0;
    if (snt_dip_node_get_int64(node, &steps, &error) == 0) {
        /* use steps */
    }
    snt_dip_node_free(node);
}
```

String, path, and metadata getters accept a caller-owned buffer. Pass `NULL`
and capacity zero to query the required byte count, including the terminating
NUL, then call again with a sufficiently large buffer. Strings are UTF-8.
Filesystem path inputs are also UTF-8 on every platform, including Windows.
Metadata access returns effective metadata on the requested node, including
explicit groups, collections, items, and values, plus metadata inherited by
schema members. Scalar metadata is accessed by DIPL name
(such as `rationale`); list metadata includes `native`, `requires`, `conflicts`,
`implies`, `see`, and `example`. Use `snt_dip_node_has_metadata` to distinguish
unset metadata from an explicitly empty value.

`snt_dip_node_get_provenance` copies the value's source name, line, and source
code, plus override source information when present. The typed API is an
incremental C ABI surface; it does not yet expose schema definitions.

`snt_dip_node_has_units` and `snt_dip_node_get_units` expose the node's
formatted unit expression. `snt_dip_node_is_overridden` reports whether an
explicit override supplied its effective value. Nodes with `!options` expose
their option count and indexed formatted values, labels, and unit expressions.
