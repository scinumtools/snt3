.. _puq-physical-units-and-quantities:

PUQ — Physical Units and Quantities
-----------------------------------

The ``PUQ`` (Physical Units and Quantities) module extends the numerical
foundation with physical dimensions, units, and uncertainties. It provides
representations of physical quantities and supports unit conversion,
dimensional analysis, arithmetic, uncertainty propagation, and unit-aware
expressions.

PUQ supports multiple unit systems, including SI, US customary, and
electrostatic (ESU) systems, together with unit prefixes and conversions
between compatible units. Physical quantities can therefore retain their
units and associated uncertainty throughout calculations rather than
treating them as external metadata.

PUQ is closely connected to PUEL (Physical Units Expression Language),
which provides a formal language for describing physical quantities and
unit expressions. The PUQ unit solver and calculator are built on the
``EXS`` expression-solving infrastructure, allowing unit expressions and
calculations to be parsed and evaluated using the same general mechanism
as other SciNumTools expression languages.

* :doc:`Concepts and model <quantities>` — the quantity, dimension, arithmetic,
  array, and uncertainty model.
* :doc:`Getting started <getting-started>` — construct, convert, and format a
  first native quantity.
* :doc:`Workflows <workflows>` — combine calculation, conversion, and unit
  validation into task-oriented examples.
* :doc:`PUEL calculation <calculation>` — evaluate unit-aware expressions
  with the PUQ calculator.
* :doc:`Conversion and unit systems <conversion>` — convert compatible
  quantities and work with unit-system context.
* :doc:`Limits and compatibility <limits>` — dimensional, uncertainty, array,
  and interface boundaries.

.. toctree::
   :maxdepth: 1
   :hidden:

   quantities
   getting-started
   workflows
   calculation
   conversion
   limits

Interfaces
~~~~~~~~~~

The C++ API above is the native implementation. Applications can use PUQ
through any of the following interfaces:

* :doc:`Python <interfaces/python>` — native quantities, unit systems, arrays,
  uncertainties, and NumPy conversion.
* :doc:`C ABI <interfaces/c>` — opaque quantity handles, conversion,
  formatting, and ownership.
* :doc:`Rust <interfaces/rust>` — PUQ expressions where DIP and MAT accept
  dimensional values; no standalone safe quantity type is exposed.
* :doc:`WebAssembly and JavaScript <interfaces/web>` — browser-side conversion
  using the same C++ implementation.
* :doc:`Command line <interfaces/cli>` — evaluate, convert, and inspect
  quantities with ``snt puq``.

.. toctree::
   :maxdepth: 1
   :hidden:

   interfaces/python
   interfaces/c
   interfaces/rust
   interfaces/web
   interfaces/cli

