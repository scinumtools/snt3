.. _dip-source-editing:

Source editing
==============

DIP provides editing sessions for applications that let users change DIPL
source. Candidate evaluation reports parse errors, constraint failures, and
dependent-value changes. Assignment-level saves and archived-source saves
require a valid candidate; general live document saves also allow unfinished
drafts. The Parameter Viewer uses these APIs for its built-in editor.

Live project editing
--------------------

``EditSession`` loads a DIPfile project or a standalone ``.dip``/``.dipl``
file. It retains the project as an in-memory bundle, so relative includes,
tables, schemas, overrides, and normal phase ordering behave as they do in a
regular load.

- ``document_text()`` reads one bundled document.
- ``preview_document()`` evaluates candidate project text; ``preview_block()``
  checks the recorded array or table block format.
- ``save_document()`` and ``save_block()`` reject a file changed on disk since
  the session loaded it. General document saves permit invalid drafts and
  retain the last valid comparison baseline.
- ``create_code_source()``, ``create_named_source()``, and
  ``delete_override()`` update project registrations after validating the
  resulting project.
- ``save_as()`` copies the complete project to a new directory without
  changing the open project.

.. code-block:: cpp

   #include <iostream>
   #include <snt/dip/edit_session.h>

   int main() {
       snt::dip::EditSession session("DIPfile");
       const std::string edited = "steps int = 200\n";
       const auto preview = session.preview_document("parameters.dip", edited);
       std::cout << preview.candidate_valid << "\n";  // Output: 1
       session.save_document("parameters.dip", edited);
       return 0;
   }

.. _dip-value-editing:

Replace one assignment value
----------------------------

``value_edit_targets(path)`` returns the applied override, subsequent
modifications, and original declaration for an evaluated node. Named-source
paths use ``source?path``. Each target identifies its role, logical and
physical source location, project-relative document, exact byte range, original
value text, and whether that value is a literal. The caller chooses an
assignment explicitly; a node path alone never selects one for writing.

``preview_value(id, value)`` substitutes one complete DIPL right-hand side in
memory and evaluates the resulting project. It returns diagnostics and a
comparison, including changes to dependent values. ``save_value(id, value)``
performs the same validation and atomically saves only a valid candidate.
Failure leaves the source untouched. All bundled inputs must still match
their loaded bytes before a value save, including files other than the target.

.. code-block:: cpp

   #include <iostream>
   #include <snt/dip/edit_session.h>

   int main() {
       // parameters.dip contains exactly: steps int = 100
       snt::dip::EditSession session("parameters.dip");
       const auto targets = session.value_edit_targets("steps");
       const auto& declaration = targets.at(0);
       const auto preview = session.preview_value(declaration.id, "200");
       std::cout << preview.candidate_valid << "\n";  // Output: 1
       if (preview.candidate_valid)
           session.save_value(declaration.id, "200");
       return 0;
   }

The replacement includes any units and string delimiters. Parser-recorded byte
ranges preserve every byte outside the selected right-hand side, including
comments, indentation, CRLF endings, and adjacent assignments. Multiline
strings, arrays, expressions, and continued assignments use the same operation.
The replacement must contain exactly one value: trailing comments, properties,
and additional declarations are rejected.

The default ``ValueEditPolicy::LiteralOnly`` requires both the original and new
values to be literals. Replacing a reference, function call, formatted string,
or expression requires ``ValueEditPolicy::ReplaceExpression`` explicitly.
Replacing ``{?defaults.speed}`` edits that reference expression at its assignment;
it does not follow the reference and modify ``defaults.speed``. Ordinary quoted
strings, arrays, numbers, keywords, ``none``, and unformatted string
concatenations are literals.

Target IDs belong to one session revision. Repeated queries reuse IDs; any
successful source save, source creation, override deletion, or Save As invalidates
all existing IDs. Obtain fresh targets after saving. Editing a shared schema
assignment changes every instance using that assignment, which the preview
comparison makes visible.

Only applied occurrences retained by evaluation are listed. Assignments with
no explicit value, embedded source registrations, table columns without their
own assignment, and sources outside the session bundle are reported as
uneditable with ``unavailable_reason``. They are never redirected to another
assignment. Use a DIPfile project to bundle referenced source and schema files;
a standalone session bundles its entry file. Project evaluation validates the
effective configuration; a declaration shadowed by an override may remain
unevaluated according to normal DIPL semantics.

Assignment-level operations are available through :doc:`Python <interfaces/python>`,
:doc:`C ABI <interfaces/c>`, :doc:`Rust <interfaces/rust>`, and
:doc:`JavaScript/WebAssembly <interfaces/web>` bindings. Python, C, and Rust
edit live files. JavaScript uses a private virtual filesystem and returns
updated text or a project bundle for the host application to persist. These
bindings expose assignment operations and document reads; other native
``EditSession`` operations remain C++ APIs. The :doc:`Parameter Viewer
<../../integrations/viewer>` exposes the same assignment workflow through
**Edit value...** in the Inspector. The CLI and archived-source session do not
yet expose assignment-level operations.

Archived source editing
-----------------------

``ArchiveEditSession`` exposes the source bytes embedded in a DIPH5 v3
archive. ``documents()`` lists editable model and override sources;
``document_text()`` returns the archived text; ``preview_document()``
evaluates a replacement using archived inputs; and ``save_document()``
replaces the archive only after successful re-evaluation. The original
project files are never modified.

.. code-block:: cpp

   #include <iostream>
   #include <snt/dip/archive_edit.h>

   int main() {
       snt::dip::ArchiveEditSession session("run.diph5");
       std::cout << session.documents().size() << " editable documents\n";
       // Output: 2 editable documents
       return 0;
   }

Completed experiment records are not rewritten through this editor. The
repository's runnable ParameterViewer example includes live and archived
editing cases; see :doc:`the viewer guide <../../integrations/viewer>` for
the corresponding keyboard and menu workflow.
