.. _dip-web:

WebAssembly and JavaScript
==========================

``loadDIPL`` parses text and projects and exposes the inspection model.
Optional native function collections are disabled by default. Select the
materials collection with ``await loadDIPL({functions: ["materials"]})``.
The selection applies to parsing and validation of text, projects, and bundles,
and is retained by ``withOverride()``. See :doc:`../basic-usage` for its functions.
The native ``hdf5`` collection is unavailable in this HDF5-free browser runtime.

Basic examples
--------------

After building the web module, parse text and inspect a value:

.. code-block:: javascript

   import { loadDIPL } from "./bindings/web/index.mjs";

   const dipl = await loadDIPL();
   const model = dipl.parse("distance float = 24 m");
   console.log(model.describe("distance").valueText);  // 24
   model.dispose();

Evaluate a replacement input without changing the original model:

.. code-block:: javascript

   import { loadDIPL } from "./bindings/web/index.mjs";

   const dipl = await loadDIPL();
   const model = dipl.parse("steps int = 100");
   const candidate = model.withOverride("steps = 200");
   console.log(candidate.describe("steps").valueText);  // 200
   candidate.dispose();
   model.dispose();

Common workflows
----------------

.. list-table::
   :header-rows: 1

   * - Task
     - Call chain
     - Result
   * - Change one source assignment
     - ``editSession``; ``valueEditTargets``; ``previewValue``; ``saveValue``; ``exportBundle``
     - Edited text in a private virtual filesystem
   * - Initialize DIPL
     - ``await loadDIPL()``
     - Runtime object
   * - Parse text
     - ``dipl.parse(source)``
     - ``DIPLModel``
   * - Parse project input
     - ``dipl.parseProject(project)``; ``dipl.parseBundle(bundle)``
     - ``DIPLModel``
   * - Discover paths
     - ``model.paths()``
     - ``string[]``
   * - Describe values
     - ``model.describe(path)``; ``model.describeMany(paths)``
     - ``Description``; ``Description[]``
   * - Inspect schemas
     - ``model.schemas()``
     - ``SchemaHierarchy``
   * - Reevaluate an override
     - ``model.withOverride(body)``
     - New ``DIPLModel``
   * - Validate without evaluating
     - ``dipl.validate``, ``validateProject``, or ``validateBundle``
     - ``Validation`` with optional ``diagnostic``
   * - Release a model
     - ``model.dispose()``
     - No result

.. code-block:: javascript

   import { loadDIPL } from "./bindings/web/index.mjs";

   const dipl = await loadDIPL();                       // runtime object
   const source = `
   distance float = 24 m
   duration float = 8 s
   speed float = ({?distance} / {?duration}) m/s`;

   const model = dipl.parse(source);                    // DIPLModel
   console.log(model.paths());                          // string[]
   console.log(model.describeMany(["distance", "speed"]));

   const candidate = model.withOverride("distance = 32 m");
   console.log(candidate.describe("speed").valueText);  // string | null

   const validation = dipl.validate(source, "missing = 1");
   if (!validation.valid && validation.diagnostic) {
     console.error(validation.diagnostic.message,
                   validation.diagnostic.details,
                   validation.diagnostic.suggestion);
   }

   candidate.dispose();
   model.dispose();

``withOverride`` creates a separate evaluated model and does not mutate the
original. Dispose every model; validation results contain plain records and
need no cleanup.

See the :doc:`WebAssembly guide <../../../integrations/web>` for project
bundles, overrides, and schema inspection, and :doc:`DIP inspection
<../inspection>` for the related native API.

**DIPL developer tools.** The web binding provides ``validate()``,
``validateProject()``, and ``validateBundle()`` with structured diagnostics.
It does not expose the formatter or linter. Use the CLI or C++ tools for
formatting and linting; see the :doc:`DIPL developer tools
<../../../integrations/devtools>` page.

Assignment editing
~~~~~~~~~~~~~~~~~~

``dipl.editSession(sourceOrBundle, options?)`` creates an ``EditSession``
using a private copy in the WebAssembly filesystem. It calls the native
source editor; :ref:`assignment validation and selection <dip-value-editing>`
retain their C++ semantics. Source text uses the document name
``parameters.dip``. A project bundle preserves its project-relative paths.

.. code-block:: javascript

   const session = dipl.editSession("steps int = 100\n");
   try {
     const [target] = session.valueEditTargets("steps");
     const candidate = session.previewValue(target.id, "200");
     console.log(candidate.candidateValid); // Output: true
     if (candidate.candidateValid) session.saveValue(target.id, "200");
     console.log(session.documentText("parameters.dip"));
     // Output: steps int = 200
   } finally {
     session.dispose();
   }

``saveValue`` validates and writes the private virtual copy. Use
``documentText`` or ``exportBundle`` to obtain updated text for the host
application to persist. The input bundle remains unchanged. Exported project
bundles can be passed to ``parseBundle``; a standalone source export contains
its single source document. ``dispose`` frees the native session and its
private files; plain result records need no cleanup.

Target IDs are opaque decimal strings so all 64 bits survive JavaScript
conversion. Requery targets after each save. The default policy is
``ValueEditPolicy.LiteralOnly``; import ``ValueEditPolicy`` and pass
``ValueEditPolicy.ReplaceExpression`` to explicitly replace expressions.
Invalid candidates return ``candidateValid: false`` with diagnostics;
failed saves throw ``Error``. Byte ranges count UTF-8 bytes, not JavaScript
UTF-16 string positions.

Current limitations and differences
-----------------------------------

Compared with the canonical C++ implementation:

- Inputs are text or supplied project bundles. The binding does not open
  arbitrary host files or load/save DIPH5 archives.
- Results are bounded JavaScript descriptions rather than native Environment
  and Cursor objects. ``withOverride()`` creates a separate model; it does not
  write source files. Release each model with ``dispose()``.
- Native adapters, parameter exports, reports, snapshot comparison, setup,
  archived-source editing, and experiment recording are not exposed. Live
  ``EditSession`` covers assignment edits and document reads in a virtual copy,
  without general document saves or project restructuring. Source identities
  expose name/path rather than native fingerprints. Assignment previews have
  no accepted override targets, so that field is omitted. Editing sessions use
  the native editor's function configuration, independently of ``loadDIPL``'s
  optional ``functions`` setting.
- ``validate()``, ``validateProject()``, and ``validateBundle()`` are available.
  The formatter and linter are not; use the CLI or C++ tooling API.

Binding reference
-----------------

This is a lookup index, not a sequence to read from top to bottom. Use
`Common workflows` above to choose a task, then find the exact JavaScript name
below. Methods are shown with parentheses; properties and option fields are
shown without them. The TypeScript declarations are the complete source for
input and result shapes.

Load and evaluate
~~~~~~~~~~~~~~~~~

- ``loadDIPL(options?)``.
- ``dipl.parse(source)``, ``dipl.parseProject(project)``, and
  ``dipl.parseBundle(bundle)``.
- ``dipl.validate(source, overrideBody?)``, ``dipl.validateProject(project,
  overrideBody?)``, and ``dipl.validateBundle(bundle, overrideBody?)``.

Model inspection and previews
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

- ``model.paths()``.
- ``model.describe(path, maxValueElements=16)`` and
  ``model.describeMany(paths, maxValueElements=16)``.
- ``model.schemas()`` and ``model.withOverride(body)``.
- ``model.dispose()`` after the model is no longer needed.

Input and result types
~~~~~~~~~~~~~~~~~~~~~~

- ``ProjectInput`` fields ``units``, ``schemas``, ``code``, and ``overrides``;
  each entry is ``{name, text}``.
- ``ProjectBundle`` with ``format``, ``entry``, and ``{path, text}`` files.
- ``Description``, ``Metadata``, ``SchemaHierarchy``, ``Validation``,
  ``Diagnostic``, and ``SourceLocation``.

Assignment editor
~~~~~~~~~~~~~~~~~

- ``dipl.editSession(sourceOrBundle, {allowUnsetSetupValues: false}?) -> EditSession``.
- ``session.containsDocument(path) -> boolean`` and ``documentText(path) -> string``.
- ``session.valueEditTargets(path) -> ValueEditTarget[]``.
- ``session.previewValue(id, value, policy=ValueEditPolicy.LiteralOnly) -> EditPreviewResult``.
- ``session.saveValue(id, value, policy=ValueEditPolicy.LiteralOnly) -> void``.
- ``session.exportBundle() -> ProjectBundle`` and ``session.dispose()``.
- ``ValueEditPolicy.LiteralOnly`` and ``ValueEditPolicy.ReplaceExpression``.
- ``ValueEditTarget`` fields ``id`` (decimal string), ``path``, ``document``,
  ``range`` (``begin``, ``end``), ``valueText``, ``literal``,
  ``unavailableReason``, ``editable``, and ``location``. Location fields are
  ``role``, ``source`` (``name``, ``path``), ``line``, ``logicalSourceName``,
  ``logicalLine``, ``modificationIndex``, ``embeddedRegistration``, and
  ``sourceTextAvailable``.
- ``EditPreviewResult`` fields ``baselineValid``, ``candidateValid``,
  ``baselineDiagnostics``, ``candidateDiagnostics``, and ``comparison``.
  Comparison fields are ``added``, ``removed``, ``changed``, and ``differences``;
  each difference has ``path``, ``category``, ``kind``, ``fields``, ``before``,
  ``after``, ``changedElements``, and ``exampleIndices``.
- ``EditDiagnostic`` extends ``Diagnostic`` with ``severity`` (0=info,
  1=warning, 2=error) and optional ``origin``. Role codes are 0=source,
  1=declaration, 2=modification, 3=override, 4=definition, 5=registration;
  difference kind codes are 0=added, 1=removed, 2=changed.
- ``EditSessionOptions`` exposes ``allowUnsetSetupValues``.
