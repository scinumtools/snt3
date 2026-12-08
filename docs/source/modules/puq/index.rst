.. _puq-physical-units-and-quantities:

PUQ — Physical Units and Quantities
-----------------------------------

PUQ adds physical dimensions, units, and uncertainties to numerical work, so a
value keeps its meaning as it is converted, combined, stored, or inspected.
Use it when units must remain part of the data rather than metadata maintained
separately by the application. The native C++ implementation is canonical; the
language bindings and application interfaces expose it according to the
support matrix below.

See it in action
~~~~~~~~~~~~~~~~

Construct a quantity in metres and convert it to centimetres:

.. code-block:: cpp

   #include <iostream>
   #include <snt/puq/quantity.h>

   int main() {
       snt::puq::Quantity length(2.5, "m");
       std::cout << length.convert("cm").to_string() << "\n";  // Output: 250*cm
       return 0;
   }

See :ref:`Build and run <puq-build-and-run>` for the complete CMake recipe.

Start here
~~~~~~~~~~

- :ref:`Understand the model <puq-concepts>` — dimensions, quantities,
  arithmetic, calculation, conversion, arrays, and uncertainty.
- :ref:`Build the first C++ example <puq-build-and-run>` — install, link, and
  run a complete program.
- **Choose an interface:** :doc:`Python <interfaces/python>`,
  :doc:`C ABI <interfaces/c>`, :doc:`Rust <interfaces/rust>`,
  :doc:`WebAssembly/JavaScript <interfaces/web>`, or
  :doc:`command line <interfaces/cli>`. Application interfaces are compared in
  the matrix below.

.. toctree::
   :maxdepth: 1
   :hidden:

   quantities
   getting-started
   workflows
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

The :ref:`Workflows <puq-workflows>` page shows the native call sequences behind
the tasks below.

* :ref:`Measure, calculate, and convert a quantity <puq-workflow-measure>`
* :ref:`Apply unit-aware math or reduce an array <puq-mathematical-operations>`
* :ref:`Convert across unit systems <puq-converter>`
* :ref:`Propagate uncertainty or sample a model <puq-workflow-uncertainty>`
* :ref:`Inspect or list units and systems <puq-unit-catalogs>`

.. _puq-feature-matrix:

Feature matrix
~~~~~~~~~~~~~~

The table compares the end-to-end workflows that make PUQ useful in an
application: retained unit-aware values, contextual conversion, uncertainty
handling, and array-oriented inspection. Stable feature IDs link to a compact
description and example below the table. Column headings link to language
bindings and application interfaces, including their current limitations.

.. feature-matrix:: puq

Limits and compatibility
~~~~~~~~~~~~~~~~~~~~~~~~

PUQ reports dimensional, uncertainty, array, and interface boundaries instead
of silently discarding information. Review the :doc:`Limits and compatibility
<limits>` page before relying on a conversion or binding boundary in
production.

Explore the module
~~~~~~~~~~~~~~~~~~

**Detailed topics**

* :ref:`PUEL calculation <puq-calculation>` — expression evaluation, and
  :ref:`unit parsing <puq-parsing-unit-expressions>` — unit-solver behavior.
* :ref:`Unit-aware mathematical functions <puq-mathematical-operations>` —
  roots, powers, logarithms, trigonometry, extrema, and reductions.
* :ref:`Compatible conversions <puq-compatible-conversions>` and
  :ref:`contextual unit systems <puq-system-conversions>` — conversion rules
  and thread-local systems.
* :ref:`Unit catalogs <puq-unit-catalogs>` — discover systems, units, and
  constants for help output and generated interfaces.
* :ref:`Complete conversion workflow <puq-converter>` — native calls and the
  interactive browser converter.

**Reference**

* :doc:`C++ PUQ API <../../api/cpp_puq>`
* :doc:`PUEL specification <../../puel/index>`
