Scientific file patterns
========================

A data pattern describes a scientific file's groups, datasets or variables,
datatypes, exact shapes, attributes, and optional primitive values in DIPL.
NetCDF-4 patterns also describe named dimensions and variable dimension links.
The result is a readable starting point for documenting and editing a file's
expected structure.

The initial readers are ``hdf5`` and ``netcdf4`` (alias ``netcdf``). Both use the
existing HDF5 C library. No NetCDF library, HDF5 high-level library, or Python
file reader is required. Classic NetCDF is outside this initial scope.

.. _dip-patterns-command-line:

Command line
------------

.. code-block:: console

   snt dip pattern formats
   snt dip pattern extract results.h5 --output results.dip
   snt dip pattern extract observations.nc --format netcdf --output observations.dip
   snt dip pattern extract results.h5 --include-values

``auto`` is the default reader selection. It inspects the HDF5 signature,
NetCDF-4 identification attributes, and older dimension-scale markers. CF
conventions combined with dimension scales also identify older NetCDF files.
``--format netcdf4`` selects the logical NetCDF reader and requires the same
identification evidence; it does not reinterpret arbitrary HDF5 files as NetCDF.
``--output`` writes
a new UTF-8 file and refuses to replace an existing destination. Omit it to
write DIPL to stdout.

Dataset values are omitted by default. Attributes and their scalar and compound values are included.
``--no-attributes`` omits attributes entirely; ``--no-attribute-values`` retains
their types and shapes. ``--no-dimensions`` omits NetCDF dimension definitions
and links. ``--unlimited-dimensions`` includes growable-dimension flags.

``--max-values``, ``--max-attribute-values``, ``--max-objects``, ``--max-depth``,
and ``--max-bytes`` constrain extraction. Exceeding a limit raises an error
rather than publishing a truncated pattern. Variable-length strings and
attributes require HDF5-managed allocations before their lengths can be
checked; the byte limit is not a process-wide memory limit. Numeric
variable-length payloads remain metadata-only.

.. _dip-patterns-profile:

Pattern profile
---------------

.. _dip-patterns-representation:

Representation mapping
~~~~~~~~~~~~~~~~~~~~~~

.. list-table:: HDF5 and NetCDF-4 features in DIPL patterns
   :header-rows: 1
   :widths: 28 42 30

   * - File feature
     - DIPL representation
     - Meaning
   * - File format and extraction settings
     - ``__data_pattern`` with typed scalar fields
     - Versioned profile header; source path is descriptive ``?url`` metadata.
   * - HDF5/NetCDF group
     - Named group, using its full dotted path
     - Logical hierarchy, including empty groups.
   * - Primitive dataset / NetCDF variable
     - ``signal float32[3,2] = none``
     - Datatype and exact dataspace extents; absent payload is unconstrained.
   * - Scalar dataset
     - ``signal float32 = none``
     - No array extents.
   * - Group/dataset attributes
     - Typed fields inside the owner's ``__attrs`` group
     - Primitive values are included by default; no units or scaling conversion.
   * - NetCDF named dimension
     - ``__dims.time uint64 = 3``
     - Dimension identity and length; optional nested ``unlimited bool``.
   * - Variable's dimension association
     - ``__dims.0 link = {?__dims.time}``
     - Axis number links to the shared dimension definition.
   * - Coordinate variable
     - Ordinary typed dataset plus its dimension link
     - Retains coordinate datatype, metadata and optionally values.
   * - Dimension-only HDF5 scale in NetCDF
     - Dimension definition only
     - Hidden backend scale dataset is omitted.
   * - Compound dataset/attribute (profiles 2 and 3)
     - ``__kind = "compound"``, ``__members : snt_record_1``, ``__shape``
     - Reusable schema describes one record; shape describes the dataspace.
       Profile 3 adds a ``__values`` list for inline record payloads.
   * - Fixed-array datatype (profiles 2 and 3)
     - ``__kind = "array"``, ``__element``, ``__array_shape``
     - Element type and fixed inner extents, independent of dataspace shape.
       Profile 3 can store primitive or nested fixed-array payloads inline.
   * - Variable-length array datatype (profiles 2 and 3)
     - ``__kind = "vlen"`` and ``__element``
     - Element type only; individual lengths and payloads are unconstrained.
   * - Committed/named datatype
     - Used type expanded into the dataset/attribute description
     - Declaration identity, storage offsets and padding are omitted.
   * - NetCDF backend attributes
     - Omitted, e.g. ``DIMENSION_LIST`` and ``_NCProperties``
     - Logical dimensions replace HDF5 bookkeeping.
   * - Names outside DIPL component syntax
     - ``__enc_`` followed by uppercase UTF-8 hexadecimal bytes
     - Reversible encoding; also used for native names beginning with ``__``.

Entries such as ``__kind = "compound"`` abbreviate typed declarations:
the actual field is ``__kind str = "compound"``. These conventions describe
the pattern profile; profile 3 additionally maps supported dataset payloads into
dense DIPL list collections.

.. _dip-patterns-primitive-layout:

Primitive layout
~~~~~~~~~~~~~~~~

SNT preserves H5Jive's version-1 DIPL data-pattern layout: the typed
``__data_pattern`` header records format and extraction switches. Groups and
datasets use complete dotted paths; their ``__attrs``, ``__dims``, and flags
remain nested. For example, a variable can appear as:

.. code-block:: dipl

   observations.temperature float32[3] = none
     __attrs
       units str = "K"
     __dims
       0 link = {?__dims.time}

An omitted payload uses ``= none`` while retaining its datatype and exact
extents, including zero extents. Names that cannot be DIPL path components are
reversibly encoded as ``__enc_`` plus uppercase UTF-8 hexadecimal bytes. Native
names beginning with ``__`` are also encoded to avoid profile-name collisions.

NetCDF dimension-only scale datasets become ``__dims`` entries; coordinate
variables remain ordinary typed datasets with dimension links. HDF5's NetCDF
bookkeeping attributes are excluded. Ordinary metadata, including ``units``,
``_FillValue``, and ``scale_factor``, is retained without applying scaling or
units conversion.

Empty NetCDF text attributes stored with an HDF5 null dataspace become empty
scalar strings; empty numeric attributes retain their primitive type with a
zero-length shape. Unused NetCDF named-type declarations are not variables and
are omitted from the logical inventory. Used types are inspected on each
dataset and attribute, including committed HDF5 types.

The initial profile covers signed/unsigned 8-, 16-, 32-, and 64-bit integers,
IEEE float32/float64, HDF5 boolean enums, and UTF-8 strings. General enums,
references used as payloads, null dataspaces, soft/external links, and hard-link aliases
produce explicit errors. NetCDF variables must have resolvable named-dimension
mappings when dimensions are requested; anonymous dimensions are not invented.

.. _dip-patterns-compound-records:

Compound records and array types
--------------------------------

Patterns containing compound records, variable-length arrays, or HDF5 fixed-array
datatypes use profile version 2 for metadata-only extraction or profile version 3
when payloads are stored inline. Primitive-only patterns keep the established
version-1 representation, and all profiles remain readable. Record layouts use
ordinary DIPL schemas, reused wherever the same layout occurs:

.. code-block:: dipl

   $schema snt_record_1
     gain int16 = none
     size int16 = none

   __data_pattern
     schema_version uint64 = 2
     complex_values str = "metadata-only"
     # The other standard header fields follow here.

   binning_table
     __kind str = "compound"
     __members : snt_record_1
     __shape uint64[2] = [5, 18]

This describes a 5 by 18 array of records without creating 90 record instances.
The schema describes one element; ``__shape`` describes its dataset or attribute
dataspace. Schemas in this profile contain type prototypes with ``none`` payloads;
schema applications describe record members and payload collections, and are
expanded once for type inspection rather than for every data element.

When compound or fixed-array values are present, profile version 3 stores them in
a dense ``__values`` list collection whose dimensions match ``__shape``. A scalar
dataspace uses a one-element list. List items use the same row-major coordinates
as arrays, and compound items repeat the members declared by the record schema:

.. code-block:: dipl

   __data_pattern
     schema_version uint64 = 3
     complex_values str = "payload"
     # The other standard header fields follow here.

   binning_table
     __kind str = "compound"
     __members : snt_record_1
     __shape uint64[2] = [5, 18]
     __values list[5,18]
     __values[0,0]
       gain int16 = 7
       size int16 = 12
     # Remaining coordinates follow in row-major order.

Primitive fixed-array payloads use a nested array literal, for example
``weights float32[2,3] = [[1, 2, 3], [4, 5, 6]]``. Arrays of records and nested
arrays use nested list collections. Every coordinate shall be present exactly
once, mirroring the dense list rules described in the DIPL node syntax.

Nested compound members are supported. A ``vlen`` descriptor has an
``__element`` type prototype; an ``array`` descriptor additionally has an
``__array_shape`` vector for its fixed element shape. Those extents are
independent of the enclosing dataset's ``__shape``. For example:

.. code-block:: dipl

   small_pixel_radiance
     __kind str = "vlen"
     __element float32 = none
     __shape uint64[3] = [1, 3736, 448]

The checker compares compound member names and types recursively, fixed-array
extents, variable-length element types, and inline profile-3 payloads. Byte
order, member order, padding, offsets, and committed-type identity are excluded
from this logical comparison.
Dimension links and enabled attributes are checked as usual. Descriptor matching
controls use a nested ``__flags`` group because the descriptor itself is a group.

Version 2 explicitly declares ``complex_values str = "metadata-only"``.
Compound/array payloads are omitted and unconstrained. Version 3 declares
``complex_values str = "payload"`` and requires the inline values described
above. ``--no-attribute-values`` keeps complex attributes at the version-2
metadata-only representation. ``--include-values`` extracts compound and
fixed-array datasets. Numeric variable-length datatypes, including variable-length
members inside a compound, raise an error for datasets because per-element
lengths are not represented in profile 3; omit ``--include-values`` to inspect
their types only. Variable-length attributes remain metadata-only because
attributes are included automatically by default.
Inspection without payloads does not read or allocate dataset values.

.. _dip-patterns-validation:

Validation against a pattern
----------------------------

.. code-block:: console

   snt dip pattern check results.h5 --pattern results.dip
   snt dip pattern check observations.nc --pattern observations.dip --json

The checker uses the pattern's format and extraction switches. It compares
exact types, shapes, enabled attributes and dimensions, and values explicitly
stored in the pattern. A ``none`` payload leaves its value unconstrained.
Provenance is excluded. Floating values compare exactly, treating NaNs as equal
and preserving the distinction between positive and negative zero.

Exit status is ``0`` for a match, ``1`` for differences, and ``2`` for an invalid
pattern, unsupported input, or read failure. ``--json`` returns ``matches``,
``truncated``, and a ``differences`` array containing paths, categories, and
messages. ``--max-differences N`` limits reporting; truncation never counts as a
match. Resource-limit options can tighten the saved pattern's read limits.

Matching follows H5Jive's version-1 controls:

* ``!tags ["optional"]`` permits a missing dataset or attribute.
* ``required`` is explicit default presence; combining it with ``optional`` is invalid.
* ``!tags ["ignore-value"]`` skips payload comparison while retaining type and shape checks.
* ``ignore-attributes`` and ``ignore-dimensions`` skip the corresponding category on a group or dataset.
* A group's ``__flags`` may contain ``optional``, ``required``, ``allow-extra``,
  ``ignore-attributes``, and ``ignore-dimensions`` as boolean scalars.

``allow-extra`` permits extra child groups/datasets only. Extra attributes and
dimensions are checked independently. Flags on inapplicable node types or
disabled categories are rejected.
``__dims`` declarations and dimension links are rejected when dimensions are
disabled in the header or the pattern format is not ``netcdf4``.
Parsing uses the native DIPL lexer and
literal nodes; application expressions, imports, and evaluation directives are
outside the pattern profile.

.. _dip-patterns-native-extensions:

C++ and reader extensions
-------------------------

.. code-block:: cpp

   #include <snt/dip/pattern/pattern.h>

   snt::dip::pattern::Extractor command(input_path);
   command.argument_format("auto");
   snt::dip::pattern::Options options;
   options.include_dataset_values = true;
   command.argument_options(options);
   const auto pattern = command.execute();
   const auto source = pattern.to_dipl();

   snt::dip::pattern::Checker check(input_path, pattern_path);
   const auto report = check.execute();
   if (!report.matches()) {
       // report.differences contains typed diagnostics.
   }

Constructors and argument methods only configure the command. ``execute()``
opens the input read-only, closes all HDF5 objects, and returns an owned model.
The original file remains unchanged. Results can outlive their extractor.

Public types live under ``include/snt/dip/pattern/`` and implementations under
``src/snt/dip/pattern/``. The format-neutral model and DIPL renderer belong to
``snt-dip``; the extractor and HDF5/NetCDF-4 readers belong to ``snt-dip-hdf5``.
The language core and browser build remain independent of HDF5.

Additional readers implement ``snt::dip::pattern::Reader`` and are added with
``argument_reader()`` on one extractor. Each reader reports its format,
recognizes its inputs, and returns the shared ``Pattern`` model. Registration
has no global mutable state. New readers need not change the DIPL grammar.

.. _dip-patterns-python:

Python
------

.. code-block:: python

   from scinumtools3.dip import pattern

   command = pattern.Extractor("observations.nc")
   command.argument_format("netcdf")
   options = pattern.Options()
   options.include_dataset_values = True
   command.argument_options(options)
   result = command.execute()
   print(result.to_dipl())
   print(result.root.dimensions)

   report = pattern.Checker("observations.nc", "observations.dip").execute()
   print(report.matches(), report.to_json())

Python exposes the same model, reader interface, options, and extractor.
``Field.layout`` is an optional ``Datatype`` with ``kind``, ``name``, ``members``,
``element``, and fixed-array ``shape``; the field's own ``shape`` remains its
dataspace shape. Primitive fields have no layout descriptor. ``Field.values``
holds scalar payloads, while ``Field.complex_values`` renders compound and
fixed-array payloads as nested dictionaries and lists.
Applications may subclass ``pattern.Reader`` for additional formats. The
built-in readers always use the native implementation.

.. _dip-patterns-c-rust:

C ABI and Rust
--------------

The C ABI is declared in ``<snt/c/pattern.h>``. Create an extractor with
``snt_dip_pattern_extractor_create``, configure its ``argument_*`` methods, and
call ``snt_dip_pattern_extractor_execute``. ``snt_dip_pattern_to_dipl`` borrows
UTF-8 text from the independent result. Free the result and extractor with
their respective ``*_free`` functions. Initialize options with
``snt_dip_pattern_options_default``.

.. code-block:: rust

   use scinumtools3::dip::pattern::{Extractor, Options};

   let mut command = Extractor::new("observations.nc")?;
   command.argument_format("netcdf")?;
   command.argument_options(Options {
       include_dataset_values: true,
       ..Options::default()
   })?;
   let result = command.execute()?;
   println!("{}", result.to_dipl());

   let report = scinumtools3::dip::pattern::Checker::new(
       "observations.nc", "observations.dip"
   )?.execute()?;
   println!("{}", report.to_json());

Rust owns and frees the same native command and result. It exposes the result's
format, source path, and DIPL text; typed model editing and custom-reader
registration are currently available through C++ and Python. Native file
extraction is not exposed through WebAssembly, REST, or MCP.

The C ABI mirrors ``Checker`` with ``snt_dip_pattern_checker_*`` functions and
an independently owned ``snt_dip_pattern_check_result``. A mismatch is a valid
result; operation errors use ``snt_dip_error``. Results expose JSON and indexed
typed differences. The model-only ``compare`` utility and
``Pattern::from_dipl`` are also available directly in C++ and Python.
