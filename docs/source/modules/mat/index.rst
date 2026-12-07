.. _mat-materials:

MAT — Materials
---------------

The ``MAT`` (Materials) module provides a standalone C++ calculator for
chemical elements, stoichiometric substances, material mixtures, and their
matter properties. It builds on :doc:`PUQ <../puq/index>` for dimensional
quantities and on the internal expression-solver layer for formula parsing.

MAT's native core has no DIPL dependency. A host program can parse formulas and
mixtures, inspect typed composition records, and calculate mass, volume, and
number densities using only the public MAT headers. When MAT is enabled, DIP
exposes this same implementation through its optional ``materials`` function
collection rather than duplicating the physics.

* :doc:`Concepts and model <model>` — elements, substances, materials, and
  accepted formula syntax.
* :doc:`Getting started <usage>` — the smallest native composition example
  and CMake linkage.
* :doc:`Limits and compatibility <limits>` — reference data, ion-mass
  corrections, and model scope.

Formula composition, mixtures, isotope selection, matter derivation, and typed
records are compared by interface in the :ref:`feature matrix
<mat-feature-matrix>` below; each feature link opens its detailed topic.

.. toctree::
   :maxdepth: 1
   :hidden:

   model
   usage
   workflows
   matter
   limits

.. toctree::
   :maxdepth: 1
   :hidden:

   interfaces/python
   interfaces/c
   interfaces/rust
   interfaces/web
   interfaces/cli

.. _mat-feature-matrix:

Feature matrix
~~~~~~~~~~~~~~

The table compares the end-to-end workflows that make MAT useful in an
application: formula and mixture evaluation, matter derivation, isotope-aware
results, and structured composition records. Stable feature IDs link to a
compact description and example below the table. Column headings link to
language bindings and application interfaces (CLI, GUI viewer, REST, MCP, and
CMake), including their current limitations.

.. feature-matrix:: mat
