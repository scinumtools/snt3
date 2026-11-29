.. _mat-materials:

MAT — Materials
---------------

The ``MAT`` (Materials) module provides a standalone C++ calculator for
chemical elements, stoichiometric substances, material mixtures, and their
matter properties. It builds on :doc:`PUQ <../puq/index>` for dimensional
quantities and on the internal expression-solver layer for formula parsing.

MAT has no DIPL dependency. A host program can parse formulas and mixtures,
inspect typed composition records, and calculate mass, volume, and number
densities using only the public MAT headers. DIPL shorthand integration is a
separate later deliverable; it will consume this API rather than duplicate its
physics.

* :doc:`Concepts and model <model>` — elements, substances, materials, and
  accepted formula syntax.
* :doc:`Getting started <usage>` — the smallest native composition example
  and CMake linkage.
* :doc:`Workflows <workflows>` — mixtures, matter inputs, typed records, and
  the application facade.
* :doc:`Matter and normalization <matter>` — component weights, derived matter
  quantities, and result semantics.
* :doc:`Limits and compatibility <limits>` — reference data, ion-mass
  corrections, and model scope.

.. toctree::
   :maxdepth: 1
   :hidden:

   model
   usage
   workflows
   matter
   limits

Interfaces
~~~~~~~~~~

The C++ API above is the native implementation. Applications can use MAT
through any of the following interfaces:

* :doc:`Python <interfaces/python>` — native objects and the command-oriented
  ``scinumtools3.api.mat`` facade.
* :doc:`C ABI <interfaces/c>` — owned records for elements, substances, and
  materials.
* :doc:`Rust <interfaces/rust>` — typed MAT results through the ``mat``
  module.
* :doc:`WebAssembly and JavaScript <interfaces/web>` — browser-side MAT
  records with ``loadMAT``.
* :doc:`Command line <interfaces/cli>` — evaluate and select fields with
  ``snt mat``.

.. toctree::
   :maxdepth: 1
   :hidden:

   interfaces/python
   interfaces/c
   interfaces/rust
   interfaces/web
   interfaces/cli
