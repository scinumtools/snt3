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

* :doc:`Concepts and model <concepts>` — parser, environment, cursor,
  inspection, schemas, overrides, projects, and snapshots.
* :doc:`Getting started <getting-started>` — register DIPL text, evaluate it,
  and read a known value.
* :doc:`Workflows <workflows>` — load projects, apply overrides, inspect,
  persist, export, and compare.
* :doc:`Parsing and environments <basic-usage>` — source registration,
  environment access, schemas, and overrides.
* :doc:`DIPfile projects <projects>` — reusable manifests for complete
  parameter environments.
* :doc:`Inspecting and reloading environments <inspection>` — reading
  evaluated values and provenance through a small C++ API.
* :doc:`Environment persistence <persistence>` — saving, loading, and
  comparing evaluated environments in DIPH5 format.
* :doc:`Traceability and source identities <traceability>` — following
  DIPL inputs and registered constructs through diagnostics and DIPH5.
* :doc:`Inspect, propose, preview, review <../../agent-workflow>` — the
  user-facing cycle for checked parameter proposals.
* :doc:`Static parameter generation <generation>` — exporting evaluated
  environments as native source code or data files.
* :doc:`Scientific file patterns <patterns>` — extracting HDF5 and NetCDF-4
  structures into the shared DIPL data-pattern profile.
* :doc:`Application adapters <adapters>` — generating one or more
  application-specific files from an evaluated environment.
* :doc:`C++ report generation <report>` — Brief++ reports of
  evaluated environments.
* :doc:`CMake integration <../../integrations/cmake>` — evaluate DIPL while
  configuring a project.
* :doc:`DIPL developer tools <../../integrations/devtools>` — format, validate,
  and lint DIPL source.
* :doc:`Parameter Viewer <../../integrations/viewer>` — graphical DIPL and
  DIPH5 browser and source editor.
* :doc:`Limits and compatibility <limits>` — evaluation, persistence,
  project-bundle, report, and interface boundaries.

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

Interfaces
~~~~~~~~~~

The C++ API above is the native implementation. Applications can use DIP
through any of the following interfaces:

* :doc:`Python <interfaces/python>` — load DIPL sources, DIPfile projects, and
  DIPH5 snapshots.
* :doc:`C ABI <interfaces/c>` — parse and inspect DIPL through opaque handles.
* :doc:`Rust <interfaces/rust>` — load projects and read typed nodes.
* :doc:`WebAssembly and JavaScript <interfaces/web>` — parse, validate,
  override, and inspect DIPL in the browser.
* :doc:`Command line <interfaces/cli>` — parse, compare, export, and report
  with ``snt dip``.

.. toctree::
   :maxdepth: 1
   :hidden:

   interfaces/python
   interfaces/c
   interfaces/rust
   interfaces/web
   interfaces/cli
