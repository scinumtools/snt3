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
* :doc:`Limits and compatibility <limits>` — dimensional, uncertainty, array,
  and interface boundaries.

Calculation, conversion, workflows, arrays, uncertainty, and unit catalogs are
compared by interface in the :ref:`feature matrix <puq-feature-matrix>` below;
each feature link opens its detailed topic.

.. toctree::
   :maxdepth: 1
   :hidden:

   quantities
   getting-started
   workflows
   calculation
   conversion
   limits

.. toctree::
   :maxdepth: 1
   :hidden:

   interfaces/python
   interfaces/c
   interfaces/rust
   interfaces/web
   interfaces/cli

.. _puq-feature-matrix:

Feature matrix
~~~~~~~~~~~~~~

The table compares the end-to-end workflows that make PUQ useful in an
application: retained unit-aware values, contextual conversion, uncertainty
handling, and array-oriented inspection. Stable feature IDs link to a compact
description and example below the table. Column headings link to language
bindings and application interfaces (CLI, GUI viewer, REST, MCP, and CMake),
including their current limitations.

.. feature-matrix:: puq

