CORE — Core Infrastructure
==========================

The ``CORE`` module provides common infrastructure shared throughout
SciNumTools. It contains fundamental data structures, utilities, and
functionality required by the other modules. CORE forms the lowest-level
foundation of the framework.

* :doc:`Concepts and model <concepts>` — data types, formatting, diagnostics,
  exceptions, and process results.
* :doc:`Getting started <getting-started>` — format a value and construct a
  structured diagnostic.
* :doc:`Workflows <workflows>` — structured errors, data-type checks, and
  child-process execution.
* :doc:`Limits and compatibility <limits>` — utility contracts and interface
  scope.

.. toctree::
   :maxdepth: 1
   :hidden:

   concepts
   getting-started
   workflows
   limits

CORE is consumed directly by the other C++ modules. It has no standalone
command-line interface.

