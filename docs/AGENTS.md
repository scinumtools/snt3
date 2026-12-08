# Documentation instructions

This file applies to `docs/` and all of its subdirectories.

## Preserve site navigation

- `docs/source/index.rst` is the site map. The **Interfaces and Integrations**
  toctree contains only the CLI, SNT Hub, REST, MCP, and Docker guides.
- Keep language-binding and module-specific command-line documentation under
  the corresponding module's `interfaces/` directory, and link those pages
  directly from the module index. Do not create an `interfaces/index` landing
  page.
- Keep CMake, the Parameter Viewer, and the DIPL developer-tools reference
  under the DIP module.
- Keep the multi-module binding guides as orphan compatibility references,
  linked from the module interface pages but not listed in the top-level
  toctree.
- Do not add language-binding guides back to the top-level integration
  toctree, and do not create a new integration landing page unless explicitly
  requested.
- Keep MAT before DIP in module navigation, architecture diagrams, API
  reference toctrees, and examples.
- Do not move guides, rename captions, or merge sections as incidental cleanup.

## Follow the module-page pattern

- Matrix-backed module documentation follows the PUQ, MAT, DIP, API, EXS, and
  VAL pattern. After the title and an unheaded overview lead, keep exactly
  these top-level sections in order: `See it in action`, `Start here`,
  `Most common workflows`, `Feature matrix`, `Limits and compatibility`, and
  `Explore the module`. Do not add an `Overview`, `Interfaces`, `References`,
  or other top-level landing-page section.
- Keep detailed material in subpages under the module directory. Each subpage
  should have one page-level title.
- Use a hidden toctree in the module index:

  ```rst
  .. toctree::
     :maxdepth: 1
     :hidden:

     first-page
     second-page
  ```

- Do not turn the module index into a second manual. Use only the standardized
  landing-page sections below; keep detailed material in subpages. The Sphinx
  RTD sidebar promotes page-level headings into navigation, so avoid unrelated
  extra sections.
- Place the hidden toctrees immediately after `Start here`. Keep the normal
  module-subpage toctree first and, for PUQ, MAT, and DIP, the hidden interface
  toctree second. List the Python, C ABI, Rust, WebAssembly, and command-line
  pages directly in the latter. API, EXS, and VAL have only the normal subpage
  toctree. The feature matrix links those pages, so do not add an `Interfaces`
  heading to PUQ, MAT, DIP, API, EXS, or VAL.
- Preserve each module's current title and section adornments. PUQ, MAT, DIP,
  API, and EXS use `---` under the page title and `~~~` under every top-level
  section; VAL uses `===` and `---`. Never mix section markers within a page or
  normalize one module's style to another during an unrelated edit.
- PUQ, MAT, DIP, API, EXS, and VAL landing pages present their native C++
  features first and then a `Feature matrix` section. Its columns link to the
  language bindings and application interfaces that directly support each
  module; do not force modules with smaller public surfaces to share PUQ's
  column set.
- `Start here` routes newcomers to the model, the first native example, and
  the relevant language or application interfaces. Keep this list to those
  three entry links; the feature matrix remains the complete support overview.
  `Explore the module` groups the remaining detailed topics by task area. Do
  not add a separate `Interfaces` heading.
- Consolidate overlapping pages within a module, not by renaming every module
  to a shared page-name set. Keep module-specific canonical pages such as PUQ
  `quantities`, MAT `model` and `usage`, and EXS `concepts`; move unique
  material into those pages and update cross-references and feature-matrix
  `doc` targets instead of leaving duplicate topic pages.

The MAT module uses these subpages: `model` (Concepts and model, including
formula syntax, normalization, matter derivation, and typed records), `usage`
(Getting started), `workflows`, and `limits`, plus the direct interface pages.
Keep cross-references pointing to the relevant subpage when content moves.

Every supported DIP binding page must describe DIPL developer-tool support:
Python, C ABI, Rust, WebAssembly/JavaScript, and the CLI. State clearly which
operations the binding exposes and direct unsupported operations to the CLI or
C++ tools.

## Module page precedence

Every matrix-backed module landing page follows the same ordered structure.
The landing page is a guided overview; detailed material stays on page-level
links under the module directory.

1. Page title and overview lead — no `Overview` heading. State what the module
   adds and whether the native C++ implementation is canonical in one short
   purpose-and-scope paragraph. Do not front-load internal architecture or a
   long feature inventory.
2. `See it in action` — the smallest complete native example with its printed
   or returned result as an inline `// Output:` or `# Output:` comment, plus a
   link to the build recipe in `Getting started`.
3. `Start here` — route newcomers to `Concepts and model`, `Getting started`,
   and the relevant language or application interfaces.
4. `Most common workflows` — a short bullet list. Make each task title the link
   to the canonical `workflows` page or detailed topic that explains it; do not
   append a repeated `Workflows` link after every item or reproduce the complete
   examples.
5. `Feature matrix` — a generated comparison of implementation workflows and
   language/application interface support. The stable feature IDs in its first
   column link to descriptions and examples below the table, and the interface
   columns link to their binding or integration page. Do not add a separate
   `Interfaces` heading or an interface landing page.
6. `Limits and compatibility` — a short summary of the physical, semantic,
   persistence, platform, or interface boundary and a link to the limits page.
7. `Explore the module` — grouped links to the remaining detailed topics and
   reference material. Use short bold task-group labels when the list needs
   more than one group, and keep a final `Reference` group when applicable.
   Do not repeat the entire getting-started or workflow examples here.

- Keep this order consistent across PUQ, MAT, DIP, API, EXS, and VAL. A module
  may adapt the content of `Start here` and `Explore the module`, but it must
  keep `Most common workflows` immediately before `Feature matrix`.
- `docs/tests/test_module_structure.py` checks the exact top-level section
  order and hidden-toctree shape. Change those expectations only when the
  shared landing-page pattern itself changes intentionally.
- Workflow pages and generated feature-matrix examples keep the expected result
  in the same code block as an `// Output:` or `# Output:` comment. Do not add a
  separate output-only block after each example.
- When one feature has useful parallel examples for several languages or
  application interfaces, keep them together in one tab group instead of
  splitting the workflow across language pages. The generated feature detail
  shows C++ first when it is available and then follows the matrix column
  order. Interface pages still explain setup, limitations, and the complete
  call surface for their own interface.
- PUQ uses `quantities` for Concepts and model, including PUEL calculation and
  conversion, plus `getting-started`, `workflows`, and `limits`.
- MAT uses `model` for Concepts and model, including formula syntax,
  normalization, matter semantics, and typed records, plus `usage`,
  `workflows`, and `limits`.
- DIP uses `concepts`, `getting-started`, `workflows`, `basic-usage` for the
  detailed parsing and environment topic, its project/inspection/persistence/
  generation/adapter/report/tooling pages, and `limits`.
- API uses `concepts`, `getting-started`, `workflows`, the PUQ/MAT/DIP command
  pages as detailed topics, and `limits`. Its feature matrix links directly to
  the Python application API, command line, REST, MCP, and CMake guides; do not
  duplicate those guides as API-module subpages or add an `Interfaces` section.
- EXS uses `concepts`, `getting-started`, `workflows`, `operators-and-order`,
  `custom-operations`, `settings`, and `limits`.
- VAL uses `concepts`, `getting-started`, `workflows`, and `limits`.
- A new detailed topic is linked from `Explore the module`, added to the hidden
  toctree, and given a feature-matrix row when it is a user-facing capability.
  Add a new interface to the hidden interface toctree and to the feature matrix
  catalog when it supports the module.

## Feature matrices

- The PUQ, MAT, DIP, API, EXS, and VAL landing pages place `Most common
  workflows` immediately before `Feature matrix`, then summarize limits and
  link to the remaining topics. The workflow list gives users a task-oriented
  entry point, and the matrix gives a quick implementation-level comparison
  without duplicating DIPL or PUEL language syntax.
- The table is generated at build time by the `feature-matrix` directive from
  the module-specific catalogs under `docs/source/_data/feature_matrix/`.
  Keep one `<module>.json` file per matrix-backed module. Do not reintroduce a
  monolithic catalog and do not hand-maintain a rendered copy in the RST pages.
- Keep each row focused on an end-to-end workflow and the value it adds, not on
  a symbol inventory. Use a stable module-prefixed ID such as `DIP-13`, link
  that ID to the description and minimal example under the table, and link the
  description to the canonical Sphinx page that explains the feature. Show the
  result as an `// Output:` or `# Output:` comment in that same example block.
  Cover every user-facing capability that has its own detailed-topic page,
  including DIP scientific file patterns and traceability.
- A feature may use one `example` object or an `examples` array. Use `examples`
  when the same workflow has parallel snippets for several interfaces; each
  entry names its matrix `interface`, a Pygments `language`, and `code`. The
  generated detail renders those entries in a `code-tabs` group with C++ as the
  default when present. Keep one snippet per interface and do not duplicate a
  snippet that adds no interface-specific detail.
- When an example reaches the workflow through another module or transport,
  add a short per-example `note` explaining that route. For example, an EXS
  graph example exposed through DIP must say that DIP records the EXS graph and
  the Python or Viewer API only consumes it. A reader must not infer that two
  tabs expose equivalent standalone APIs.
- Parallel implementations of one feature must perform the same operation on
  comparable input and report the same result. Do not replace evaluation with
  conversion, one MAT type with another, a project with an inline source, or a
  changed value with an unchanged one merely to fit an interface. When an
  interface cannot expose the exact operation, show its closest real equivalent
  and add a short per-example `note` immediately below the tab label explaining
  the difference. The note is rendered under the tab title and above the code.
- Within one feature, keep input alternatives comparable across interfaces. If
  text-capable APIs evaluate an inline source, do not make one tab use a
  DIPfile merely for variety. Reserve `note` for interfaces that are genuinely
  file-only or otherwise cannot accept the common input form, and state that
  limitation in the note.
- Never present a bare `DIPfile` or other input filename as if it were
  self-contained. Text-capable APIs must use `add_string()`, an inline command
  input, or an equivalent text API in every tab. When an API only accepts a
  path, the example's note must identify that path and the source or project it
  contains.
- Every feature marked `yes` or `partial` for an interface must include one
  example for that interface. The example must use the documented command,
  binding call, route, tool, helper, or GUI path and show its result in the
  same block. Add the missing example when support is implemented; otherwise
  correct the support status instead of inventing an interface. The docs tests
  enforce this catalog invariant.
- Interface columns are module-specific. PUQ, MAT, and DIP cover the full set
  of language bindings (C++, Python, C ABI, Rust, WebAssembly/JavaScript) and
  application interfaces (CLI, GUI Viewer, REST, MCP, CMake). API covers C++,
  Python, CLI, REST, MCP, and CMake because the viewer and native bindings use
  the underlying modules rather than the command facade. EXS covers C++ plus
  the Python, CLI, GUI Viewer, and CMake surfaces that expose or deliberately
  omit the solver. VAL covers C++, Python, CLI, and CMake. Link every
  application-interface heading to its integration guide.
- Support values are `yes`, `partial`, or `no`. Use `partial` only when the
  linked binding or integration page's `Current limitations and differences`
  section explains the restriction. Keep module-specific rows instead of
  forcing every module to share the same matrix.
- A module may define `boundary_labels` and `boundary_note` for interfaces
  that carry its values without exposing a standalone API. These labels replace
  the `no` dash in those cells; use them only when the transport representation
  itself is useful to users, as with VAL's native Python types and text/string
  crossing the CLI and CMake boundaries.
- When a feature or interface support changes, update the shared catalog in the
  same change. The generated matrix and its links are checked by the docs tests
  and the warning-as-error Sphinx build.

### Reduced modules

CORE is not feature-matrix-backed and keeps its reduced ordering:

- CORE has `Overview` (the module index), `Concepts and model`, `Getting
  started`, `Workflows`, and `Limits and compatibility`. It does not expose
  public binding interfaces, so do not invent an `Interfaces` section for it.
- CORE ends with `Limits and compatibility`. Keep API-reference or example
  links inline in the relevant topic pages instead of creating a `References`
  landing section.
- VAL and EXS are not reduced modules for matrix purposes: they use the guided
  landing-page order and retain a feature matrix whose columns are limited to
  their actual public surfaces. EXS keeps the detailed solver path and
  composition-graph invariants in `concepts`; `workflows` holds the practical
  evaluation and inspection tasks.

## Language specifications: scope and precedence

- Keep `docs/dipl/` and `docs/puel/` specifications focused on language syntax,
  grammar, semantics, and conformance. Use implementation-neutral language
  examples to illustrate those rules.
- Document concrete implementation APIs, C++/Python/Rust/C binding examples,
  build flags, library dependencies, available function collections, and
  implementation-specific limits under `docs/source/` in Sphinx.
- Update the relevant specification and grammar when language rules change.
  Adding a particular function collection or implementation capability alone
  does not require adding it to a language specification. Keep implementation
  limitations distinct from normative language requirements.

## Function collections: documentation precedence

- Document DIPL function collections together under one `Function Collections`
  section in `docs/source/modules/dip/basic-usage.rst`.
- Present shared loading rules first, including explicit selection, build
  availability, repeated loads, and registration errors. Maintain one catalog
  listing every collection's name, purpose, and availability.
- Place collection-specific details in peer subsections beneath that shared
  section. All collections, including `materials`, `hdf5`, and future additions,
  must use the same heading level.
- Add each new collection to that shared catalog in the same change. Keep its
  naming, availability, signatures, and behavior consistent across Sphinx
  documentation. The language specification describes general function-call
  rules and host-provided availability, without cataloging concrete collections.
- Binding guides describe language-specific loading and link to the shared
  collection documentation for canonical behavior and collection details.

## Interface pages: precedence and shape

Use this precedence for every binding page:

1. Canonical behavior, physics, semantics, defaults, and validation rules
   belong to the C++ module pages. Binding pages link to that explanation
   rather than repeating it.
2. Open with binding-specific setup, then short `Basic examples` and a
   `Common workflows` task table. Show installation/import/link prerequisites
   and enough task -> call -> result detail that a user can start working.
3. The purpose of a call does not need to be explained again when it is
   identical to C++. The binding name, signature, result, and any behavior
   difference do need to be explicit so users can map their task to the call.
4. Cover binding-specific ownership, lifetime, cleanup, errors, and
   intentionally unsupported operations before the exhaustive reference.
5. Link to the canonical pages and generated API reference before the final
   lookup section.
6. Put the complete symbol or command inventory at the very bottom, after
   `Current limitations and differences`. Call it `Binding reference` for
   language APIs and `Command reference` for CLI pages. Never lead a page with
   an exhaustive inventory, `Call map`, or `Command map`.
7. Introduce the final reference explicitly as a lookup index, not a sequence
   to read from top to bottom. Explain its notation where needed (arguments,
   properties, return types, optional values) and direct users back to
   `Common workflows` to choose a task before looking up names.
8. Group the final reference by task area with short descriptive headings.
   Keep every public name; the reference may be large, but it must be
   scannable and it must not replace practical examples or workflows.

- Every binding page must present the complete public operation surface that
  users can call. Keep that inventory in the final reference, organized by
  task area with exact class, method, function, command, or option names.
- Prefer task -> call -> result presentation. Include return types wherever
  they are not obvious, rather than only listing method names.
- Every binding page must include a `Common workflows` section. Show how calls
  chain into realistic tasks, annotate important return types, and state the
  binding-specific failure, lifetime, ownership, or cleanup behavior.
- Do not replace the call inventory with a single introductory example.
- State which related operations are intentionally unsupported and where users
  should go instead, especially for DIPL developer tools.
- Before accepting an interface page, check that a user can answer: which calls
  exist here, what do they return, how do they compose, and what must be closed,
  freed, or kept alive? If any answer is missing, the page is incomplete.

## Python API pages

- `automodule` documents names included in a module's `__all__`. Do not also
  add `autoclass` directives for those same names; that creates duplicate
  object descriptions and Sphinx warnings.
- Use explicit `autoclass` or `autofunction` directives only for objects that
  `automodule` does not already cover.

## Validate documentation changes

- Run `python -m unittest discover -s docs/tests -v`; it checks the module
  section order and required interface-page sections.
- For a full build that regenerates Doxygen XML, run `make -C docs html`.
- For a faster RST-only check after the API XML already exists, run from the
  repository root:

  ```bash
  PYTHONPATH="$PWD/build/python" .venv/bin/python -m sphinx \
      -b html -W --keep-going docs/source /tmp/snt3-docs
  ```

- After navigation changes, inspect the generated sidebar HTML and confirm that
  integration guides and module subpages appear at the intended level.
- Do not commit or create branches unless the user explicitly requests it.
