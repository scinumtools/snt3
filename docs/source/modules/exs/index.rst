.. _exs-expression-solver:

EXS — Expression Solver
-----------------------

The ``EXS`` (Expression Solver) module provides the general parsing and
evaluation infrastructure for expressions in SciNumTools. It is designed
as a flexible foundation on which specialized expression solvers can be
built by defining the available operations and their evaluation order.

This makes it possible to create domain-specific expression languages
without implementing a separate parser and evaluation engine for each
application. Operations may represent numerical, logical, mathematical,
or domain-specific functionality, while EXS takes care of their
interpretation and evaluation.

PUQ and DIP build their specialized solvers on EXS. Its configurable parser
and evaluation steps let those modules share expression infrastructure.

* :doc:`Concepts and model <concepts>` — atoms, solvers, operators, steps,
  settings, and composition graphs.
* :doc:`Getting started <getting-started>` — evaluate a first expression with
  the default atom and operators.
* :doc:`Limits and compatibility <limits>` — expression, extension, graph, and
  interface boundaries.

Default evaluation, composition graphs, operator configuration, custom atoms,
application settings, and named functions are compared by interface in the
:ref:`feature matrix <exs-feature-matrix>` below. EXS is native C++
infrastructure: Python and the GUI Viewer expose recorded composition graphs
through DIP, but there is no standalone EXS binding, CLI, REST, MCP, or CMake
workflow.

.. toctree::
   :maxdepth: 1
   :hidden:

   concepts
   getting-started
   workflows
   basic-usage
   operators-and-order
   custom-operations
   settings
   limits

.. _exs-feature-matrix:

Feature matrix
~~~~~~~~~~~~~~

The table compares the expression-engine workflows that applications build
with EXS: default evaluation, syntactic structure, operator configuration,
custom values and operations, and application settings. Stable feature IDs
link to a compact description and example below the table. Column headings
link to Python, CLI, GUI Viewer, and CMake interfaces, including where each
interface stops short of the standalone solver API.

.. feature-matrix:: exs
