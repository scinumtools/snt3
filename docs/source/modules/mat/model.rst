.. _mat-model:

Concepts and model
==================

MAT models chemical composition and the physical quantities that can be
derived from it. The model is deliberately smaller than a general chemistry
system: it represents elements, stoichiometric substances, mechanical
mixtures, and their matter properties.

.. _mat-composition-model:

Model
-----

``Element``
    One atom species, optionally repeated. It holds an explicit isotope, a
    natural-abundance average, or a deterministic default isotope, together
    with proton, neutron, electron, charge, and mass data.

``Substance``
    A chemical formula made from elements, such as ``H2O`` or
    ``Mg(NO3)2``. Its composition is expressed per formula unit.

``Material``
    A mechanical mixture of substances, such as
    ``0.2 <H2O> 0.8 <NaCl>``. The components retain their substance identity.

``Matter``
    Optional mass, volume, mass-density, reference-number-density, and
    derived total species density information shared by elements, substances,
    and materials.

``Set`` and ``Part``
    The reusable composition foundation used by substances and materials.
    ``Set`` stores members and normalization data; ``Part`` stores a component
    expression, proportion, and component mass.

.. _mat-formula-syntax:

Formula syntax
--------------

Element expressions accept ordinary symbols, isotope state, and charge
state:

.. code-block:: text

   H  He  C{13}  B{11}  C{13+2}  H{-}  D  T  [p]  [n]  [e]

An expression inside braces is ``{isotope[+/-charge]}``. The signed number is
the conventional electric charge in units of the elementary charge:
``C{13+2}`` is a carbon-13 cation with four electrons, while ``C{13-2}`` is an
anion with eight electrons. ``H{1+1}`` is a proton and ``H{1-1}`` is a hydride
anion. A positive charge removes electrons from the neutral atom; a negative
charge adds them.

Substance expressions support implicit stoichiometric counts, parentheses,
duplicate elements, isotope labels, and the proton, neutron, and electron
tokens:

.. code-block:: text

   H2O
   Mg(NO3)2
   B{11}N{14}H{1}6
   [p]3[n]2[e]

Material expressions group substances with angle brackets. An optional
dimensionless amount may precede a group; adjacent groups add implicitly:

.. code-block:: text

   <H2O>
   0.2 <H2O> 0.8 <NaCl>
   0.7808 <N2> 0.2095 <O2> 0.0093 <Ar> 0.0004 <CO2>

.. _mat-matter:

Matter and normalization
------------------------

.. _mat-normalization:

Normalization
~~~~~~~~~~~~~

``Norm::NUMBER`` and ``Norm::NUMBER_FRACTION`` interpret component amounts as
number or count weights. ``Norm::NUMBER_FRACTION`` is the default for
``Material``. Let :math:`p_i` be a number weight, :math:`m_i` a component
mass, and :math:`\rho` a mass density:

.. math::

   P &= \sum_j p_j, \qquad x_i = \frac{p_i}{P}, \\
   m_\mathrm{batch} &= \sum_j p_j m_j, \qquad
   X_i = \frac{p_i m_i}{m_\mathrm{batch}}, \\
   n_\mathrm{ref} &= \frac{\rho}{m_\mathrm{batch}}, \qquad
   n_i = p_i n_\mathrm{ref}.

The raw ``Norm::NUMBER`` mode retains the supplied batch size, so
``2 <H2O> 3 <NaCl>`` has a reference count of five formula units. Fraction
modes normalize the number fractions to one but retain the same physical
batch-mass calculation.

For ``Norm::MASS_FRACTION``, let :math:`w_i` be a mass weight:

.. math::

   W &= \sum_j w_j, \qquad X_i = \frac{w_i}{W}, \\
   q &= \sum_j \frac{w_j}{m_j}, \qquad
   x_i = \frac{w_i/m_i}{q}, \\
   \bar m &= \frac{W}{q}, \qquad
   n_\mathrm{total} = \frac{\rho}{\bar m}.

Here :math:`\bar m` is the mean species mass and ``get_composite_mass()``
returns that mean. This makes mass-fraction mixtures dimensionally consistent
when a density is supplied.

Component weights and their accumulated sums must be finite. Values outside
the supported numeric range are rejected rather than returned as infinite
counts or undefined fractions.

.. _mat-matter-semantics:

Matter semantics
~~~~~~~~~~~~~~~~

``MatterSpec`` uses ``std::optional<puq::Quantity>`` so an omitted value is
distinct from a supplied zero. Each input must contain a single value; arrays
with multiple entries are rejected. MAT derives missing quantities when enough
independent information is present:

- mass density and volume determine mass;
- mass and volume determine mass density;
- mass and mass density determine volume;
- mass density and the reference mass determine number density.

Inconsistent supplied and derived quantities raise ``mat::MatterException``.
Supplying volume alone leaves mass and density unset rather than guessing.
Supplying a density for an empty composition is also rejected.

``Material::add()`` and ``Substance::add()`` regenerate the composition and
derive matter values again from the original ``MatterSpec``. Thus a supplied
mass density stays fixed while the number density follows the new reference
mass. If both densities were supplied and the new composition makes them
inconsistent, the addition raises an exception and leaves the object intact.
Composition and derived properties are encapsulated. Use ``add()`` to change
composition and ``set_matter(MatterSpec)`` to replace physical constraints.
These operations validate a copy before updating the object; invalid inputs
leave the original state intact. ``set_matter({})`` clears matter constraints.

Accessors such as ``get_composite_mass()``, ``get_reference_count()``,
``get_mass_density()``, and ``get_number_density()`` replace direct field
access. Quantities and matter specifications are returned as independent
snapshots, so modifying a returned value cannot change the original object.
``components()`` returns a const map whose references remain valid until the
next object mutation. Typed result records are caller-owned snapshots.

``Element``, ``Substance``, and ``Material`` are final classes. Their ``Set``,
``Part``, and ``Matter`` bases are private implementation details, preventing
updates through base classes that would bypass normalization. To change
isotope selection, formula identity, or normalization mode, construct a new
object with the desired settings.

Substance addition requires matching natural-abundance settings, as material
addition does. A mismatch raises ``mat::SyntaxException`` so an operand's
isotope masses cannot be silently reinterpreted.

Matter inputs and derived values must be finite. Relative consistency checks
use a documented tolerance of :math:`10^{-6}` so values printed by MAT can be
re-entered together, while genuinely contradictory inputs remain rejected.

``number_density`` is the density of reference units. For a substance one
reference unit is a formula unit; for a material it is one mixture reference
batch. ``total_number_density`` is the sum of the species number densities.
For a substance the species are its constituent elements, so the total is the
atom density. For a material the species are its substances, so the total is
the formula-unit density of those substances.

.. _mat-typed-results:

Typed results
~~~~~~~~~~~~~

The ``data_components()``, ``data_composite()``, and ``data_matter()`` methods
return value records from ``snt/mat/data.h``. They are programmatic APIs;
string formatting is only a presentation layer. ``CompositeData::sum`` is the
reference-batch aggregate. ``CompositeData::avg`` and ``MatterData::avg`` are
descriptive arithmetic means of their component rows, not physical mixture
means.
