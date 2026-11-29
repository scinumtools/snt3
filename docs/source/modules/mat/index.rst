.. _mat-materials:

MAT — Materials
---------------

The ``MAT`` (Materials) module provides a standalone C++ calculator for
chemical elements, stoichiometric substances, material mixtures, and their
matter properties. It builds on :doc:`PUQ <../puq/index>` for dimensional
quantities and on the internal expression-solver layer for formula parsing.

MAT has no DIPL dependency. A host program can parse formulas and mixtures,
inspect typed composition records, and calculate mass, volume, and number
densities using only the public MAT headers. DIPL shorthand integration is a
separate later deliverable; it will consume this API rather than duplicate its
physics.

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

Normalization
-------------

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

Here :math:`\bar m` is the mean species mass and ``get_composite_mass()`` returns
that mean. This makes mass-fraction mixtures dimensionally consistent when a
density is supplied.

Component weights and their accumulated sums must be finite. Values outside
the supported numeric range are rejected rather than returned as infinite
counts or undefined fractions.

Matter semantics
----------------

``MatterSpec`` uses ``std::optional<puq::Quantity>`` so an omitted value is
distinct from a supplied zero. Each input must contain a single value;
arrays with multiple entries are rejected. MAT derives missing quantities when enough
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

Typed results
-------------

The ``data_components()``, ``data_composite()``, and ``data_matter()`` methods
return value records from ``snt/mat/data.h``. They are programmatic APIs;
string formatting is only a presentation layer. ``CompositeData::sum`` is the
reference-batch aggregate. ``CompositeData::avg`` and ``MatterData::avg`` are
descriptive arithmetic means of their component rows, not physical mixture
means.

Standalone use
--------------

.. code-block:: cpp

   #include <snt/mat/material.h>
   #include <snt/mat/substance.h>

   using namespace snt;

   mat::Substance water("H2O");
   const mat::CompositeData formula = water.data_composite();

   mat::MatterSpec matter;
   matter.mass_density = puq::Quantity(1.02, "g/cm3");
   matter.volume = puq::Quantity(1.0, "L");
   const mat::Material brine(
       {{"H2O", 0.965}, {"NaCl", 0.035}},
       mat::Norm::MASS_FRACTION,
       true,
       matter
   );

   const auto components = brine.data_components();
   const auto matter_data = brine.data_matter();

The ``examples/mat/Standalone`` program demonstrates these calls. The
``examples/mat/InstalledConsumer`` project validates that an installed package
links ``snt-mat`` and propagates its public PUQ dependency.

CMake consumers link the exported target directly:

.. code-block:: cmake

   find_package(snt CONFIG REQUIRED)
   target_link_libraries(application PRIVATE snt-mat)

Application facade, Python, and CLI
-----------------------------------

Applications that follow the SNT command boundary can use the typed MAT facade
in ``snt-api`` instead of constructing MAT objects themselves:

.. code-block:: cpp

   #include <snt/api/mat_eval.h>

   const auto water = snt::api::evaluate_mat_substance("H2O");

The native ``snt mat`` command uses this facade for element, substance, and
material evaluation, then formats the returned records. The facade is enabled
with ``ENABLE_MAT`` and does not couple MAT to DIPL. See the :doc:`MAT API
commands <../api/mat>` and :doc:`CLI guide <../../integrations/cli>`.

Python exposes the native ``Element``, ``Substance``, and ``Material`` classes
in ``scinumtools3.mat``; the command-oriented facade is also available as
``scinumtools3.api.mat``. REST exposes ``/snt/mat/element``,
``/snt/mat/substance``, and ``/snt/mat/material``, while MCP exposes a ``mat``
tool, the C ABI provides opaque MAT records, Rust wraps those records in
``mat``, and WebAssembly provides ``loadMAT``. These integrations return the
typed records directly; they do not reimplement MAT physics or parse CLI text.

Physical assumptions and limits
-------------------------------

Compiled reference data
~~~~~~~~~~~~~~~~~~~~~~~

``devtools/build_periodic_table.py`` imports the NIST Atomic Weights and
Isotopic Compositions table and NIST Atomic Spectra Database (ASD) ionization
energies. It uses only Python's standard library. Generated headers are
checked in, so building and using MAT requires no network access.

The isotope table retains absolute mass uncertainties, abundance uncertainties,
and extrapolation flags. ``find_ionization_energy(Z, q)`` from
``snt/mat/ionization.h`` returns the ground-state energy needed to remove one
electron from the ion initially at charge ``q``. It preserves the reported
uncertainty, significant digits, bibliography identifiers, and NIST's evaluated,
theoretical, or semiempirical classification. A missing stage returns
``nullptr``; an unknown energy or uncertainty remains ``std::nullopt``.
``cumulative_ionization_energy(Z, q)`` sums the stages from neutral to charge
``q`` and returns ``std::nullopt`` if any required energy is unknown or absent.
MAT automatically applies complete sums to positive atomic ion masses. These
reference energies are not a complete set of isotope-resolved binding energies
or electron affinities; the limits described below still apply.

``element_data_sources.json`` records retrieval time, exact source queries,
response SHA-256 hashes, coverage counts, and the ASD version. Regenerate with:

.. code-block:: bash

   python3 devtools/build_periodic_table.py --snapshot-dir /tmp/nist-mat

For offline regeneration, pass ``--isotopes-html``, ``--ionization-csv``, and
``--ionization-info-html`` pointing at those snapshots. ``--output-dir`` can
select a temporary directory for review. The importer validates all responses
before replacing the generated files and rejects incomplete downloads.

Model limits
~~~~~~~~~~~~

- Isotope masses are relative neutral-atom masses from the MAT periodic table.
  For positive charge :math:`q`, MAT calculates
  :math:`m_q = m_0 - q m_e + \sum_{i=0}^{q-1} I_i/c^2`
  using NIST reference-element ground-state ionization energies. The energy
  term has a positive sign: removing bound electrons requires energy.
  Energy-to-mass conversion uses the CODATA 2022 value
  :math:`1\,u\,c^2 = 931494103.72\,\mathrm{eV}`.
- If any required stage is absent or unknown, MAT applies no partial energy
  correction. Negative ions also lack a correction because electron affinities
  are not yet imported. These cases use electron rest-mass subtraction/addition
  and set ``ion_mass_approximation``. Complete NIST sums instead set
  ``ion_mass_correction``; mixed compositions can set both flags. Element
  records also expose ``applied_ionization_energy_eV``. CLI output labels the
  applied model, and composition and density calculations use the resulting masses.
- Applying a correction does not guarantee precision ion masses. NIST stages
  can be evaluated, theoretical, or semiempirical and have reported or unknown
  uncertainties. Reference-element energies are reused for explicit isotopes
  and natural averages without isotope shifts. Source and conversion-factor
  uncertainties are not propagated into MAT's nominal mass outputs. The number
  of printed digits is not an accuracy claim; precision work needs isotope-specific
  reference data and a complete uncertainty budget.
  The isotope table, ASD energies, and CODATA particle masses also originate
  from separate evaluations, so an ion constructed from a neutral isotope mass
  need not exactly equal the independently tabulated free-particle mass.
- Formula masses are per formula unit in atomic mass units. The numerical
  relation to g/mol is useful for composition work but MAT does not label the
  result as a molar mass.
- Natural mode uses positive natural abundances normalized by their sum.
  Elements without a positive natural abundance raise an error.
- Default-isotope mode selects the most abundant isotope. When no isotope has
  a positive natural abundance, it selects the NIST representative isotope
  reported in square brackets (for example Tc-98, Rn-222, and Pu-244). NIST
  does not specify representative isotopes for Z >= 95, so those elements use
  the first isotope in the table deterministically.
- Proton, neutron, and electron expressions use their CODATA 2022 free-particle
  rest masses. A sum such as ``[p]2[n]2[e]2`` is not a helium-4 atom: it omits
  the nuclear and electronic binding energy. MAT does not calculate nuclear
  binding energy.
- MAT models stoichiometric substances and mechanical mixtures. It does not
  model chemical bonding, reactions, phase equilibria, activity, or
  thermodynamic state.

The DIPL shorthand adapter remains deferred. It depends on DIPL support for
explicit function arguments and call context, and will be delivered as a
separate optional ``snt-mat-dip`` target rather than coupling ``snt-mat`` to
DIPL.
