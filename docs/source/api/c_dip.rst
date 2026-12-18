C ABI: DIP
==========

The experimental DIP C ABI creates parsers, loads DIPL sources, evaluates
parameters, and retrieves values through opaque parser handles. See
:doc:`../integrations/c` for build instructions and ownership rules.

.. doxygenfile:: snt/c/dip.h
   :project: snt

Assignment editing
------------------

See :ref:`dip-value-editing` for validation and source-preservation rules.

.. doxygenfile:: snt/c/edit_session.h
   :project: snt
