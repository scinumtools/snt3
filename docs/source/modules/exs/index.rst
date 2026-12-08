.. _exs-expression-solver:

EXS — Expression Solver
-----------------------

EXS provides the parsing and evaluation infrastructure that specialized
SciNumTools expression languages build on. Applications define atoms,
operators, and evaluation steps; EXS handles tokenization, precedence, and
reduction. PUQ and DIP use this shared foundation instead of implementing
separate parsers.

See it in action
~~~~~~~~~~~~~~~~

Evaluate an expression with the default atom and operator registry:

.. code-block:: cpp

   #include <snt/exs/solver.h>

   int main() {
       snt::exs::Solver<snt::exs::Atom> solver;
       auto result = solver.eval("23 * 34.5 + 4");
       result.print();  // Output: 797.5
       return 0;
   }

See :ref:`Build and run <exs-build-and-run>` for the complete CMake recipe and
linkage requirements.

Start here
~~~~~~~~~~

- :ref:`Understand the model <exs-concepts>` — atoms, solvers, operators, steps,
  settings, the evaluation path, and composition graphs.
- :ref:`Build the first C++ example <exs-build-and-run>` — evaluate an
  expression with the default configuration.
- **See where it is exposed:** :doc:`Python through DIP
  <../dip/interfaces/python>`, :doc:`CLI <../../integrations/cli>`,
  :doc:`GUI Viewer <../../integrations/viewer>`, and
  :doc:`CMake <../../integrations/cmake>`. EXS has no standalone binding,
  command, REST, or MCP API.

.. toctree::
   :maxdepth: 1
   :hidden:

   concepts
   getting-started
   workflows
   operators-and-order
   custom-operations
   settings
   limits

Most common workflows
~~~~~~~~~~~~~~~~~~~~~

The :ref:`Workflows <exs-workflows>` page shows how applications combine
evaluation, graph inspection, and solver configuration.

* :ref:`Evaluate a numeric or Boolean expression <exs-workflow-evaluate>`
* :ref:`Inspect the syntactic composition graph <exs-composition-graph>`
* :ref:`Replace operator symbols or evaluation order <exs-workflow-operators>`
* :ref:`Add custom atoms and functions <exs-custom-atoms>`
* :ref:`Pass application settings to the solver <exs-solver-settings>`

.. _exs-feature-matrix:

Feature matrix
~~~~~~~~~~~~~~

The table compares the expression-engine workflows that applications build
with EXS: default evaluation, syntactic structure, operator configuration,
custom values and operations, and application settings. Stable feature IDs
link to a compact description and example below the table. Column headings
link to the Python, CLI, GUI Viewer, and CMake surfaces that expose or
deliberately omit the standalone solver API.

.. feature-matrix:: exs

Limits and compatibility
~~~~~~~~~~~~~~~~~~~~~~~~

EXS composition graphs are syntactic, custom operator lists replace the
default language, and settings are copied into the solver. These extension and
interface boundaries are documented on the :doc:`Limits and compatibility
<limits>` page.

Explore the module
~~~~~~~~~~~~~~~~~~

**Solver behavior**

* :ref:`Evaluation path <exs-evaluation-path>` and
  :ref:`composition graphs <exs-composition-graph>` — evaluation flow, graph
  nodes, and invariants.
* :ref:`Default operations <exs-default-operations>` — default passes and
  custom symbol configuration.
* :ref:`Custom atoms <exs-custom-atoms>` and
  :ref:`variable-arity functions <exs-variable-arity>` — domain-specific
  value types and functions.
* :ref:`Solver settings <exs-solver-settings>` — application data in parsing
  and evaluation.

**Reference**

* :doc:`C++ EXS API <../../api/cpp_exs>`
