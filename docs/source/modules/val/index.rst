.. _val-values:

VAL — Values
============

The ``VAL`` (Values) module provides the fundamental value and data-handling
functionality used by the SciNumTools system. It can be viewed conceptually as
a scientific-data equivalent of NumPy within the framework: it provides the
basic mechanisms for representing, storing, manipulating, and operating on
scalar and array-like values.

VAL supplies a common representation for numerical values across the
higher-level modules, including DIP parameter values.

* :doc:`Concepts and model <concepts>` — the value hierarchy, scalar and array
  representation, storage types, and operations.
* :doc:`Getting started <getting-started>` — construct, format, and inspect a
  typed value.
* :doc:`Limits and compatibility <limits>` — shape, storage, binding, and
  interface boundaries.

Typed values, conversion, arithmetic, slicing, mathematical operations, and
formatting are compared by interface in the :ref:`feature matrix
<val-feature-matrix>` below. VAL is a native C++ layer: higher-level bindings
convert ordinary scalars and arrays at their boundaries, so there is no
standalone VAL binding, CLI, REST, MCP, or CMake workflow.

.. toctree::
   :maxdepth: 1
   :hidden:

   concepts
   getting-started
   workflows
   limits

.. _val-feature-matrix:

Feature matrix
--------------

The table compares the value-layer workflows that make VAL useful to the other
modules: typed storage, explicit conversion, arithmetic, slicing,
mathematical operations, and shape-aware formatting. Stable feature IDs link
to a compact description and example below the table. Column headings link to
Python, CLI, and CMake interfaces; their cells name the value representation
used by higher-level modules rather than a standalone VAL API.

.. feature-matrix:: val

