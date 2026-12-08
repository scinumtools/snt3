Application Interface Python API
================================

Command-oriented PUQ, DIP, and MAT operations for Python applications.

.. automodule:: scinumtools3.api
   :members:
   :undoc-members:

.. autoclass:: scinumtools3.api.dip.DIPParse
   :members:

.. autoclass:: scinumtools3.api.puq.PUQEval
   :members:

.. autoclass:: scinumtools3.api.puq.PUQConvert
   :members:

.. autoclass:: scinumtools3.api.puq.PUQInfo
   :members:

.. autoclass:: scinumtools3.api.puq.PUQList
   :members:

.. automodule:: scinumtools3.api.mat
   :members: MATElement, MATSubstance, MATMaterial, ElementResult, SubstanceResult, MaterialResult, normalization_name, quantity_value
   :imported-members:
   :undoc-members:

Current limitations and differences
-----------------------------------

The Python API exposes the native in-memory DIPL formatter through
``scinumtools3.dip.format_source``. File-aware formatting that reads the
nearest DIPfile's schema-backed format settings is not exposed through the
Python command facade. Use ``snt dip format`` or the C++ API when those
settings must be resolved from the project.
