.. _api-application-interface:

API — Application Interface
---------------------------

The ``API`` module provides a standardized interface for exposing the
functionality of SciNumTools to external applications and systems. Its goal
is to provide a consistent way to work with PUEL and DIPL definitions
regardless of the environment in which they are used, separating the
scientific data model from the particular interface used to access it.

The API is intended to support different interfaces such as command-line
applications, console-based tools, REST services, and other integrations.
This allows the same PUEL quantities and DIPL parameter definitions to be
used consistently across different applications and services, providing a
common interface for defining, querying, evaluating, and exchanging
scientific data.

The ``snt::api`` C++ module provides command objects and typed facades for
these workflows. Most command objects return formatted text suitable for
interfaces such as the CLI. The MAT facade returns typed records so the CLI
can present them without instantiating or duplicating MAT calculations. The
same MAT records are available through ``scinumtools3.api.mat`` and the REST
MAT endpoints.

* :doc:`PUQ commands <puq>` — evaluate, convert, and inspect PUEL quantities and list definitions.
* :doc:`DIP commands <dip>` — parse DIPL, describe values, preview overrides, load and save DIPH5, and generate outputs.
* :doc:`MAT commands <mat>` — evaluate elements, substances, and materials through the application facade.

.. toctree::
   :maxdepth: 1
   :hidden:

   puq
   dip
   mat
