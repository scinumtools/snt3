DIPL — Dimensional Input Parameter Language
============================================

DIPL (Dimensional Input Parameter Language) provides a compact and
structured language for defining scientific input parameters. It allows
parameters to be described together with their type, value, physical unit,
default value, constraints, and relationships to other parameters. This
turns a collection of input values into a self-describing parameter model
that can be interpreted consistently by different applications.

DIPL also allows parameters to be expressed in terms of other parameters.
Numerical and logical expressions can therefore be used to define derived
values, conditions, and dependencies directly within the parameter
definition. Combined with PUEL and the underlying VAL and EXS modules,
this provides a consistent way to represent both the data and the logic
associated with scientific input.

DIPL is intended to serve as a common input language across different
scientific tools and applications. The same parameter definition can be
used from C++, Python, or C and through command-line and CMake interfaces,
avoiding the need to implement separate parameter handling and validation
logic for each application.

Language features
-----------------

This overview introduces DIPL's main language features. The complete normative
language specification is provided below.

Structured, typed values
^^^^^^^^^^^^^^^^^^^^^^^^

DIPL is indentation-based: two spaces establish a child level, while a dot
in a name gives the equivalent fully qualified path. Comments begin with
``#``. A value definition has a name, explicit type, value, and—when
numeric—an optional PUEL unit:

.. code-block:: dipl

   simulation
     title str = "Cylinder flow"
     time.timestep float = 1e-3 s
     enabled bool = true
     iterations uint = 250

Scalar types include ``bool``, ``int``/``uint``, ``float``, ``str``,
``char``, and ``byte``; fixed-width integer and floating-point types are also
available. ``none`` represents an explicitly empty value. Arrays declare a
shape after their type; bounds such as ``[3:]`` and ``[:4]`` constrain a
dimension. Arrays can be multidimensional and numerical units apply to every
element:

.. code-block:: dipl

   labels str[3:4] = ["inlet", "wall", "outlet"]
   velocity float[3] = [1.0, 0.0, 0.0] m/s
   matrix float[2,2] = [[1.0, 0.0], [0.0, 1.0]]
   note str = """A string may span
   multiple lines."""

Declarations, definitions, and modifications
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

A declaration establishes a parameter's name, type, shape, and optional
default unit without assigning a value. A definition additionally supplies
the initial value. A later occurrence of the same path is a modification: it
may omit the type but must remain compatible with the declared type, shape,
and dimensions.

.. code-block:: dipl

   # Declaration, completed by a modification.
   mass float kg
   mass = 750 g

   # Definition, followed by a compatible modification.
   length float = 1 m
   length = 25 cm

For dimensional parameters, the unit on the declaration or definition is the
parameter's default unit. Compatible modifications are normalized to that
unit, including values injected from references. The evaluated values above
are therefore ``mass = 0.75 kg`` and ``length = 0.25 m``. A dimensional
incompatibility, such as assigning seconds to ``length``, is rejected.

Typed tabular data
^^^^^^^^^^^^^^^^^^

The ``table`` type turns a compact, typed table block into child arrays. Its
columns may carry units and a ``!delimiter`` property can select a CSV- or
TSV-like separator:

.. code-block:: dipl

   samples table = """
   time float s
   temperature float K
   ---
   0 293.15
   1 294.20
   """

Groups, maps, and lists
^^^^^^^^^^^^^^^^^^^^^^^

Groups organize named children. Keyed collections are maps and indexed
collections are lists; collections may be nested. Map and list declarations
accept array shape syntax: a map constrains its member count in one dimension,
while a list may use multiple dimensions and address items by coordinate:

.. code-block:: dipl

   materials map[2]
   materials[water]
     density float = 998.2 kg/m3
   materials[air]
     density float = 1.225 kg/m3

   sensors list[2]
   sensors[]
     name str = "inlet"
   sensors[]
     name str = "outlet"

   grid list[2,2]
   grid[0,0]
     value int = 1
   grid[0,1]
     value int = 2
   grid[1,0]
     value int = 3
   grid[1,1]
     value int = 4

References, slices, and templates
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

References use braces. A local reference begins with ``?`` and a named-source
reference puts the source before it. Values may be sliced, complete subtrees
can be imported with a trailing dot, and formatted strings interpolate a
reference with double braces:

.. code-block:: dipl

   speed float = ({?distance} / {?duration})
   first_component float = {?velocity}[0]
   message str = f"Speed: {{?speed}}"

Long strings can also be assembled from adjacent quoted segments inside
parentheses. Prefix individual segments with ``f`` to interpolate references;
plain segments remain literal. No spaces or newlines are inserted between
segments:

.. code-block:: dipl

   message str = (
     "Speed: "
     f"{{?speed}}"
     "\nMeasurement complete."
   )

Derived values and decisions
^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Numerical and logical expressions support arithmetic, comparisons, Boolean
operators, parentheses, exponentiation, and built-in numerical functions.
They establish dependencies which are resolved before values are validated:

.. code-block:: dipl

   area float = ({?width} * {?height})
   reynolds float = ({?density} * {?speed} * {?diameter} / {?viscosity})
   stable bool = (({?reynolds} < 2e3) || ({?reynolds} > 4e3))

Validation, metadata, and provenance
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Properties immediately below a value add validation, display guidance,
categorization, and scientific provenance. ``{.}`` is the normalized value of
the enclosing node and is available in a condition:

.. code-block:: dipl

   temperature float = 293.15 K
     !condition ({.} > 0 K)
     !tags ["initial", "measured"]
     ?descr "Initial fluid temperature"
     ?doi "10.0000/example.dataset"
     ?license "CC BY 4.0"

``!options`` restricts permitted values, ``!format`` validates strings using
a regular expression, and ``!constant`` prevents later modifications. A
definition may also be declared without a value and completed by a later
compatible modification; compatible units are converted to the definition's
unit.

The opt-in ``!setup`` directive marks a value for the guided ``snt dip setup``
questionnaire. It does not change parsing or evaluation. The command uses the
DIPL type to choose a prompt, renders ``!options`` with matching ``!labels``,
and checks each answer immediately through the normal parser. Invalid input is
reported at its prompt; the complete project is validated again before saving.
A marked value without a default is required; marked arrays accept a DIPL value
expression. Conditions and formats remain the validation rules for the answer.

.. code-block:: dipl

   solver
     method str = "rk4"
       ?descr "Time integration method"
       !options ["euler", "rk4", "adaptive"]
       !labels ["Euler", "Runge–Kutta 4", "Adaptive Runge–Kutta"]
       !setup

     steps int = 500
       !condition ({.} > 0)
       !setup

.. _dipl-tag-design:

Tags for discovery and selection
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Use tags to classify nodes for discovery and selection, such as identifying
settings used by an exporter, diagnostic tool, or user interface. Keep tags as
simple labels; they should not encode instructions, expressions, dependencies,
or formatting rules.

Structured behavior belongs in typed DIPL nodes and reusable schemas. For
example, an optional child schema can define export units or applicability.
Descriptive information belongs in metadata. Consuming applications select
nodes by their tags, inspect their typed settings and metadata, and implement
the relevant behavior.

This separation keeps configuration explicit, supports validation and reuse,
and avoids creating an application-specific language inside tag strings.

External sources and custom units
^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^

Named sources make external DIPL documents or raw text available without
copying them into the local file. Custom PUEL units can be declared alongside
the parameters:

.. code-block:: dipl

   $source constants = "data/constants.dip"
   $unit cell_length = 2.5 m

   proton_mass float = {constants?proton_mass}
   domain_length float = 4 [cell_length]

Reusable schemas
^^^^^^^^^^^^^^^^

Schemas declare reusable, validated structures. They can be applied to groups,
map items, lists, or complete collections:

.. code-block:: dipl

   $schema material
     density float kg/m3
     conductivity float W/(m*K)

   materials[copper] : material
     density = 8960
     conductivity = 401

Schemas can also require metadata on each applying group or item, and on
individual members. ``required`` checks that a metadata annotation is present;
``nonempty`` additionally rejects empty and whitespace-only values. Schema
member defaults count toward these checks, while an explicit empty instance
annotation overrides the default and fails ``nonempty``:

.. code-block:: dipl

   $schema citation
     !metadata authors required
     locator str
       ?url "https://example.org/reference"
       !metadata url nonempty

   records map : citation
   records[example]
     ?authors "Example author"
     locator = "Section 1"

The first constraint applies to metadata on each citation item. The second
applies to the ``locator`` member and accepts its inherited URL default.
Constraints are checked after schema defaults and instance annotations have
been combined, including after overrides. List-valued metadata must contain at
least one nonempty item under ``nonempty``. Constraints from multiple applied
schemas are all enforced. Schema inspection exposes the declared rules.
DIPH5 stores evaluated metadata and schema provenance, but does not store
reusable schema definitions; constraints are checked when parsing the source
project and cannot be re-applied when loading a snapshot.

Value overrides
^^^^^^^^^^^^^^^

Top-level ``$override`` regions tune values in an existing model. They are
collected before evaluation and preserve declaration types, units, properties,
and constraints. Dotted paths and nested path prefixes are both supported:

.. code-block:: dipl

   $override
     simulation.steps = 1024

   simulation
     steps int = 100

Dependencies and existing conditional definitions use the replacement values.
Duplicate targets and targets that are not instantiated are errors. Item groups
such as ``items[key]`` and ``items[]`` create items in schema-backed maps and
lists. See the
`Overrides specification
<https://github.com/scinumtools/snt3/blob/main/docs/dipl/syntax/overrides.md>`_
for syntax, evaluation order, units, and host registration rules.

Conditional definitions
^^^^^^^^^^^^^^^^^^^^^^^

Conditional blocks select definitions from logical expressions. Only the first
matching branch is evaluated:

.. code-block:: dipl

   @if ({?enabled})
     mode str = "active"
   @else
     mode str = "disabled"
   @end

Applications may additionally register host-defined functions that return
values or node trees. Their names and semantics belong to that application;
all built-in DIPL constructs above have the portable language semantics
defined by the specification.

Specification
-------------

.. image:: https://zenodo.org/badge/DOI/10.5281/zenodo.23376301.svg
   :target: https://doi.org/10.5281/zenodo.23376301
   :alt: DIPL Language Specification v1.0.0 DOI

* Specification: `<https://github.com/scinumtools/snt3/blob/main/docs/dipl/specification.md>`_
* Grammar: `<https://github.com/scinumtools/snt3/blob/main/docs/dipl/grammar.ebnf>`_
* `Download the DIPL & PUEL quick reference (PDF) <../dipl-cheatsheet.pdf>`_
* `Download the full DIPL specification (PDF) <../_static/dipl-specification.pdf>`_

.. raw:: html

   <iframe
       src="../_static/dipl-specification.pdf"
       width="100%"
       height="800px"
       style="border: none;">
   </iframe>
   </br></br>
   
Syntax highlighting
-------------------

The repository includes syntax definitions for the main editors and
documentation tools. The `Pygments lexer and style
<https://github.com/scinumtools/snt3/tree/main/docs/dipl/highlight/pygments>`_
are used for ``dipl`` code blocks in this Sphinx documentation. An
`Emacs mode <https://github.com/scinumtools/snt3/tree/main/docs/dipl/highlight/emacs>`_,
`Skylight/Kate definition <https://github.com/scinumtools/snt3/tree/main/docs/dipl/highlight/skylight>`_,
and `TextMate package <https://github.com/scinumtools/snt3/tree/main/docs/dipl/highlight/textmate>`_
are provided for editing DIPL files. A reusable
`C++ highlighter <https://github.com/scinumtools/snt3/tree/main/docs/dipl/highlight/cpp>`_
provides DIPL token spans and the same palette to native applications, including
the SNT3 viewer. The shared
`highlighting test fixture <https://github.com/scinumtools/snt3/blob/main/docs/dipl/highlight/highlighting-test.dipl>`_
covers the language constructs supported by these highlighters.

See the :doc:`rendered Pygments fixture <highlighting>` to verify the Sphinx
highlighting directly.

* Syntax highlighters: `<https://github.com/scinumtools/snt3/blob/main/docs/dipl/highlight>`_

.. toctree::
   :hidden:

   highlighting

Applications
------------

See :doc:`applications using DIPL <../examples/index>` for scientific and
cross-domain examples.
