.. _val-values:

VAL — Values
============

VAL is the native value and data-handling layer beneath the other
SciNumTools modules. It represents typed scalars and multidimensional arrays,
preserves shape and data-type metadata, and provides the arithmetic, slicing,
mathematical, selection, conversion, and formatting operations those modules
reuse.

See it in action
----------------

Create a typed 2 by 2 matrix and print its value and shape:

.. code-block:: cpp

   #include <iostream>
   #include <memory>
   #include <vector>
   #include <snt/val/values.h>
   #include <snt/val/to_string.h>

   int main() {
       std::vector<double> data = {1.0, 2.0, 3.0, 4.0};
       auto matrix = std::make_unique<snt::val::ArrayValueFloat64>(
           data, snt::val::Array::ShapeType{2, 2}
       );

       std::cout << matrix->to_string() << "\n";  // Output: [[1, 2], [3, 4]]
       std::cout << snt::val::to_string(matrix->get_shape()) << "\n";  // Output: [2,2]
       return 0;
   }

See :ref:`Build and run <val-build-and-run>` for the complete CMake recipe.

Start here
----------

- :ref:`Understand the model <val-concepts>` — the value hierarchy, scalar and
  array representation, storage types, and operations.
- :ref:`Build the first C++ example <val-build-and-run>` — construct, format,
  and inspect a typed value.
- **Use it through a higher-level module:** :doc:`PUQ <../puq/index>`,
  :doc:`MAT <../mat/index>`, or :doc:`DIP <../dip/index>`. VAL has no
  standalone binding or command-line workflow; higher-level boundaries expose
  its values according to the matrix below.

.. toctree::
   :maxdepth: 1
   :hidden:

   concepts
   getting-started
   workflows
   limits

Most common workflows
---------------------

The :ref:`Workflows <val-workflows>` page demonstrates the native value operations
that higher-level modules reuse.

* :ref:`Apply scalar or array arithmetic and in-place updates <val-workflow-arithmetic>`
* :ref:`Convert between data types or inspect metadata <val-workflow-conversion>`
* :ref:`Slice or inspect a multidimensional array <val-workflow-slicing>`
* :ref:`Format a value with shared precision and delimiters <val-workflow-formatting>`

.. _val-feature-matrix:

Feature matrix
--------------

The table compares the value-layer workflows that make VAL useful to the other
modules: typed storage, explicit conversion, arithmetic, slicing,
mathematical operations, and shape-aware formatting. Stable feature IDs link
to a compact description and example below the table. Column headings link to
the Python, CLI, and CMake boundaries; their cells name the value
representation used by higher-level modules rather than a standalone VAL API.

.. feature-matrix:: val

Limits and compatibility
------------------------

VAL defines shape, storage, conversion, and interface boundaries for the
higher-level modules. Review the :doc:`Limits and compatibility <limits>` page
before depending on a conversion or boundary representation in production.

Explore the module
------------------

**Value operations**

* :ref:`Array arithmetic <val-workflow-arithmetic>`,
  :ref:`conversion and metadata <val-workflow-conversion>`,
  :ref:`slicing <val-workflow-slicing>`, and
  :ref:`formatting <val-workflow-formatting>` — complete native examples for
  the common value workflows.

**Reference**

* :doc:`C++ VAL API <../../api/cpp_val>`
