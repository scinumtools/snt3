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
* :doc:`Workflows <workflows>` — arithmetic, casting, shape inspection, and
  formatting.
* :doc:`Limits and compatibility <limits>` — shape, storage, binding, and
  interface boundaries.

.. toctree::
   :maxdepth: 1
   :hidden:

   concepts
   getting-started
   workflows
   limits

Language bindings use ordinary native values at their public boundaries; VAL
is primarily a C++ implementation layer.

