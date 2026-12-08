.. _val-workflows:

Workflows
=========

VAL operations are used by PUQ, EXS, MAT, and DIP when they need a common value
representation with shape and data-type metadata.

.. _val-workflow-arithmetic:

Apply array and scalar arithmetic
---------------------------------

Binary operations return a new owned value and accept a value pointer:

.. code-block:: cpp

   #include <snt/val/values.h>

   auto samples = std::make_unique<snt::val::ArrayValueFloat64>(
       std::vector<double>{1.0, 2.0, 3.0}
   );
   auto offset = std::make_unique<snt::val::ArrayValueFloat64>(2.0);

   auto shifted = samples->math_add(offset.get());  // Output: [3, 4, 5], shape [3]

The result retains the shape produced by the operation. The original values
remain unchanged unless an in-place ``math_*_equal`` method is used.

.. _val-workflow-conversion:

Convert and inspect a value
---------------------------

Cast between supported data types and inspect the public metadata:

.. code-block:: cpp

   #include <snt/val/values.h>

   auto values = std::make_unique<snt::val::ArrayValueFloat64>(
       std::vector<double>{1.2, 2.8, 3.4}
   );

   auto integers = values->cast_as(snt::core::DataType::Integer32);  // Output: dtype=Integer32
   const auto shape = integers->get_shape();
   const auto dtype = integers->get_dtype();
   const auto count = integers->get_size();

Use the concrete ``DataType`` when an API contract depends on the exact type;
use the wider integer or float groups when only a compatible category matters.

.. _val-workflow-slicing:

Slice a multidimensional array
------------------------------

A slice provides one inclusive range per dimension and returns a new value
with the reduced shape:

.. code-block:: cpp

   auto grid = std::make_unique<snt::val::ArrayValueFloat64>(
       std::vector<double>{1, 2, 3, 4, 5, 6, 7, 8, 9},
       snt::val::Array::ShapeType{3, 3}
   );

   auto block = grid->slice({{0, 1}, {1, 2}});
   const auto block_shape = block->get_shape();  // [2,2]
   // Output: "[[2, 3], [5, 6]]"

Use ``snt::val::Array::max_range`` for an open upper bound. A slice with the
wrong number of dimensions raises an explicit VAL exception.

.. _val-workflow-math:

Apply mathematical and selection operations
-------------------------------------------

VAL supplies element-wise mathematical, comparison, logical, and selection
operations. The result keeps the shape produced by the operation:

.. code-block:: cpp

   auto roots = grid->math_sqrt();                              // Output: shape [3,3]
   auto mask = grid->compare_greater(threshold.get());          // Output: shape [3,3]
   auto selected = grid->where(mask.get(), fallback.get());     // Output: shape [3,3]

The available unary operations include trigonometric, exponential,
logarithmic, root, absolute, floor, ceiling, and rounding functions.
Unsupported value types raise VAL exceptions instead of silently changing the
operation.

.. _val-workflow-formatting:

Format a value for output
-------------------------

Pass formatting settings to ``to_string`` instead of duplicating delimiter and
precision rules in the application:

.. code-block:: cpp

   #include <iostream>
   #include <snt/core/string_format.h>

   snt::core::StringFormatType format;
   format.specifier = 'e';
   format.valuePrecision = 4;
   std::cout << values->to_string(format) << "\n";  // Output: e.g. 1.2000e+00

The same formatting vocabulary is used by the higher-level quantity and
parameter records.
