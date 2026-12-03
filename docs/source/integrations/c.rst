:orphan:

C bindings
==========

Start with the module-specific guides for basic examples, common workflows,
and binding limitations: :doc:`PUQ <../modules/puq/interfaces/c>`,
:doc:`MAT <../modules/mat/interfaces/c>`, and
:doc:`DIP <../modules/dip/interfaces/c>`. This compatibility reference
retains shared setup details and additional examples for existing links.

.. note::

   The C bindings are experimental and still under development. The interface
   is incomplete, and function signatures and behavior may change in future
   releases.

The C binding exposes PUQ quantities through ``<snt/c/puq.h>``, DIPL parsing
through ``<snt/c/dip.h>``, and native MAT objects and records through ``<snt/c/mat.h>``.
It uses opaque handles: C applications hold pointers to SNT objects and
operate on them through functions, while the implementation remains in C++.

Getting started
---------------

Build and install SciNumTools with ``ENABLE_BINDING_C=ON`` (the default)
and the PUQ and DIP modules enabled. See :doc:`../installation` for the
source build instructions. In a consuming CMake project, link to ``snt-c``:

.. code-block:: cmake

   cmake_minimum_required(VERSION 3.22)
   project(snt_c_example LANGUAGES C CXX)

   find_package(snt CONFIG REQUIRED)
   add_executable(snt-c-example main.c)
   target_link_libraries(snt-c-example PRIVATE snt-c)
   set_target_properties(snt-c-example PROPERTIES LINKER_LANGUAGE CXX)

The C++ linker supplies the runtime needed by the underlying C++ libraries;
the application source can remain C.

Quantities and units
--------------------

Use ``snt_puq_quantity_eval`` to evaluate a PUEL expression,
``snt_puq_quantity_convert`` to create a quantity in the requested units, and
``snt_puq_quantity_format`` to write its textual representation into a buffer.
This complete example converts metres to centimetres:

.. literalinclude:: ../../../examples/puq/CBinding/main.c
   :language: c

Materials and chemical compositions
-----------------------------------

When MAT and the API facade are enabled, ``snt_mat_element_eval``,
``snt_mat_substance_eval``, and ``snt_mat_material_eval`` return owned opaque
records. Optional matter arguments are PUQ quantity expressions; pass ``NULL``
or an empty string to omit one. ``snt_mat_result_json`` writes the typed record
as UTF-8 JSON using the same snapshot convention as DIPL string getters:
first query the required size with a null buffer, then copy into a sufficient
buffer. Free every record with ``snt_mat_result_free``.

.. code-block:: c

   snt_mat_result* result = NULL;
   snt_mat_error error = {0};
   if (snt_mat_substance_eval("H2O", 1, NULL, "997*kg/m3", "1*L", NULL,
                              &result, &error) == 0) {
       size_t required = 0;
       snt_mat_result_json(result, NULL, 0, &required, &error);
       /* Allocate required bytes, then copy the JSON record. */
       snt_mat_result_free(result);
   }

DIPL parameters
---------------

The comparison ABI in ``<snt/c/dip.h>`` returns an owned handle with summary
counts and indexed differences. String and index pointers from
``snt_dip_comparison_get`` remain valid until the handle is freed. To render
text, first call ``snt_dip_comparison_render_text`` with a null buffer and
zero capacity to obtain the required size, including the terminating NUL.

.. code-block:: c

   snt_dip_comparison* result = NULL;
   snt_dip_error error = {0};
   if (snt_dip_compare_files("before.diph5", "after.diph5",
           SNT_DIP_COMPARE_EFFECTIVE, 3, &result, &error) == 0) {
       size_t added, removed, changed;
       snt_dip_comparison_summary(result, &added, &removed, &changed, &error);
       snt_dip_comparison_free(result);
   }

See :ref:`DIPH5 comparison <dip-diph5-comparison>` for scope semantics.

Create a parser with ``snt_dip_parser_create``, add definitions with
``snt_dip_parser_add_string`` or ``snt_dip_parser_add_file``, and call
``snt_dip_parser_parse``. Then retrieve a value as text with
``snt_dip_parser_get``. Pass a node path such as
``answer`` or ``project.name`` without a leading ``?``:

.. literalinclude:: ../../../examples/dip/CBinding/main.c
   :language: c

To load a DIPfile manifest, replace the individual input calls with
``snt_dip_parser_add_project(dip, "DIPfile", &error)`` before parsing. See
:doc:`DIPfile projects <../modules/dip/projects>` for the format.

For uniform hierarchy traversal, call ``snt_dip_node_get_size`` and then
``snt_dip_node_get_entry`` for each zero-based position. It returns a node
handle and its name for group children or map items. List elements return an
empty name; their position is their index. Recorded entries follow declaration
order; unrecorded implied-group children are sorted by name.
Query the name buffer size with ``NULL`` and capacity zero, then free each
returned node with ``snt_dip_node_free``.

Registering schemas
-------------------

Use ``snt_dip_parser_add_schema_string`` or ``snt_dip_parser_add_schema_file``
with an explicit schema name and a body without a ``$schema`` wrapper:

.. code-block:: c

   snt_dip* parser = NULL;
   snt_dip_error error = {0};
   if (snt_dip_parser_create(&parser, &error) == 0) {
       if (snt_dip_parser_add_schema_string(parser, "settings", "value int = 42", &error) == 0 &&
           snt_dip_parser_add_string(parser, "physics : settings", &error) == 0) {
           int status = snt_dip_parser_parse(parser, &error);
           /* Handle status and inspect physics.value. */
       }
       snt_dip_parser_free(parser);
   }

The file variant takes ``(parser, name, path, error)``. Both functions use the
same return codes and error structure as the other parser functions.

Overriding values
-----------------

``snt_dip_parser_add_override_string(parser, body, error)`` accepts unwrapped
``path = value`` modifications before parsing. Use
``snt_dip_parser_add_override_file(parser, path, error)`` to read the body from
a file. Registration is atomic and file provenance retains the source path.

After parsing or loading DIPH5, call
``snt_dip_parser_is_overridden(parser, path, &result, error)`` to inspect the
override flag. ``result`` is 1 for an overridden value and 0 otherwise.

Environment persistence
-----------------------

Use ``snt_dip_environment_save`` and ``snt_dip_environment_load`` with a DIP
handle, a ``const char*`` filename, and an ``snt_dip_error`` object. They
return zero on success, using the same error convention as parsing.
See :doc:`Environment persistence <../modules/dip/persistence>` for the
DIPH5 format and current limitations.

Generating static parameters
----------------------------

After parsing or loading an environment, call
``snt_dip_environment_generate`` with an ``snt_dip_export_format`` and an
output path. It follows the normal C binding error convention:

.. code-block:: c

   snt_dip_error error = {0};
   if (snt_dip_environment_generate(
           dip, SNT_DIP_EXPORT_CPP, "parameters.hpp", &error) != 0) {
       fprintf(stderr, "%s\n", error.message);
   }

The supported C ABI formats are ``SNT_DIP_EXPORT_CPP``,
``SNT_DIP_EXPORT_C``, ``SNT_DIP_EXPORT_FORTRAN``, ``SNT_DIP_EXPORT_RUST``,
``SNT_DIP_EXPORT_JULIA``, ``SNT_DIP_EXPORT_JSON``, and
``SNT_DIP_EXPORT_YAML``. See :doc:`Static parameter generation
<../modules/dip/generation>` for the generated representations.

Generating reports
------------------

After parsing or loading an environment, call
``snt_dip_environment_generate_report``. Use ``SNT_DIP_REPORT_TEX`` for TeX or
``SNT_DIP_REPORT_PDF`` for PDF:

Use ``snt_dip_parser_parse_with_graph(parser, 1, &error)`` when the report
should include calculation reads and branch decisions. The existing
``snt_dip_parser_parse`` keeps graph recording disabled. Both paths produce
the full parameter reference and schema contribution view.

.. code-block:: c

   snt_dip_error error = {0};
   if (snt_dip_environment_generate_report(
           dip, SNT_DIP_REPORT_TEX, "report.tex", "DIPfile",
           "introduction.tex", NULL, &error) != 0) {
       fprintf(stderr, "%s\n", error.message);
   }

Other format values are ``SNT_DIP_REPORT_MD``, ``SNT_DIP_REPORT_RST``,
``SNT_DIP_REPORT_HTML``, ``SNT_DIP_REPORT_TYP``, ``SNT_DIP_REPORT_TXT``, and
``SNT_DIP_REPORT_JSON``. They use Brief++ renderers without an external
tool. JSON is a ``briefpp/1`` document tree. Pass a null introduction path
for these formats; a LaTeX introduction is accepted only for TeX and PDF.

The input label, introduction path, and compiler name may be null. A null
compiler uses ``pdflatex`` for PDF output. The introduction file is a trusted
LaTeX fragment without a preamble. PDF generation returns an error if the
configured compiler is unavailable or fails. See :doc:`Generating DIP
reports <../modules/dip/report>` for report contents and DIPH5
limits.

To set cover fields, use ``snt_dip_environment_generate_report_with_options``:

.. code-block:: c

   snt_dip_report_options options = {0};
   options.title = "Mock Heat Flow Study";
   options.author = "Example Research Team";
   options.date = "2026-09-28";
   options.version = "1.0 demo";
   snt_dip_environment_generate_report_with_options(
       dip, SNT_DIP_REPORT_PDF, "report.pdf", &options, &error);

The default title is ``DIP parameter report``; an empty author appears as
``Not specified``. Date and version default to the local generation date and
SNT build version. See the :ref:`CreateReport example
<dip-create-report-example>` for the cover and linked contents page.

Errors and ownership
--------------------

Operations returning ``int`` return zero on success and nonzero on error.
Pass an ``snt_puq_error`` or ``snt_dip_error`` to receive the error code and message. The message is
owned by the library; copy it if it must survive a later error on the same
thread.

Release every created quantity with ``snt_puq_quantity_free`` and every parser
with ``snt_dip_parser_free``. Conversion creates a separate quantity, so both the
original and converted handles must be released. The free functions also
accept null pointers.

Output buffers belong to the caller. Their capacity must include space for
the terminating null character; insufficient capacity is reported as an
error.

Same operations across interfaces
---------------------------------

This complete C example performs the same PUQ conversion, MAT calculation,
and DIPL reads as the C++, Python, and Rust examples in the main README.
Use the README's ``parameters.dip`` and link against ``snt-c``.

.. code-block:: c

   #include <snt/c/puq.h>
   #include <snt/c/mat.h>
   #include <snt/c/dip.h>
   #include <inttypes.h>
   #include <stdio.h>

   static int print_quantity(const snt_puq_quantity* quantity, snt_puq_error* error) {
     char text[128];
     int status = snt_puq_quantity_format(quantity, text, sizeof(text), error);
     if (!status) puts(text);
     return status;
   }

   int main(void) {
     snt_puq_quantity *length = NULL, *feet = NULL, *molecular_mass = NULL;
     snt_mat_substance* water = NULL;
     snt_dip* parser = NULL;
     snt_dip_node *density = NULL, *steps = NULL;
     snt_puq_error puq_error = {0};
     snt_mat_error mat_error = {0};
     snt_dip_error dip_error = {0};
     double density_value = 0;
     int64_t step_count = 0;
     int status = snt_puq_quantity_create("3.048*m", &length, &puq_error) ||
         snt_puq_quantity_convert(length, "US_ft", &feet, &puq_error) ||
         print_quantity(feet, &puq_error) ||
         snt_mat_substance_create("H2O", &water, &mat_error) ||
         snt_mat_substance_get_component_mass(water, &molecular_mass, &mat_error) ||
         print_quantity(molecular_mass, &puq_error) ||
         snt_dip_parser_create(&parser, &dip_error) ||
         snt_dip_parser_add_file(parser, "parameters.dip", &dip_error) ||
         snt_dip_parser_parse(parser, &dip_error) ||
         snt_dip_environment_get_node(parser, "simulation.fluid.density", &density, &dip_error) ||
         snt_dip_node_get_double(density, &density_value, &dip_error) ||
         snt_dip_environment_get_node(parser, "simulation.time.steps", &steps, &dip_error) ||
         snt_dip_node_get_int64(steps, &step_count, &dip_error);
     if (status) fprintf(stderr, "%s\n", puq_error.message ? puq_error.message :
                         mat_error.message ? mat_error.message : dip_error.message);
     else printf("%g\n%" PRId64 "\n", density_value, step_count);
     snt_dip_node_free(steps);
     snt_dip_node_free(density);
     snt_dip_parser_free(parser);
     snt_mat_substance_free(water);
     snt_puq_quantity_free(molecular_mass);
     snt_puq_quantity_free(feet);
     snt_puq_quantity_free(length);
     return status;
   }
