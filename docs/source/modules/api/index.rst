.. _api-application-interface:

API — Application Interface
---------------------------

The ``API`` module provides a standardized interface for exposing the
functionality of SciNumTools to external applications and systems. Its goal
is to provide a consistent way to work with PUEL and DIPL definitions
regardless of the environment in which they are used, separating the
scientific data model from the particular interface used to access it.

The API is intended to support different interfaces such as command-line
applications, console-based tools, REST services, and other integrations.
This allows the same PUEL quantities and DIPL parameter definitions to be
used consistently across different applications and services, providing a
common interface for defining, querying, evaluating, and exchanging
scientific data.

The ``snt::api`` C++ module provides command objects and typed facades for
these workflows. Most command objects return formatted text suitable for
interfaces such as the CLI. The MAT commands return typed records so the CLI
can present them without instantiating or duplicating MAT calculations. The
same MAT commands and records are available through ``scinumtools3.api.mat``
and the REST MAT endpoints.

* :doc:`Concepts and model <concepts>` — command objects, result forms, build
  requirements, and the boundary above the native modules.
* :doc:`Getting started <getting-started>` — configure and execute a first
  application command.
* :doc:`Limits and compatibility <limits>` — result, persistence, build, and
  interface boundaries.

PUQ, MAT, and DIP command families, together with persistence, inspection,
export, reporting, and source tooling, are compared by interface in the
:ref:`feature matrix <api-feature-matrix>` below. Each feature link opens its
detailed command topic.

.. toctree::
   :maxdepth: 1
   :hidden:

   concepts
   getting-started
   workflows
   puq
   mat
   dip
   limits

.. _api-feature-matrix:

Feature matrix
~~~~~~~~~~~~~~

The table compares the application-facing workflows implemented by the command
facade, including typed results, persistence, inspection, export, reports, and
source tooling. Stable feature IDs link to a compact description and example
below the table. Column headings link to the Python facade, CLI, REST, MCP, and
CMake interfaces, including their current limitations. The GUI Viewer, C ABI,
Rust, and WebAssembly bindings use the native modules rather than this facade
and are compared on the corresponding module pages. The Python column records
the ``scinumtools3.api`` facade; native Python DIP inspection and report APIs
are described on the DIP pages.

.. feature-matrix:: api
