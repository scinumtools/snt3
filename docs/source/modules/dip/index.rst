.. _dip-dimensional-input-parameters:

DIP — Dimensional Input Parameters
----------------------------------

DIP turns scientific inputs into a structured, self-describing parameter model.
Through DIPL, values can carry types, units, defaults, constraints,
expressions, dependencies, schemas, and provenance in one consistent
definition. DIP is built on VAL, EXS, and PUQ; MAT calculations are available
through an optional function collection, and a separate HDF5 adapter provides
DIPH5 persistence without adding HDF5 to the language core.

See it in action
~~~~~~~~~~~~~~~~

Evaluate a small DIPL source and read a known value:

.. code-block:: cpp

   #include <iostream>
   #include <snt/dip/cursor.h>
   #include <snt/dip/dip.h>

   int main() {
       snt::dip::DIP parser;
       parser.add_string(
           "distance float = 12 m\n"
           "duration float = 3 s\n"
           "speed float = ({?distance} / {?duration}) m/s\n"
       );

       snt::dip::Environment env = parser.parse();
       std::cout << env["speed"].as<double>() << "\n";  // Output: 4
       return 0;
   }

See :ref:`Build and run <dip-build-and-run>` for the complete CMake recipe and
the optional HDF5 linkage requirement.

Start here
~~~~~~~~~~

- :ref:`Understand the model <dip-concepts>` — parser, environment, cursor,
  inspection, schemas, overrides, projects, and snapshots.
- :ref:`Build the first C++ example <dip-first-parse>` — register DIPL text,
  evaluate it, and read a known value.
- **Choose an interface:** :doc:`Python <interfaces/python>`,
  :doc:`C ABI <interfaces/c>`, :doc:`Rust <interfaces/rust>`,
  :doc:`WebAssembly/JavaScript <interfaces/web>`, or
  :doc:`command line <interfaces/cli>`. Application interfaces are compared in
  the matrix below.

.. toctree::
   :maxdepth: 1
   :hidden:

   concepts
   getting-started
   workflows
   basic-usage
   projects
   inspection
   editing
   persistence
   traceability
   generation
   patterns
   adapters
   report
   ../../integrations/cmake
   ../../integrations/devtools
   ../../integrations/viewer
   limits

.. toctree::
   :maxdepth: 1
   :hidden:

   interfaces/python
   interfaces/c
   interfaces/rust
   interfaces/web
   interfaces/cli

Most common workflows
~~~~~~~~~~~~~~~~~~~~~

The :ref:`Workflows <dip-workflows>` page shows how project loading, overrides,
inspection, persistence, and comparison compose in native code.

* :ref:`Load a DIPfile project and read a value <dip-workflow-load-project>`
* :ref:`Apply overrides and review the resulting changes <dip-workflow-override>`
* :ref:`Collect and validate guided setup answers <dip-project-guided-setup>`
* :ref:`Save, reload, and compare evaluated environments <dip-persistence-saving>`
* :ref:`Record and verify experiment results <dip-persistence-experiments>`
* :ref:`Preview and save source edits <dip-source-editing>`
* :ref:`Export parameters <dip-generation-native>`
* :ref:`Generate human-readable reports <dip-report-generating>`
* :ref:`Inspect provenance <dip-traceability-sources>`
* :ref:`Inspect scientific file patterns <dip-patterns-command-line>`

.. _dip-feature-matrix:

Feature matrix
~~~~~~~~~~~~~~

The table compares the end-to-end workflows that make DIP useful in an
application: project evaluation, inspection, override review, persistence,
export, reporting, scientific file patterns, traceability, and source tooling.
Stable feature IDs link to a compact description and example below the table.
Column headings link to language bindings and application interfaces,
including their current limitations.

.. feature-matrix:: dip

Limits and compatibility
~~~~~~~~~~~~~~~~~~~~~~~~

DIP's evaluation, DIPH5, project-bundle, report, and interface boundaries
determine how inputs and evaluated state can be reused. Review the
:doc:`Limits and compatibility <limits>` page before relying on persistence or
a binding in production.

Explore the module
~~~~~~~~~~~~~~~~~~

**Parse and inspect**

* :ref:`Parsing inputs <dip-parsing-inputs>` and the
  :ref:`environment model <dip-environment>` — source composition, cursors,
  schemas, and function collections.
* :ref:`DIPfile projects <dip-project-format>` — manifests, project bundles,
  and relative source paths.
* :ref:`Guided setup <dip-project-guided-setup>` and
  :ref:`source editing <dip-source-editing>` — validated user input and
  candidate-based source changes.
* :ref:`Inspection quick reference <dip-inspection-quick-reference>` and
  :ref:`override previews <dip-inspection-preview>` — queries, tables, and
  dependency views.

**Persist, generate, and report**

* :ref:`DIPH5 persistence <dip-persistence-saving>` and
  :ref:`snapshot comparison <dip-diph5-comparison>` — storage and change
  review.
* :ref:`Experiment lifecycle and results <dip-persistence-experiments>` —
  execution records, typed results, artifacts, and verification.
* :ref:`Static parameter generation <dip-generation-native>` — source-language
  export.
* :ref:`Human-readable reports <dip-report-generating>` — report formats and
  outputs.
* :ref:`Traceability <dip-traceability-sources>` — source identities and
  dependencies.

**Patterns and integration**

* :ref:`Scientific file patterns <dip-patterns-command-line>` — extract and
  validate file patterns.
* :ref:`Static project bundles <dip-project-bundles>` — collect local sources
  for browser or embedded evaluation.
* :ref:`Application adapters <dip-adapters-output-plans>` — connect DIP to
  application data.

**Tooling**

* :doc:`DIPL developer tools <../../integrations/devtools>`
* :doc:`CMake integration <../../integrations/cmake>`
* :doc:`Parameter Viewer <../../integrations/viewer>`

**Reference**

* :doc:`C++ DIP API <../../api/cpp_dip>`
