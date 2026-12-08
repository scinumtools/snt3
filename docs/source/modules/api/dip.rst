.. _module-api-dip:

DIP commands
============

``DIPParse`` currently has an application-internal header under ``src/snt/api``
and is not installed. Its C++ examples require the matching source checkout's
``src`` directory on the include path; see :doc:`workflows`. Installed C++
consumers can use the native :doc:`DIP API <../dip/getting-started>` directly.

``DIPParse`` accepts DIPL inputs and requests, then executes them once.
Optional native function collections start disabled. Call
``parse.argument_functions({"materials"})`` before execution to enable MAT
functions for source or project input. It cannot accompany a DIPH5 load.

For example, parse a file and request one formatted value:

.. code-block:: cpp

   #include <snt/api/dip_parse.h>

   snt::api::DIPParse parse;
   parse.argument_add("file", {"config.dip"});
   parse.argument_request("build.python");
   parse.argument_value("bool");
   std::string value = parse.execute();

For a complete DIPfile manifest, use ``parse.argument_add("project",
{"DIPfile"})``. A project cannot be combined with other DIPL input
arguments; see :doc:`DIPfile projects <../dip/projects>`.

.. _api-dip-persistence:

Persisting an evaluated environment
------------------------------------

Use ``argument_save()`` to persist the full evaluated environment during
``execute()``. Use ``argument_load()`` instead of ``argument_add()`` to query
an existing DIPH5 file without reevaluating DIPL:

.. code-block:: cpp

   snt::api::DIPParse save;
   save.argument_add("string", {"simulation.steps int = 100"});
   save.argument_save("parameters.diph5");
   save.execute();

   snt::api::DIPParse load;
   load.argument_load("parameters.diph5");
   load.argument_request("simulation.steps");
   load.argument_value("integer");
   std::string steps = load.execute(); // "100\n"

Loading cannot be combined with DIPL file, string, source, or unit inputs.
Saving can accompany either parsing or loading and overwrites an existing
destination. Request and tag filters affect only text output, not the saved
environment. Output validation must succeed before saving. See
:doc:`DIP environment persistence <../dip/persistence>` for the format and its
limitations.

.. _api-dip-provenance:

Recording dependency provenance
-------------------------------

Call ``argument_record_dependency_graph()`` before ``execute()`` to retain the
effective reads used by calculations. The recorded graph is available to
inspection and is included in a saved DIPH5 snapshot. Semantic descriptions
and candidate previews can request the same recording through the
``DIPSemantic`` constructor.

.. code-block:: cpp

   snt::api::DIPParse parse;
   parse.argument_add("project", {"DIPfile"});
   parse.argument_record_dependency_graph();
   parse.argument_save("project.diph5");
   parse.execute();

.. _api-dip-compare:

Comparing DIPH5 snapshots
-------------------------

``DIPCompare`` loads two snapshots and returns a structured result or bounded
text summary:

.. code-block:: cpp

   #include <snt/api/dip_compare.h>

   snt::api::DIPCompare command("before.diph5", "after.diph5");
   auto result = command.compare();
   std::string summary = command.execute();

Set ``ComparisonOptions`` through ``set_options()`` to select full scope or
change the array sample size. ``set_max_details()`` bounds ``execute()``
output. ``compare()`` and ``execute()`` reuse the same result until comparison
options change. See :ref:`DIPH5 comparison <dip-diph5-comparison>` for the fields and
equality semantics.

.. _api-dip-semantic-json:

Semantic JSON for applications
------------------------------

``DIPSemantic`` exposes descriptions, discovery, and candidate previews as
versioned JSON. ``describe_json`` and ``list_json`` accept a DIPfile, DIPL
file, or DIPH5 snapshot. ``preview_json`` accepts a DIPfile or DIPL file and
returns validation diagnostics plus a bounded diff. An invalid candidate is
represented in JSON with ``candidate_valid: false``.
Pass ``true`` as the second ``DIPSemantic`` constructor argument to record
dependencies while parsing. Descriptions and lists reuse the same evaluated
environment; call ``reload()`` after the input changes. Previews evaluate
their baseline and candidate separately. Snapshots use their saved graph.

.. code-block:: cpp

   #include <snt/api/dip_semantic.h>

   snt::api::DIPSemantic model("DIPfile");
   auto description = model.describe_json("simulation.steps");
   auto selected = model.list_json("?simulation.");
   auto candidate = model.preview_json({
       {snt::dip::PreviewOverride::Kind::Text, "simulation.steps = 200"}
   });

For typed C++ results, use :doc:`the DIP inspection and preview functions
<../dip/inspection>` directly.

``records_json(query)`` returns the existing bounded JSON record contract for
map and list collections. ``records_text(query, dip::RecordFormat::Tsv,
header)`` and ``records_text(query, dip::RecordFormat::Nul)`` format scalar
columns using the same cached environment. Set ``query.fields`` in output
order and ``query.limit = std::nullopt`` to export all matching rows as text.
JSON keeps its default limit of 100 and maximum of 1000. The CLI uses these
native methods for ``snt dip records --format json|tsv|nul``.

.. _api-dip-generate:

Generating static parameters
----------------------------

Use ``argument_generate()`` to export static parameters during
``execute()``. Its format is one of ``cpp``, ``c``, ``fortran``, ``rust``,
``julia``, ``json``, or ``yaml``:

.. code-block:: cpp

   snt::api::DIPParse generate;
   generate.argument_add("file", {"parameters.dip"});
   generate.argument_generate("cpp", "parameters.hpp");
   generate.execute();

Generation can follow parsing or DIPH5 loading, and can accompany saving.
It always exports the complete evaluated environment; request and tag filters
only affect text output. See :doc:`Static parameter generation
<../dip/generation>` for the generated representations.

.. _api-dip-report:

Generating reports
------------------

``snt::api::generate_dip_report`` takes an evaluated environment and writes
a report in TeX, PDF, Markdown, reStructuredText, HTML, Typst, plain text,
or Brief++ document JSON. Parse a DIPfile project, then choose the output format:

.. code-block:: cpp

   #include <snt/api/dip_report.h>
   #include <snt/dip/dip.h>

   snt::dip::DIP parser;
   parser.add_project("DIPfile");
   auto env = parser.parse();

   snt::dip::report::ReportOptions options;
   options.title = "Simulation parameters";
   options.author = "Example Research Team";
   options.input_label = "DIPfile";
   options.introduction_file = "introduction.tex"; // optional LaTeX fragment

   snt::api::generate_dip_report(
       env, snt::dip::report::ReportFormat::Tex, "report.tex", options);

   options.tex_compiler = "pdflatex";
   snt::api::generate_dip_report(
       env, snt::dip::report::ReportFormat::Pdf, "report.pdf", options);

   options.introduction_file.clear(); // Raw LaTeX is only for TeX/PDF.
   snt::api::generate_dip_report(
       env, snt::dip::report::ReportFormat::Html, "report.html", options);

TeX output needs no external tool. PDF output runs the configured local TeX
compiler and reports an error if it is unavailable. The API also accepts an
environment loaded from DIPH5, with only the provenance retained in that
file. See :doc:`C++ report generation <../dip/report>` for cover options,
report content, and a DIPH5 example, or the :ref:`CreateReport example
<dip-create-report-example>` for a generated PDF.

.. _api-dip-tools:

Validating, formatting, and guided setup
----------------------------------------

The source-tooling workflows used by ``snt dip`` are also available through
the API module. ``validate_dip_file`` checks a DIPL file or DIPfile project
through the native parser, ``lint_dip_file`` adds advisory findings, and
``format_dip_file`` returns canonical text without changing values or
declaration order. ``DIPSetup`` collects guided setup answers, validates the
combined overrides, and saves or registers them as one project override.

.. code-block:: cpp

   #include <snt/api/dip_format.h>
   #include <snt/api/dip_lint.h>
   #include <snt/api/dip_setup.h>
   #include <snt/api/dip_validate.h>

   auto validation = snt::api::validate_dip_file("config.dip");
   auto lint = snt::api::lint_dip_file("config.dip");
   std::string formatted = snt::api::format_dip_file("config.dip");

   snt::api::DIPSetup setup("DIPfile");
   setup.answer("simulation.steps", "200");
   auto candidate = setup.preview();
   setup.save_and_register("setup-overrides.dip");

See the :doc:`developer-tools guide <../../integrations/devtools>` for the
matching CLI commands and their output contracts.

The :doc:`generated DIP command declarations <../../api/cpp/api/dip>` and
:ref:`report declaration <cpp-api-report-generation>` provide the member
reference. API errors use the SNT exception hierarchy; see the
:doc:`exception declarations <../../api/cpp/api/errors>`.
