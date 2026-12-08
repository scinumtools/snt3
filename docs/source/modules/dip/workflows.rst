.. _dip-workflows:

Workflows
=========

These examples combine the native DIP calls into common tasks. The detailed
pages cover query syntax, ownership rules, persistence formats, and generated
outputs.

.. _dip-workflow-load-project:

Evaluate input and read a value
-------------------------------

Register inline source, evaluate it, and inspect a known path:

.. code-block:: cpp

   #include <snt/dip/dip.h>

   snt::dip::DIP parser;
   parser.add_string(
       "physics\n"
       "  distance float = 12 m\n"
       "  duration float = 3 s\n"
       "  speed float = ({?physics.distance} / {?physics.duration}) m/s\n"
   );
   snt::dip::Environment env = parser.parse();

   double speed = env["physics.speed"].as<double>();      // Output: e.g. 4
   std::string units = env["physics.speed"].units();      // Output: "m*s-1"

See :doc:`DIPfile projects <projects>` for the manifest format and
:doc:`Parsing and environments <basic-usage>` for direct source registration.

.. _dip-workflow-override:

Apply an override before evaluation
-----------------------------------

Register an override before calling ``parse()`` so dependent values use the
replacement:

.. code-block:: cpp

   snt::dip::DIP parser;
   parser.add_string(
       "simulation\n"
       "  resolution int = 512\n"
       "  cells int = ({?simulation.resolution} * 2)\n"
   );
   parser.add_override_string("simulation.resolution = 1024\n");

   snt::dip::Environment env = parser.parse();
   int resolution = env["simulation.resolution"].as<int>();  // Output: 1024
   int cells = env["simulation.cells"].as<int>();            // Output: 2048

The target must exist and the replacement must satisfy its type, units, and
constraints. See :ref:`Overriding initial values <dip-overrides>` for inline
and file-based overrides and their provenance behavior.

.. _dip-workflow-inspect:

Discover and inspect nodes
--------------------------

Use an inspector when the path is not known in advance:

.. code-block:: cpp

   #include <snt/dip/inspect/inspector.h>

   snt::dip::Inspector view{env};
   snt::dip::TagFilter filter;
   filter.all = {"export"};

   for (const auto& node : view.select("?physics.", filter))
       std::cout << node->path.name << ": " << node->to_string() << "\n";
   // Output: speed: 4*m*s-1

See :doc:`Inspection <inspection>` for descriptions, previews, table
inspection, provenance, and dependency graphs.

.. _dip-workflow-persist:

Persist, export, or report
--------------------------

An evaluated environment can be reused without parsing the original inputs:

.. code-block:: cpp

   env.save("run.diph5");                                      // Output: writes run.diph5
   env.generate(snt::dip::ExportFormat::CPP, "parameters.hpp"); // Output: writes parameters.hpp

See :doc:`Environment persistence <persistence>` for the DIPH5 contract,
:doc:`Static parameter generation <generation>` for export formats, and
:doc:`C++ report generation <report>` for report output.

.. _dip-workflow-compare:

Compare evaluated environments
------------------------------

Load two DIPH5 snapshots and compare their effective values or complete
evaluated state:

.. code-block:: cpp

   #include <snt/dip/comparison.h>

   snt::dip::ComparisonOptions options;
   options.scope = snt::dip::ComparisonScope::Effective;
   auto changes = snt::dip::compare_diph5(
       "before.diph5", "run.diph5", options);  // Output: changed entries in `changes`

Use the effective scope for values that affect the result, or the full scope
when changes to declarations and metadata also matter. See :ref:`DIPH5
comparison <dip-diph5-comparison>` for scope and array-difference semantics.
