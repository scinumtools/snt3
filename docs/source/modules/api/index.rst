.. _api-application-interface:

API — Application Interface
---------------------------

API is the command-oriented boundary that exposes PUQ, MAT, and DIP to
applications and services. It standardizes argument handling and result forms
without implementing a second scientific model, so the same operations can be
reached from C++, Python, the CLI, REST, MCP, and CMake.

See it in action
~~~~~~~~~~~~~~~~

Configure a MAT substance command and execute it once:

.. code-block:: cpp

   #include <iostream>
   #include <snt/api/mat_eval.h>

   int main() {
       snt::api::MATSubstance command("H2O");
       command.argument_mass_density(snt::puq::Quantity(1.0, "g/cm3"));
       command.argument_volume(snt::puq::Quantity(1.0, "L"));
       const auto water = command.execute();
       std::cout << water.matter.mass->convert("g").to_string() << "\n";  // Output: 1e3*g
       return 0;
   }

See :ref:`Build and run <api-build-and-run>` for the complete CMake recipe and
module requirements.

Start here
~~~~~~~~~~

- :ref:`Understand the command boundary <api-concepts>` — command objects, result
  forms, build requirements, and the boundary above the native modules.
- :ref:`Build the first C++ command <api-first-command>` — configure, execute,
  and read an application-facing result.
- **Choose an interface:** :doc:`Python facade <../../api/python_api>`,
  :doc:`CLI <../../integrations/cli>`, :doc:`REST <../../integrations/rest>`,
  :doc:`MCP <../../integrations/mcp>`, or
  :doc:`CMake <../../integrations/cmake>`. C++ starts with the example above.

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

Most common workflows
~~~~~~~~~~~~~~~~~~~~~

The :ref:`Workflows <api-workflows>` page shows the configure-then-execute command
sequence for the application facade.

* :ref:`Convert a PUQ quantity into formatted output <api-workflow-puq>`
* :ref:`Evaluate MAT objects into typed records <api-workflow-mat>`
* :ref:`Parse, override, and query DIPL <api-workflow-dip>`
* :ref:`Persist, compare, export, or report through commands <api-dip-persistence>`

.. _api-feature-matrix:

Feature matrix
~~~~~~~~~~~~~~

The table compares the application-facing workflows implemented by the command
facade, including typed results, persistence, inspection, export, reports, and
source tooling. Stable feature IDs link to a compact description and example
below the table. Column headings link to the Python facade, CLI, REST, MCP, and
CMake interfaces, including their current limitations. The GUI Viewer, C ABI,
Rust, and WebAssembly bindings use the native modules rather than this facade
and are compared on the corresponding module pages.

.. feature-matrix:: api

Limits and compatibility
~~~~~~~~~~~~~~~~~~~~~~~~

API standardizes command flows but does not extend the capabilities of PUQ,
MAT, or DIP. Result types, source-checkout headers, persistence behavior, and
the absence of a separate C ABI, Rust, or WebAssembly command facade are
documented on the :doc:`Limits and compatibility <limits>` page.

Explore the module
~~~~~~~~~~~~~~~~~~

**Command families**

* :ref:`PUQ commands <module-api-puq>` — evaluation, conversion, inspection,
  and listing.
* :ref:`MAT commands <module-api-mat>` — element, substance, and material
  records, plus :ref:`JSON-ready output <api-mat-json>`.
* :ref:`DIP commands <module-api-dip>` — parsing, queries, persistence,
  export, reports, and developer tools.

**Reference**

* :doc:`Python application API <../../api/python_api>`
* :doc:`C++ API reference <../../api/cpp_api>`
