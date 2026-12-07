SNT Architecture
================

SciNumTools v3 is a layered C++ framework. :doc:`CORE <core/index>` supplies
shared infrastructure, :doc:`VAL <val/index>` represents scalar and array
values, and :doc:`EXS <exs/index>` evaluates expressions.
:doc:`PUQ <puq/index>` adds physical quantities and units. :doc:`MAT <mat/index>`
provides standalone materials and chemical composition calculations, while
:doc:`DIP <dip/index>` combines values, expressions, and quantities to define
and evaluate scientific input parameters. MAT remains independent of DIPL, but
DIP can expose its calculations through the optional ``materials`` function
collection. DIP's separate :ref:`HDF5 adapter <optional-hdf5-functions>` adds
persistence, scientific file patterns, and HDF5-backed values to the HDF5-free
language core. :doc:`API <api/index>` exposes these capabilities to
applications and services.

The module structure appears in the C++ namespaces and, where exposed, the
Python modules. Each linked module page provides details and usage guides.

.. image:: ../_static/module-dependencies.svg
   :alt: CORE feeds VAL; VAL and EXS feed PUQ; PUQ feeds MAT and DIP; MAT optionally feeds DIP through the materials collection; DIP and HDF5 feed the DIP HDF5 adapter, which feeds API.
   :width: 100%
