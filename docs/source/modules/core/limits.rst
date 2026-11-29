.. _core-limits:

Limits and compatibility
========================

CORE is a low-level C++ support layer, not a complete application framework.
Its limits follow the contracts of the individual utilities.

- CORE has no standalone command-line interface or service protocol. It is
  consumed directly by the other C++ modules.
- ``DataType`` includes reserved extended-integer and extended-float flags.
  Their presence in the enum does not imply that every consumer implements
  storage or conversion for them.
- Formatting settings describe text rendering only. They do not change stored
  precision, convert values, or attach units.
- Diagnostics are plain records. CORE does not define a transport, exit-code
  policy, localization, or presentation format.
- ``process`` runs an argument vector without shell expansion. Applications
  that require shell syntax must build the command explicitly and account for
  the platform's shell and signal behavior.
- The Python surface is limited to package definitions and formatting settings;
  the full CORE C++ utility layer is not a public Python API.

See the :doc:`C++ API reference <../../api/cpp_core>` and :doc:`Python core
API <../../api/python_core>` for generated declarations and the limited Python
surface.
