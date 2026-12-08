.. _puq-concepts:

Concepts and model
==================

PUQ represents a numerical value, optional uncertainty, and physical units as
one ``Quantity``. Units stay attached to the value while it is passed through
calculations, so incompatible additions and subtractions are rejected instead
of silently combining unrelated dimensions.

.. _puq-constructing-quantities:

Constructing quantities
-----------------------

Construct a quantity from a value and a unit expression, or parse the complete
quantity from text. ``to_string()`` formats it for display:

.. code-block:: cpp

   #include <string>
   #include <snt/puq/quantity.h>

   snt::puq::Quantity length(2.5, "m");
   snt::puq::Quantity width("40*cm");
   std::string text = length.to_string();

For measured data, pass an absolute uncertainty in the same units as the
estimate:

.. code-block:: cpp

   snt::puq::Quantity mass(1.250, 0.005, "kg");

PUQ retains uncertainty and units in the resulting quantity. Values may also
be arrays; their shape is preserved by quantity operations and conversions.

.. _puq-dimensional-arithmetic:

Dimensional arithmetic
----------------------

The standard arithmetic operators combine dimensions according to unit
algebra. Multiplication and division derive new dimensions, while addition and
subtraction require compatible dimensions:

.. code-block:: cpp

   snt::puq::Quantity area = length * width;
   snt::puq::Quantity total_length = length + width;

The first result has area dimensions. The second is valid because metres and
centimetres are compatible; PUQ performs the necessary conversion. Adding a
mass to a length instead raises a PUQ error. The complete C++ declarations are
in the :doc:`PUQ C++ API <../../api/cpp/puq/quantities>`.

.. _puq-calculation:

PUEL calculation
----------------

PUEL is the Physical Units Expression Language used by PUQ to describe
quantities, units, arithmetic, and supported mathematical operations. The
``Calculator`` evaluates a PUEL expression and returns its typed ``Quantity``
result.

.. _puq-evaluating-expressions:

Evaluating an expression
~~~~~~~~~~~~~~~~~~~~~~~~

Create a calculator when an application needs to evaluate user input or a
configuration expression at run time:

.. code-block:: cpp

   #include <snt/puq/calc/calculator.h>

   snt::puq::Calculator calculator;
   snt::puq::Quantity speed = calculator.eval("12*km / 3*h").value;

Expressions may combine compatible quantities. PUQ evaluates their numerical
operations and derives the output dimensions, while retaining any uncertainty
information carried by the inputs.

.. _puq-parsing-unit-expressions:

Parsing unit expressions
~~~~~~~~~~~~~~~~~~~~~~~~

When only a unit expression must be parsed or inspected, use the
``UnitSolver``. It is useful for validating a unit supplied independently of a
quantity value:

.. code-block:: cpp

   #include <snt/puq/solver/unit_solver.h>

   snt::puq::UnitSolver solver;
   auto unit = solver.eval("kg*m/s2");

The :doc:`PUEL specification <../../puel/index>` defines the language in
detail. For command-oriented C++ evaluation, formatting, and inspection, see
the :ref:`PUQ command guide <module-api-puq>`.

.. _puq-mathematical-operations:

Unit-aware mathematical functions
---------------------------------

The functions in ``snt/puq/math.h`` operate on a complete ``Quantity``,
``Measurement``, or ``Result`` rather than on a bare number. They derive the
result dimensions, retain uncertainty, and reject arguments outside the
function's physical domain. For example, a square root halves unit exponents,
trigonometric functions accept angles or dimensionless values, and logarithms
require dimensionless arguments.

.. code-block:: cpp

   #include <iostream>
   #include <snt/puq/math.h>
   #include <snt/puq/quantity.h>

   int main() {
       snt::puq::Quantity area(9.0, 0.6, "m2");
       snt::puq::Quantity side = snt::puq::math::sqrt(area);
       snt::puq::Quantity larger(4.0, "m");
       std::cout << side.to_string() << "\n";  // Output: 3.00(10)*m
       std::cout << snt::puq::math::max(side, larger).to_string() << "\n";  // Output: 4*m
       return 0;
   }

The same header provides powers, logarithms, trigonometry, roots, absolute
values, rounding, extrema, and array sums. Use ``sum`` to reduce an array
quantity to one scalar with the same units. These helpers are distinct from
operators available inside a PUEL expression; Python exports only the subset
listed in :doc:`its binding reference <interfaces/python>`.

.. _puq-conversion:

Conversion and unit systems
---------------------------

Conversion creates a new ``Quantity`` expressed in target units. The original
quantity remains unchanged, which makes it safe to retain both a canonical
calculation value and a display-specific representation.

.. _puq-compatible-conversions:

Converting compatible quantities
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Pass a target unit expression to ``Quantity::convert()``:

.. code-block:: cpp

   #include <snt/puq/quantity.h>

   snt::puq::Quantity distance("US_mi");
   snt::puq::Quantity distance_km = distance.convert("km");

The target must be dimensionally compatible with the source. PUQ reports an
error instead of converting, for example, a length to seconds. The same method
can convert derived units such as speed, energy, or pressure.

.. _puq-system-conversions:

Systems and contextual conversions
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

PUQ supports SI, US customary, ESU, and other registered unit systems. Most
conversions can infer all required information from the source and target
units. Some cross-system conversions need an explicit physical-quantity
context; the ``convert`` overload accepts a target system and quantity name
for that case.

The active ``UnitSystem``, its nested contexts, and custom-unit definitions
belong to the calling thread. Each new thread starts in SI. A context opened
in one thread does not change conversions in another; create and close nested
contexts on the same thread, and register required custom units in that thread.
Unit-expression caches and calculator solvers are also per thread. Built-in
unit definitions are shared for reading.

The command-oriented C++ API supports selectable systems, formatted output,
and unit-definition lists. See :doc:`PUQ systems API
<../../api/cpp/puq/systems>` for the C++ system and conversion classes.

.. _puq-unit-catalogs:

Unit catalogs and reporting
~~~~~~~~~~~~~~~~~~~~~~~~~~~

Unit catalogs expose registered systems, base and derived units, prefixes,
constants, and physical quantities for help output, validation, and generated
interfaces. The C++ listing helpers return formatted text or JSON:

.. code-block:: cpp

   #include <snt/puq/lists.h>

   std::string table = snt::puq::lists::derived_units();
   std::string json = snt::puq::lists::unit_systems(true);

The Python binding exposes the same catalogs as ``scinumtools3.puq.lists``,
Rust exposes them through ``puq::catalog`` and ``puq::Catalog``, and the C ABI
through ``snt_puq_catalog_text``. The CLI provides the ``snt puq list``
commands. See the :doc:`command guide <interfaces/cli>` for
interface-specific examples.

C and Rust can also read a quantity's scalar absolute uncertainty with
``snt_puq_quantity_has_uncertainty``/``snt_puq_quantity_get_uncertainty`` and
``Quantity::uncertainty`` respectively. Use formatted quantity text for array
or non-scalar uncertainty values.

.. _puq-distribution-uncertainty:

Distribution-aware uncertainty (opt in)
---------------------------------------

Ordinary quantity arithmetic uses fast first-order propagation. To examine a
nonlinear calculation under an assumed input distribution, call
``Quantity.monte_carlo`` explicitly. The callable receives sampled quantities
with the same units as the inputs. Reusing a sampled input preserves its
correlation, as in ``x * x``:

.. code-block:: python

   from scinumtools3.puq import Quantity

   x = Quantity(0.5, 0.4, "m")
   result = Quantity.monte_carlo(
       lambda x: x * x, [x], distributions=["normal"],
       samples=100_000, seed=42, coverage=0.95,
   )
   print(result.quantity)  # Sample mean and standard uncertainty, in m²
   print(result.lower, result.upper)  # Central 95% coverage interval

For ``minimum`` and ``maximum``, ordinary evaluation selects the input with the
smaller or larger nominal value and retains its uncertainty sources. This is a
local approximation when uncertain inputs overlap. To include the possibility
that either input is the minimum or maximum, propagate the operation through
the sampled inputs:

.. code-block:: python

   from scinumtools3.puq import Quantity, minimum, maximum

   left = Quantity(0.0, 1.0, "m")
   right = Quantity(0.0, 1.0, "m")
   smaller = Quantity.monte_carlo(minimum, [left, right], seed=42)
   larger = Quantity.monte_carlo(maximum, [left, right], seed=42)
   print(smaller.quantity, larger.quantity)

For several inputs, list the original quantities in the order expected by the
callable. They are sampled independently unless they share an uncertainty
source. Each sampled quantity retains its units, so ordinary PUQ arithmetic
still checks dimensions:

.. code-block:: python

   distance = Quantity(10.0, 0.2, "m")
   duration = Quantity(2.0, 0.1, "s")
   speed = Quantity.monte_carlo(
       lambda distance, duration: distance / duration,
       [distance, duration],
       distributions=["normal", "uniform"],
       samples=100_000, seed=42,
   )
   print(speed.quantity)             # Mean and standard uncertainty, in m/s
   print(speed.lower, speed.upper)  # Central 95% coverage interval, in m/s

To model correlated normal inputs, set their correlation *before* sampling:

.. code-block:: python

   first = Quantity(4.0, 0.2, "m")
   second = Quantity(3.0, 0.3, "m")
   Quantity.correlate(first, second, 0.8)
   difference = Quantity.monte_carlo(
       lambda a, b: a - b, [first, second], seed=42,
   )

The same source is drawn once per sample and reused wherever it appears. This
also applies when the same quantity is listed twice, for example
``Quantity.monte_carlo(lambda a, b: a - b, [x, x])`` has zero spread. Partially
correlated uniform inputs are not supported by this API.

``normal`` is the default distribution. Use ``"uniform"`` for a rectangular
input specified by its standard uncertainty: the sampled half-width is
``sqrt(3) * uncertainty``. The seed makes results reproducible. Inputs must be
scalar; the callable must produce one finite output value per sample. Domain
errors or non-finite samples raise an error rather than silently discarding
draws. Distribution-aware results depend on the assumed input distributions;
the default first-order calculations are unaffected.
