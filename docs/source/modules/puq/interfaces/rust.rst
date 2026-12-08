.. _puq-rust:

Rust
====

The ``scinumtools3::puq`` module provides an owned ``Quantity`` backed by the
native C++ class. Unit parsing, validation, conversion, and formatting use the
same implementation as C++ and Python.

Basic examples
--------------

Add ``scinumtools3`` to the Cargo dependencies. A compatible native SDK is
preferred automatically; bundled source is the fallback. See the
:doc:`Rust binding setup <../../../integrations/rust>` for HDF5 prerequisites.

.. code-block:: rust

   use scinumtools3::puq::Quantity;

   fn main() -> scinumtools3::Result<()> {
       let length = Quantity::new("3.048*m")?;
       let feet = length.convert("US_ft")?;
       println!("{}", feet.to_string()?); // 10*ft
       assert_eq!(feet.get_value()?, 10.0);
       Ok(())
   }

Common workflows
----------------

.. list-table::
   :header-rows: 1

   * - Task
     - Calls
     - Result
   * - Construct a quantity
     - ``Quantity::new(expression)`` or ``from_value(value, units)``
     - ``Result<Quantity>``
   * - Convert units
     - ``quantity.convert(units)``
     - Independent ``Quantity``
   * - Read a scalar estimate
     - ``quantity.get_value()``
     - ``Result<f64>`` in current units
   * - Read a scalar uncertainty
     - ``quantity.uncertainty()``
     - ``Result<Option<f64>>`` in current units
   * - Inspect a built-in catalog
     - ``catalog(Catalog::Prefixes, json)``; ``Catalog::BaseUnits.text(json)``
     - ``Result<String>`` as text or JSON
   * - Format
     - ``quantity.to_string()``
     - ``Result<String>`` using the native formatter
   * - Use quantities with MAT or DIP
     - ``mat::MatterSpec``; ``ValueNode::get_units``; MAT mass getters
     - The same ``puq::Quantity`` type
   * - Release resources
     - Drop the quantity
     - Native handle released automatically

Conversions return owned quantities; dropping the source or a MAT object does
not invalidate a quantity already returned from it. Failures use the crate's
``Result`` and preserve native diagnostics. ``get_value`` requires a scalar;
formatting retains the native unit representation.

**DIPL developer tools.** PUQ quantity operations are separate from the DIPL
formatter, validator, and linter. The ``dip`` module provides formatting;
use ``snt dip validate`` and ``snt dip lint`` for standalone source checks.

Current limitations and differences
-----------------------------------

- Rust constructors use ``new``/``from_value`` and return ``Result``.
  ``to_string`` is also fallible because it calls the native formatter.
- The safe wrapper covers construction, conversion, scalar estimates, scalar
  uncertainty access, built-in catalogs, and formatting. Quantity arithmetic
  operators, array access, uncertainty sampling, and unit-system contexts are
  not yet wrapped.
- Uncertainty access is scalar-only. Use the formatted quantity text when an
  array or non-scalar uncertainty is needed.
- The raw ``scinumtools3-sys`` crate also exposes calculator evaluation and the
  legacy fixed-buffer formatter through the C ABI.

Binding reference
-----------------

Use the workflows above to choose an operation; this is the complete lookup
index for the safe quantity wrapper.

- ``puq::Quantity::new(expression) -> Result<Quantity>``.
- ``Quantity::from_value(value: f64, units) -> Result<Quantity>``.
- ``convert(units) -> Result<Quantity>``.
- ``get_value() -> Result<f64>``.
- ``uncertainty() -> Result<Option<f64>>``.
- ``to_string() -> Result<String>``.
- ``Catalog`` variants ``UnitSystems``, ``Prefixes``, ``BaseUnits``,
  ``DerivedUnits``, ``Constants``, ``Quantities``, ``TemperatureUnits``, and
  ``LogarithmicUnits``.
- ``catalog(Catalog, json: bool) -> Result<String>`` and
  ``Catalog::text(json: bool) -> Result<String>``.
