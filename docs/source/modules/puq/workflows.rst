.. _puq-workflows:

Workflows
=========

These examples show how the native C++ calls combine. Each task links to the
page that explains its rules, options, and interface-specific counterparts.

.. _puq-workflow-measure:

Measure, calculate, and convert
-------------------------------

Keep the unit on every intermediate value so dimensional errors are reported
near the operation that caused them:

.. code-block:: cpp

   #include <snt/puq/calc/calculator.h>
   #include <snt/puq/quantity.h>

   snt::puq::Quantity length(2.5, "m");
   snt::puq::Quantity width("40*cm");
   snt::puq::Quantity area = length * width;
   snt::puq::Quantity area_cm2 = area.convert("cm2");  // Output: 10000*cm2

   snt::puq::Calculator calculator;
   snt::puq::Quantity speed = calculator.eval("12*km / 3*h").value;  // Output: 1.11111*m*s-1

Use :doc:`Concepts and model <quantities>` for arithmetic rules and
:ref:`PUEL calculation <puq-calculation>` for expression evaluation.

.. _puq-converter:

Convert between unit systems
----------------------------

Select a system when the unit text alone is ambiguous or when a cross-system
conversion needs a physical-quantity context:

.. code-block:: cpp

   #include <snt/puq/quantity.h>

   snt::puq::Quantity distance("US_mi");
   snt::puq::Quantity distance_km = distance.convert("km");  // Output: 1.60934*km

Enter a quantity expression and target units to try the native conversion
command in the browser. The optional fields help with units that need an
explicit system or physical-quantity context.

.. raw:: html

   <form id="puq-converter" class="puq-converter">
     <div class="puq-converter-fields">
       <label>Quantity expression<input name="expression" type="text" value="35*eV" required spellcheck="false" autocomplete="off"></label>
       <label>Target units<input name="outputUnits" type="text" value="J" required spellcheck="false" autocomplete="off"></label>
     </div>
     <details>
       <summary>Unit systems and quantity context</summary>
       <div class="puq-converter-fields">
         <label>Input system<input name="inputSystem" type="text" list="puq-system-names" placeholder="Default: SI" spellcheck="false" autocomplete="off"></label>
         <label>Output system<input name="outputSystem" type="text" list="puq-system-names" placeholder="Default: input system" spellcheck="false" autocomplete="off"></label>
         <label>Physical quantity<input name="outputQuantity" type="text" placeholder="Optional, for contextual conversions" spellcheck="false" autocomplete="off"></label>
       </div>
       <datalist id="puq-system-names"></datalist>
     </details>
     <button type="submit">Convert</button>
     <output id="puq-converter-result" aria-live="polite">Enter a conversion and select Convert.</output>
   </form>

The conversion runs locally in the browser. No expression is sent to a server.

See :ref:`Conversion and unit systems <puq-conversion>` for the native
conversion rules, including contextual conversions and thread-local unit
systems.

.. _puq-workflow-unit-expression:

Inspect a unit expression
-------------------------

When an application validates a unit without evaluating a complete quantity,
parse the unit expression directly:

.. code-block:: cpp

   #include <snt/puq/solver/unit_solver.h>

   snt::puq::UnitSolver solver;
   auto unit = solver.eval("kg*m/s2");  // Output: kg*m*s-2

See :ref:`PUEL calculation <puq-calculation>` for ``Calculator`` and
``UnitSolver`` details, and :doc:`the PUEL specification <../../puel/index>`
for the language itself.

.. _puq-workflow-uncertainty:

Model uncertainty
-----------------

Ordinary arithmetic uses first-order propagation. Distribution-aware sampling
is an explicit opt-in operation for nonlinear or correlated inputs. See
:doc:`Concepts and model <quantities>` for the available workflow and its
scalar-input restriction.
