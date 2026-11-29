Integration overview
====================

SNT3 exposes one C++17 implementation through several interfaces. This page
lists the supported integration paths and links to the installation details,
complete examples, and interface-specific behavior for each one.

Language bindings
-----------------

.. list-table::
   :header-rows: 1
   :widths: 22 48 30

   * - Interface
     - Capabilities
     - Guide
   * - C++ API
     - Direct access to PUQ, DIPL, MAT, and the command-oriented API modules.
     - :doc:`C++ API reference <../api/index>`
   * - Python
     - Native ``puq``, ``dip``, ``mat``, and ``api`` modules, including NumPy arrays.
     - :doc:`Python binding <python>`
   * - C ABI
     - Experimental opaque-handle access to PUQ, DIPL, and MAT records.
     - :doc:`C binding <c>`
   * - Rust
     - Safe DIPL, DIPH5, and MAT bindings over the C ABI.
     - :doc:`Rust binding <rust>`
   * - WebAssembly and JavaScript
     - Browser-side DIPL inspection, PUQ conversion, and MAT calculations.
     - :doc:`Web integration <web>`

Applications and services
-------------------------

.. list-table::
   :header-rows: 1
   :widths: 22 48 30

   * - Interface
     - Capabilities
     - Guide
   * - Command line
     - PUQ, DIPL, and MAT commands, guided setup, record queries, exports, and reports.
     - :doc:`CLI guide <cli>`
   * - REST API
     - Local HTTP service for command-oriented PUQ, DIP, and MAT operations.
     - :doc:`REST server <rest>`
   * - MCP
     - DIPL, PUQ, and MAT tools for AI agents over stdio or Streamable HTTP.
     - :doc:`MCP integration <mcp>`
   * - Parameter Viewer
     - Graphical DIPL project and DIPH5 browser and source editor.
     - :doc:`Parameter Viewer <viewer>`

Development and deployment
--------------------------

.. list-table::
   :header-rows: 1
   :widths: 22 48 30

   * - Interface
     - Capabilities
     - Guide
   * - CMake
     - Package integration and DIPL evaluation during configuration.
     - :doc:`CMake integration <cmake>`
   * - Developer tools
     - Formatting, validation, linting, and DIPL source checks.
     - :doc:`Developer tools <devtools>`
   * - SNT Hub
     - Pinned code examples and workspace setup from the Hub catalogue.
     - :doc:`SNT Hub <hub>`
   * - Docker
     - Python, development, REST, and MCP images.
     - :doc:`Docker images <docker>`

Capabilities differ between interfaces; each guide describes the available
modules, supported options, and any experimental status. For the core object
model shared by these interfaces, see :doc:`../modules/index`.

Detailed guides
---------------

.. toctree::
   :maxdepth: 1

   python
   c
   rust
   web
   cli
   devtools
   hub
   viewer
   cmake
   rest
   mcp
   docker
