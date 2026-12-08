.. _dip-source-editing:

Source editing
==============

DIP provides two editing sessions for applications that let users change DIPL
source. Both evaluate a candidate against the original project before writing,
so a parse error, constraint failure, or dependent-value error does not
overwrite working input. The Parameter Viewer uses these APIs for its built-in
editor.

Live project editing
--------------------

``EditSession`` loads a DIPfile project or a standalone ``.dip``/``.dipl``
file. It retains the project as an in-memory bundle, so relative includes,
tables, schemas, overrides, and normal phase ordering behave as they do in a
regular load.

- ``document_text()`` reads one bundled document.
- ``preview_document()`` and ``preview_block()`` evaluate candidate text and
  return diagnostics plus a bounded comparison with the baseline.
- ``save_document()`` and ``save_block()`` write only after successful
  evaluation and reject a file changed on disk since the session loaded it.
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
