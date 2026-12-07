Parsing and environments
========================

This detailed topic covers source registration, environment access, cursors,
inspectors, schemas, and overrides. For a first runnable example, start with
:doc:`Getting started <getting-started>`.

The usual C++ DIP workflow is to create a ``DIP`` parser, add one or more DIPL
inputs, and call ``parse()``. Parsing evaluates the definitions and returns an
``Environment`` containing the resulting value nodes.

The file-based calls below assume two separate files in the program's current
working directory. Relative filenames are resolved from that directory.

``parameters.dipl``:

.. code-block:: dipl

   width float = 40 cm

``shared.dipl``:

.. code-block:: dipl

   scale float = 2

Parsing inputs
--------------

.. code-block:: cpp

   snt::dip::DIP dip;
   dip.add_string("length float = 2.5 m");
   dip.add_file("parameters.dipl");
   dip.add_unit("length_unit", "23*au");
   dip.add_source("shared", "shared.dipl");

   snt::dip::Environment env = dip.parse();
   double length = env["length"].as<double>();
   env.save("parameters.diph5");

``add_string`` and ``add_file`` queue definitions for evaluation by
``parse()``. In contrast, ``add_source(name, file)`` reads and evaluates an
external DIPL file immediately in a separate source environment. Its values
can then be referenced using expressions such as ``{shared?scale}``; they
are not automatically added to the local node tree. Register custom units
with ``add_unit(name, expression)`` before parsing the local definitions.
Importing a collection with ``copy {shared?items.}`` also carries its applied
schema definitions, so new ``copy[key]`` items follow the same declarations.
If another definition already uses a required schema name locally, the
import reports a conflict.

For a reusable :doc:`DIPfile project <projects>`, load the complete manifest
instead of registering its units, sources, and code inputs individually:

.. code-block:: cpp

   snt::dip::DIP dip;
   dip.add_project("DIPfile");
   snt::dip::Environment env = dip.parse();

For a single existing artifact, ``DIP::load`` chooses the appropriate loader
from its filename. It accepts ``.dip``, ``.dipl``, ``DIPfile``, and ``.diph5``:

.. code-block:: cpp

   auto env = snt::dip::DIP::load("DIPfile");

Use the explicit parser above when combining inputs or registering custom
units, schemas, and overrides before evaluation.

Environment
-----------

In C++, use a read-only ``Inspector`` for discovery and detailed inspection.
The environment also provides a cursor for direct access to a known path:

* **Cursor:** inspect a known path and traverse groups and collections.
* **Select:** discover value nodes by path and tags, returning independent
  snapshots with their original fully qualified paths.

Use ``env.load("parameters.diph5")`` to restore a previously persisted evaluated
environment without parsing the original DIPL files.

Cursor: inspect a known path
~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Access a path using ``env["path.to.value"]``. The
resulting cursor exposes the evaluated value and its units; groups, maps, and
lists can be traversed using ``items()`` and ``elements()``.

``env["path.to.value"].get_provenance()`` returns the source name, line,
captured source line, and citation metadata for a resolved value. When the
environment was parsed directly or loaded from a DIPH5 v3 file, the
result also includes the matching source-manifest entry with its recorded path
and SHA-256 content fingerprint.

Numeric values are retained internally at their DIPL storage precision. The
C++ cursor can return a lower native type when needed by an application:

.. code-block:: cpp

   int8_t layer_count = env["simulation.layers"].as<int8_t>();
   std::vector<float> samples = env["simulation.samples"].as<std::vector<float>>();

Lower signed, unsigned, and floating-point targets are converted with the
ordinary C++ cast rules. This does not change the values retained by the
environment.

Select: discover and inspect nodes
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Use ``Inspector::select()`` when the path is not known in advance. It accepts
path queries and tag filters and returns independent value snapshots:

.. code-block:: cpp

   #include <snt/dip/inspect/inspector.h>

   snt::dip::Inspector view{env};
   snt::dip::TagFilter filter;
   filter.all = {"export"};
   for (const auto& node : view.select("?physics.", filter))
       std::cout << node->path.name << ": " << node->to_string() << "\n";

For query syntax, tag matching, provenance, array and table inspection,
preview, and dependency graphs, see :doc:`Inspecting environments <inspection>`.

Additional APIs
~~~~~~~~~~~~~~~

For custom behavior, DIP also supports registered value- and node-producing
functions. Those functions are evaluated while parsing and are not part of a
persisted DIPH5 environment; applications that load DIPH5 should treat the
file as evaluated data. Functions accept positional arguments written as
value-node references or scalar literals. The C++ callback overload taking
``(const Environment&, const FunctionArguments&)`` receives standard value-node
snapshots; ``FunctionArguments`` aliases ``ValueNode::ListType``. Referenced
nodes retain their type, array shape, units, and metadata. Literal arguments
use the existing literal parser to infer unnamed ``str``, ``bool``, ``int64``,
or ``float64`` value nodes. Environment-only callbacks remain supported for
calls without explicit arguments. See the
DIPL Functions chapter for syntax and supported argument forms.

Register a C++ value callback through the parser:

.. code-block:: cpp

   #include <snt/dip/dip.h>
   #include <stdexcept>

   snt::dip::DIP parser;
   parser.add_function_value("echo", [](const snt::dip::Environment&,
                                       const snt::dip::FunctionArguments& args) -> snt::dip::ValueNodeData {
       if (args.size() != 1)
           throw std::invalid_argument("echo requires one argument");
       return {args[0]->value ? args[0]->value->clone() : nullptr, args[0]->units};
   });

Value callbacks return ``ValueNodeData``; node-producing callbacks return
``ValueNode::ListType``. The :doc:`Python interface <interfaces/python>` shows
the corresponding Python callback API.

The complete class and function reference is available
in the :doc:`C++ DIP API <../../api/cpp_dip>` documentation.

Functions in numerical and logical expressions
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Registered value functions also work inside parenthesized numerical and logical
expressions. Both solvers dispatch through the same environment registry as
direct calls. New function collections and application callbacks need no
additional solver registration. For example, after loading ``materials``:

.. code-block:: dipl

   protons float = (2 * mat_element_protons("Fe") + 1)
   iron bool = (mat_element_protons(mat_element_expression("Fe")) == 26)
   mass float = (2 * mat_substance_component_mass("H2O")) kg

Arguments can contain nested value-function calls and expressions supported by
the surrounding solver. Their results are passed in source order as independent,
unnamed value-node snapshots preserving value types, shapes, and units. Expression
snapshots do not carry the original node's path or descriptive metadata; use a
direct call when a callback needs that declaration metadata. Array arguments can
come from references or function results, and sliced references retain their
selected shape. Undefined expression arguments and undefined function results
are rejected.

Logical expressions can compare returned numerical quantities and strings, and
combine boolean results with existing operators and predicates. Numerical and
logical solvers retain their existing sets of operators; registering a function
does not add arithmetic operators to the logical solver. Built-in operators keep
their existing precedence over registered names. Calls and arguments evaluate
eagerly, including calls inside logical expressions.

String arguments use DIPL's double quotes, including escaped quotes and commas
or parentheses inside strings. Apostrophes remain available for PUQ units.
Node-producing functions remain limited to imports and tables. When dependency
recording is enabled, expression composition retains function names and ordered
arguments, while referenced values and reads made through the callback's
environment contribute the usual dependency edges. DIPH5 stores evaluated
results and recorded composition, without executable callbacks.

Function collections
--------------------

Related native functions are grouped into explicitly loaded collections. All
collections use the same environment registry and expression adapter. Select
only the collections available in the build:

.. list-table:: Available function collections
   :header-rows: 1
   :widths: 18 42 40

   * - Collection
     - Purpose
     - Availability
   * - :ref:`materials <optional-materials-functions>`
     - MAT composition and physical properties.
     - Built with ``ENABLE_MAT=ON``.
   * - :ref:`hdf5 <optional-hdf5-functions>`
     - Dataset and attribute values, including raw NetCDF-4 reads.
     - Linked ``snt-dip-hdf5`` adapter.

Collections start disabled. Call ``parser.load_functions(name)`` in C++ or
Python, ``parser.load_functions(name)?`` in Rust, or
``snt_dip_parser_load_functions(parser, name, &error)`` in C before parsing.
The CLI accepts ``--functions materials hdf5`` on commands that support
collections, including ``snt dip parse`` and ``snt report``. One-shot source
and project loaders accept the same selection through their ``functions``
argument, for example ``DIP::load(path, false, false, {"hdf5"})`` in C++ or
``DIP.load(path, functions=["hdf5"])`` in Python.

Loading a collection twice is harmless. Unknown or unavailable collections fail
explicitly. A collision with an existing function leaves the registry unchanged.
DIPH5 snapshots contain evaluated values and load without function collections;
supplying collections for a snapshot is rejected. Future collections follow
these same rules and can be added to the list above without changing call syntax.

.. _optional-materials-functions:

Materials (``materials``)
~~~~~~~~~~~~~~~~~~~~~~~~~

This collection calls native MAT constructors and getters. A build with
``ENABLE_MAT=OFF`` omits these functions and the MAT dependency. Importing the
Python MAT module does not enable its DIPL functions. Callers migrating from
automatic MAT registration must explicitly load ``materials``. JavaScript selects
it with ``await loadDIPL({functions: ["materials"]})``.

Use a scalar function to fill a declared node, or a node-producing function to
import several properties from one MAT object:

.. code-block:: dipl

   formula str = "H2O"
   molecular_mass float = mat_substance_component_mass({?formula}) u
   atomic_number float = mat_element_protons("C")

   water mat_substance({?formula})
   carbon mat_element("C", false)
   mixture mat_material("0.2 <H2O> 0.8 <NaCl>", "mass_fraction")

``water.component_mass`` and ``water.composite_mass`` contain quantities that
can be read or referenced like any other DIP value. Scalar mass functions also
return physical units; the declared target units, such as ``u`` or ``kg``, use
normal DIP unit conversion. ``protons``, ``neutrons``, and ``electrons`` are
dimensionless floating-point values, matching MAT's native getters.

Arguments follow these signatures in both scalar and node-producing calls:

.. list-table:: MAT function arguments
   :header-rows: 1
   :widths: 28 72

   * - Function family
     - Arguments
   * - ``mat_element``
     - ``expression[, natural]``
   * - ``mat_substance``
     - ``expression[, natural]``
   * - ``mat_material``
     - ``expression[, normalization[, natural]]``

``expression`` is a scalar string using native MAT syntax. ``natural`` is a
scalar boolean and defaults to ``true``. Material normalization defaults to
``"number_fraction"``; ``"number"`` and ``"mass_fraction"`` use the same
semantics as :doc:`MAT <../mat/model>`. Each argument can instead be a reference
to a scalar node of the corresponding type. Arrays, ``none``, incompatible
types, and incorrect argument counts are rejected.

The node-producing names above export the properties in this table. Append
``_property`` to the family name for the corresponding scalar function, for
example ``mat_material_composite_mass(...)`` or
``mat_element_electrons(...)``:

.. list-table:: Exported properties and scalar function suffixes
   :header-rows: 1
   :widths: 28 72

   * - Function family
     - Properties
   * - ``mat_element``
     - ``expression``, ``component_mass``, ``protons``, ``neutrons``, ``electrons``
   * - ``mat_substance``
     - ``expression``, ``component_mass``, ``composite_mass``, ``protons``, ``neutrons``, ``electrons``
   * - ``mat_material``
     - ``expression``, ``composite_mass``, ``protons``, ``neutrons``, ``electrons``

The adapter calls native MAT constructors and getters; it does not store MAT
objects in DIP. It currently exposes composition properties, without
``MatterSpec`` inputs or composition-table exports. Results are evaluated
during parsing and persist as ordinary DIP values. Built-in names are reserved:
registering another function with the same name and result kind raises the
normal duplicate-registration error.

.. _optional-hdf5-functions:

HDF5 (``hdf5``)
~~~~~~~~~~~~~~~

This collection reads dataset and attribute values through the native HDF5 adapter:

.. code-block:: dipl

   file str = "data.h5"
   scale float = hdf5_dataset({?file}, "/scale")
   values float[2,2] = hdf5_dataset({?file}, "/experiment/values")
   title str = hdf5_attribute({?file}, "/@title")
   scaled float = (2 * hdf5_dataset({?file}, "/scale"))
   valid bool = (hdf5_attribute({?file}, "/scale@valid") == 1)

Both functions require exactly two nonempty scalar strings: a filename and a
selector. Dataset selectors are absolute HDF5 paths. Attribute selectors use
``/object/path@attribute``; ``/@attribute`` selects a root attribute. Escape a
literal ``@`` as ``@@`` in either part of an attribute selector. Filenames may
be absolute or relative to the process working directory. Unicode filenames
and HDF5 object names use UTF-8. Each call opens the file read-only and closes
all handles before returning; files are not cached.

Reads preserve the value's type and array shape. Supported types are signed
and unsigned integers of 8, 16, 32, or 64 bits, IEEE float32/float64, fixed or
variable-length strings, and one-byte ``FALSE=0``/``TRUE=1`` boolean enums.
Integer and float storage follows VAL's existing internal representation.
Fixed strings drop their declared padding. Empty arrays are supported; null
dataspaces, compound records, numeric variable-length data, references, and
other unsupported types fail explicitly. Size products are checked before
allocation. Reads enforce an element-count limit and a 256 MiB limit per
numeric/string buffer, including converted numeric storage; variable-length
string payload totals are checked after HDF5 has allocated them.

These are raw reads, including for NetCDF-4 files. Dimension names, fill values,
``scale_factor``, ``add_offset``, units, and calendars are not interpreted.
Returned values have no inferred physical units. To attach known units in a
numerical expression, multiply the raw result by a quantity such as ``1 K``
and declare the resulting node in ``K``. No NetCDF library is required.
Dependency recording captures ordinary DIPL reference reads and function-call
composition; it does not fingerprint external HDF5 contents. DIPH5 saves the
evaluated values, without embedding the external file automatically.

CMake consumers linking ``snt-dip-hdf5`` get collection availability
automatically. Consumers linking only ``snt-dip`` retain an HDF5-free core;
loading ``hdf5`` there reports an unavailable collection. For manually linked
static archives, include ``<snt/dip/functions/hdf5.h>`` and call
``snt::dip::hdf5::enable_function_module()`` before loading the collection.
The C ABI performs this step itself, including when used through Rust.
The HDF5-free browser runtime does not provide this collection.

Registering schemas from host code
----------------------------------

Use ``add_schema_string(name, body)`` or ``add_schema_file(name, path)`` to
register one reusable schema. Supply its body without a ``$schema`` wrapper,
starting at indentation zero. Registration parses the schema immediately;
values and references are evaluated when the schema is applied during ``parse()``.
Place ``?`` metadata properties before the first body node to describe the
schema definition. Its metadata are available through ``env.schemas.at(name)``
and are not copied onto the applying group, collection, item, or values.
Original source text, file paths, line numbers, and source identities are retained.

.. code-block:: cpp

   snt::dip::DIP dip;
   dip.add_schema_string("settings", "speed float = 2 m/s\n");
   // Alternatively: dip.add_schema_file("settings", "settings.dipl");
   dip.add_string("physics : settings");
   auto env = dip.parse();

Schema names follow DIPL keyword rules and must be unique. Empty bodies and
bodies containing a surrounding ``$schema`` declaration are rejected. Ordinary
``add_string()`` and ``add_file()`` still accept complete DIPL documents.

.. _dip-overrides:

Overriding initial values
-------------------------

Register overrides on ``snt::dip::DIP`` before calling ``parse()``. Use
``add_override_string(body)`` for an inline value-only body; omit the
``$override`` wrapper. The parser applies the replacement while evaluating
the target, so dependent values see it:

.. code-block:: cpp

   snt::dip::DIP dip;
   dip.add_string(
       "simulation\n"
       "  resolution int = 512\n"
       "  cells int = ({?simulation.resolution} * 2)\n");
   dip.add_override_string("simulation.resolution = 1024\n");

   auto env = dip.parse();
   int resolution = env["simulation.resolution"].as<int>(); // 1024
   int cells = env["simulation.cells"].as<int>();           // 2048
   bool overridden = env.get_node("simulation.resolution")->override;

For a separate tuning file, call ``add_override_file(path)`` instead. It
reads an unwrapped override body and retains the file path in provenance:

.. code-block:: cpp

   snt::dip::DIP dip;
   dip.add_project("DIPfile");
   dip.add_override_file("tuning.dip");
   auto env = dip.parse();
   auto provenance = env["simulation.resolution"].get_provenance();
   // provenance.override_source identifies tuning.dip when this node is overridden.

The replacement must satisfy the target's type, units, dimensions, and
constraints. An unmatched or duplicate target is an error. Overrides may be
registered before or after model inputs, but references inside a replacement
must be available when the target is evaluated. The original declaration and
override source remain available through ``get_provenance()`` and in saved
DIPH5 environments. For override body syntax and evaluation rules, see the
:doc:`DIPL language guide <../../dipl/index>` and the `overrides specification
<https://github.com/scinumtools/snt3/blob/main/docs/dipl/syntax/overrides.md>`_.
