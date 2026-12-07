.. _dip-dimensional-input-parameters:

DIP — Dimensional Input Parameters
----------------------------------

The ``DIP`` (Dimensional Input Parameters) module brings the individual
capabilities of SciNumTools together into a powerful system for defining
and working with scientific input data. Through DIPL (Dimensional Input
Parameter Language), parameters become more than simple numbers: they can
carry types, units, defaults, constraints, expressions, and dependencies
within a single consistent definition.

DIP turns a collection of loosely managed input values into a structured,
self-describing parameter model. Relationships between parameters can be
expressed directly, allowing derived values and logical conditions to be
defined alongside the parameters themselves rather than hidden in
application code.

Built on VAL, EXS, and PUQ, DIP provides a common foundation for
scientific applications where input data needs to be expressive,
consistent, and reproducible. The result is a parameter system that can
capture not only *what* a value is, but also *what it means*, *how it is
calculated*, and *what constraints it must satisfy*.

When MAT is enabled, DIP exposes its composition calculations through the
optional ``materials`` function collection. DIP's separate HDF5 adapter adds
DIPH5 persistence, scientific file patterns, and HDF5-backed values while the
language core and browser runtime remain HDF5-free.

* :doc:`Concepts and model <concepts>` — parser, environment, cursor,
  inspection, schemas, overrides, projects, and snapshots.
* :doc:`Getting started <getting-started>` — register DIPL text, evaluate it,
  and read a known value.
* :doc:`Limits and compatibility <limits>` — evaluation, persistence,
  project-bundle, report, and interface boundaries.

Project evaluation, overrides, inspection, schemas, persistence, comparison,
export, reports, scientific file patterns, traceability, adapters, and source
tooling are compared by interface in the :ref:`feature matrix
<dip-feature-matrix>` below. Each feature link opens its detailed topic; the
interface columns open the CLI, GUI Viewer, REST, MCP, and CMake guides.

.. toctree::
   :maxdepth: 1
   :hidden:

   concepts
   getting-started
   workflows
   basic-usage
   projects
   inspection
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

.. _dip-feature-matrix:

Feature matrix
~~~~~~~~~~~~~~

The table compares the end-to-end workflows that make DIP useful in an
application: project evaluation, inspection, override review, persistence,
export, reporting, scientific file patterns, traceability, and source tooling.
Stable feature IDs link to a compact description and example below the table.
Column headings link to language bindings and application interfaces (CLI, GUI
viewer, REST, MCP, and CMake), including their current limitations.

.. feature-matrix:: dip
