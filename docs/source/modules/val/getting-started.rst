.. _val-getting-started:

Getting started
===============

.. _val-first-value:

Native example
--------------

Create a typed VAL value and format it through the polymorphic interface:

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

       std::cout << matrix->to_string() << "\n";
       std::cout << snt::val::to_string(matrix->get_shape()) << "\n";
       return 0;
   }

The value owns its flattened data and stores the shape separately. The
convenience type ``ArrayValueFloat64`` is a typed ``ArrayValue<double>`` with
the public ``DataType::Float64`` tag.

.. _val-build-and-run:

Build and run
-------------

Install the C++ package using :doc:`../../installation` with the
``VAL`` module enabled.
Save the example above as ``main.cpp`` and create this ``CMakeLists.txt`` in
the same directory:

.. code-block:: cmake

   cmake_minimum_required(VERSION 3.22)
   project(snt_val_example LANGUAGES C CXX)

   find_package(snt CONFIG REQUIRED)
   add_executable(application main.cpp)
   target_compile_features(application PRIVATE cxx_std_17)
   target_link_libraries(application PRIVATE snt-val)

Configure, build, and run with the :ref:`CMake consumer recipe
<cmake-consumer>`.

Expected output:

.. code-block:: text

   [[1, 2], [3, 4]]
   [2,2]

Continue with :doc:`Workflows <workflows>` for arithmetic and conversion. The
generated declarations are in the :doc:`C++ API reference <../../api/cpp_val>`.
