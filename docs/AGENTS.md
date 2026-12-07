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

- Module documentation follows the PUQ and DIP pattern: `index.rst` contains
  the module title, a short overview, bullet links to subpages, and a hidden
  subpage toctree.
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

- Do not place every major section in the module index. The Sphinx RTD sidebar
  promotes page-level headings into navigation, which makes the sidebar list
  section headings instead of subpage titles.
- Place the normal module-subpage toctree before the `Interfaces` heading and
  the interface toctree after it. List the Python, C ABI, Rust, WebAssembly,
  and command-line pages directly in that toctree. Otherwise Sphinx groups
  every module subpage under the `Interfaces` heading in the sidebar.
- Use one underline style for the page title and a distinct deeper style for
  sections. Never reuse the page-title underline marker for sibling sections.
- PUQ, DIP, and MAT landing pages must present their native C++ features first
  and then an `Interfaces` section with the same ordered list of direct links:
  Python, C ABI, Rust, WebAssembly and JavaScript, and Command line.

The MAT module uses these subpages: `model` (Concepts and model), `usage`
(Getting started), `workflows`, `matter`, and `limits`, plus the direct
interface pages. Keep cross-references pointing to the relevant subpage when
content moves.

Every supported DIP binding page must describe DIPL developer-tool support:
Python, C ABI, Rust, WebAssembly/JavaScript, and the CLI. State clearly which
operations the binding exposes and direct unsupported operations to the CLI or
C++ tools.

## Module page precedence

Every module landing page follows the same ordered structure. The landing page
is the overview; the remaining items are page-level links under the module
directory, not headings that turn the module index into a second manual.

1. `Overview` — purpose, scope, dependencies, the canonical C++ model, one
   minimal example, and links to the pages below.
2. `Concepts and model` — terminology, native object model, invariants,
   defaults, and validation rules. This is the canonical C++ explanation, not a
   binding guide.
3. `Getting started` — the shortest complete native example and its build or
   linkage prerequisite.
4. `Workflows` — task-oriented examples showing how native calls compose. Each
   example states the task, the calls, and the result.
5. `Detailed topics` — module-specific pages grouped by functionality. These
   carry the in-depth behavior, formats, persistence, tooling, and generated
   outputs. Do not replace them with per-symbol inventories.
6. `Worked examples` — optional longer end-to-end examples that are useful but
   too large for the workflow page.
7. `Limits and compatibility` — physical, semantic, persistence, platform, and
   interface boundaries. This is always the last content page.
8. `Interfaces` — always the final section of the module landing page. Link
   directly to Python, C ABI, Rust, WebAssembly and JavaScript, and Command
   line; do not create an interface landing page.

- Keep the page order consistent across PUQ, MAT, and DIP. A module may omit an
  optional layer, but it must not move `Limits and compatibility` or
  `Interfaces` earlier.
- PUQ uses `quantities` for Concepts and model, `getting-started`, `workflows`,
  `calculation` and `conversion` for detailed topics, and `limits`.
- MAT uses `model` for Concepts and model, `usage` for Getting started,
  `workflows`, `matter` for detailed topics, and `limits`.
- DIP uses `concepts`, `getting-started`, `workflows`, `basic-usage` for the
  detailed parsing and environment topic, its project/inspection/persistence/
  generation/adapter/report/tooling pages, and `limits`.
- API uses `concepts`, `getting-started`, `workflows`, the PUQ/MAT/DIP command
  pages as detailed topics, and `limits`. Its `Interfaces` section links
  directly to the Python application API, command line, REST, and MCP guides;
  do not duplicate those guides as API-module subpages.
- A new detailed topic goes between `Workflows` and `Limits and compatibility`;
  a new interface goes after `Limits and compatibility` in the final interface
  section.

### Reduced modules

CORE, VAL, and EXS use the same ordering with only the layers that apply:

- CORE and VAL have `Overview` (the module index), `Concepts and model`,
  `Getting started`, `Workflows`, and `Limits and compatibility`. They do not
  expose public binding interfaces, so do not invent an `Interfaces` section
  for them.
- EXS has `Overview` (the module index), `Concepts and model`,
  `Getting started`, `Workflows`, its solver/operator/settings detailed topics,
  and `Limits and compatibility`. Its existing `basic-usage` page is the
  detailed solver-and-composition-graph topic, not the first-run guide.
- A reduced module ends with `Limits and compatibility`. Keep API-reference or
  example links inline in the relevant topic pages instead of creating a
  `References` landing section.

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
