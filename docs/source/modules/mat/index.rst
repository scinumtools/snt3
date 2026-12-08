.. _mat-materials:

MAT — Materials
---------------

MAT is a standalone C++ calculator for chemical elements, isotopes, ions,
stoichiometric substances, material mixtures, and their matter properties. It
uses PUQ quantities for physical values and the internal expression-solver
layer for formula parsing, without depending on DIPL. When MAT is enabled, DIP
can expose the same implementation through its optional ``materials`` function
collection.

See it in action
~~~~~~~~~~~~~~~~

Create water from its formula and read the aggregate molar mass:

.. code-block:: cpp

   #include <iostream>
   #include <snt/mat/substance.h>

   int main() {
       snt::mat::Substance water("H2O");
       const auto formula = water.data_composite();
       std::cout << formula.sum.mass.to_string() << "\n";  // Output: 18.0153*u
       return 0;
   }

See :ref:`Build and run <mat-build-and-run>` for the complete CMake recipe and
installed-package requirements.

Start here
~~~~~~~~~~

- :ref:`Understand the model <mat-model>` — elements, substances, materials, and
  accepted formula syntax, normalization, and matter derivation.
- :ref:`Build the first C++ example <mat-build-and-run>` — install, link, and run a
  complete composition program.
- **Choose an interface:** :doc:`Python <interfaces/python>`,
  :doc:`C ABI <interfaces/c>`, :doc:`Rust <interfaces/rust>`,
  :doc:`WebAssembly/JavaScript <interfaces/web>`, or
  :doc:`command line <interfaces/cli>`. Application interfaces are compared in
  the matrix below.

.. toctree::
   :maxdepth: 1
   :hidden:

   model
   usage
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

The :ref:`Workflows <mat-workflows>` page combines the native MAT objects into
complete composition and matter tasks.

* :ref:`Evaluate an element, isotope, ion, or chemical formula <mat-formula-syntax>`
* :ref:`Build and normalize a material mixture <mat-normalization>`
* :ref:`Derive mass, volume, density, or number density <mat-matter-semantics>`
* :ref:`Read or update typed composition records <mat-workflow-records>`
* :ref:`Query NIST ionization energies and data versions <mat-ionization-queries>`

.. _mat-feature-matrix:

Feature matrix
~~~~~~~~~~~~~~

The table compares the end-to-end workflows that make MAT useful in an
application: formula and mixture evaluation, matter derivation, isotope-aware
results, and structured composition records. Stable feature IDs link to a
compact description and example below the table. Column headings link to
language bindings and application interfaces, including their current
limitations.

.. feature-matrix:: mat

Limits and compatibility
~~~~~~~~~~~~~~~~~~~~~~~~

MAT's reference data, ion-mass corrections, normalization rules, and model
scope determine which compositions and matter values are supported. Review the
:doc:`Limits and compatibility <limits>` page before relying on a result in a
production calculation.

Explore the module
~~~~~~~~~~~~~~~~~~

**Composition and matter**

* :ref:`Matter and normalization <mat-matter>` — mixture normalization and
  derived values.
* :ref:`Matter semantics <mat-matter-semantics>` — derivation rules,
  consistency checks, and independent snapshots.
* :ref:`Typed composition records <mat-typed-results>` — component, aggregate,
  and matter records.
* :ref:`Ionization reference queries <mat-ionization-queries>` — individual
  NIST stages, cumulative energies, and source versions.
* :ref:`Complete C++ workflows <mat-workflows>` — composition, matter, and
  application-facade examples.

**Use with other modules**

* :doc:`MAT application commands <../api/mat>` — typed command records for the
  CLI and application facade.
* :ref:`Materials function collection <optional-materials-functions>` — expose
  MAT calculations from DIPL.

**Reference**

* :doc:`C++ MAT API <../../api/cpp_mat>`
