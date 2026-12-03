.. _mat-rust:

Rust
====

The ``scinumtools3::mat`` module exposes ``Element``, ``Substance``,
``Material``, ``MatterSpec``, and ``Norm`` with the same roles as C++.
Objects own native C++ instances, and physical getters return the shared
``puq::Quantity`` type.

Basic examples
--------------

Add ``scinumtools3`` to the Cargo dependencies and configure its native SDK
and HDF5 prerequisites as described in the
:doc:`Rust binding setup <../../../integrations/rust>`.

.. code-block:: rust

   use scinumtools3::mat::Substance;

   fn main() -> scinumtools3::Result<()> {
       let water = Substance::new("H2O")?;
       println!("{}", water.get_component_mass()?.to_string()?);
       Ok(())
   }

Use typed matter inputs for a mixture:

.. code-block:: rust

   use scinumtools3::{mat::{Material, MatterSpec, Norm}, puq::Quantity};

   fn main() -> scinumtools3::Result<()> {
       let mut brine = Material::with_norm(
           "0.965 <H2O> 0.035 <NaCl>", Norm::MassFraction,
       )?;
       brine.set_matter(&MatterSpec {
           mass_density: Some(Quantity::new("1.02*g/cm3")?),
           volume: Some(Quantity::new("1*L")?),
           ..Default::default()
       })?;
       if let Some(mass) = brine.get_mass()? {
           println!("{}", mass.to_string()?);
       }
       Ok(())
   }

Common workflows
----------------

.. list-table::
   :header-rows: 1

   * - Task
     - Calls
     - Result
   * - Construct a native object
     - ``Element::new``, ``Substance::new``, ``Material::new``
     - Owned object with native defaults
   * - Read atomic or formula mass
     - ``get_component_mass()`` on Element or Substance
     - ``Result<Quantity>``
   * - Read aggregate composition mass
     - ``get_composite_mass()`` on Substance or Material
     - ``Result<Quantity>``
   * - Supply density, volume, or mass
     - ``set_matter(&MatterSpec)``
     - Validated native matter state
   * - Extend composition
     - ``Substance::add(element, count)`` or ``Material::add(formula, amount)``
     - Native object recomputed in place
   * - Read complete canonical records
     - Compatibility ``element``, ``substance``, ``material`` functions; ``json``
     - ``MatResult`` and JSON text

Matter getters return ``Result<Option<Quantity>>``; ``None`` means the inputs
do not determine that value. Returned quantities are independent owned values.
Native objects are released by ``Drop``. Matter updates preserve the previous
state if validation fails. Errors use ``Result`` and native messages.

**DIPL developer tools.** MAT objects are independent of DIPL source tooling.
The ``dip`` module provides formatting. Use the CLI for standalone DIPL
validation and linting.

Current limitations and differences
-----------------------------------

- The module and type names follow C++; Rust uses ``new``, ``Result``/``?``,
  and explicit borrowing. Constructors use native default isotope selection.
- The safe object surface covers construction, mass and matter accessors,
  particle counts, formatting, and incremental composition updates.
  Full typed composition-row records, all constructor overloads, and MAT
  arithmetic operators are not yet wrapped.
- Existing evaluation functions and ``MatResult::json`` remain available for
  canonical records and isotope options without changing existing callers.

Binding reference
-----------------

Use the workflows above to choose an operation; the following is the complete
lookup inventory of the current safe MAT surface.

Native objects
~~~~~~~~~~~~~~

- ``Element::new(expression)``, ``Substance::new(expression)``,
  ``Material::new(expression)``.
- ``Material::with_norm(expression, Norm)``; variants are ``Number``,
  ``NumberFraction``, and ``MassFraction``.
- All three objects expose ``to_string``, ``set_matter``, ``get_mass``,
  ``get_mass_density``, ``get_number_density``, ``get_total_number_density``,
  ``get_volume``, ``protons``, ``neutrons``, and ``electrons``.
- ``Element::get_component_mass`` and ``Substance::get_component_mass``.
- ``Substance::get_composite_mass`` and ``Material::get_composite_mass``.
- ``Substance::add(expression, proportion: i32)`` and
  ``Material::add(expression, proportion: f64)``.
- ``MatterSpec`` owns optional ``Quantity`` fields ``number_density``,
  ``mass_density``, ``volume``, and ``mass``.

Compatibility evaluation functions
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

- ``mat::element(expression)`` and ``element_with(expression, natural, &matter)``.
- ``mat::substance(expression)`` and ``substance_with(expression, natural, &matter)``.
- ``mat::material(expression)`` and
  ``material_with(expression, normalization, natural, &matter)``.
- ``MatterInput`` has optional string fields ``number_density``, ``mass_density``,
  ``volume``, and ``mass``. Normalization strings are ``number``,
  ``number_fraction``, and ``mass_fraction``.
- ``MatResult::json()`` returns the complete canonical record.
