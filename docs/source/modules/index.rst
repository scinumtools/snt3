SNT Architecture
================

SciNumTools v3 is a layered C++ framework. :doc:`CORE <core/index>` supplies
shared infrastructure, :doc:`VAL <val/index>` represents scalar and array
values, and :doc:`EXS <exs/index>` evaluates expressions.
:doc:`PUQ <puq/index>` adds physical quantities and units. :doc:`MAT <mat/index>`
provides standalone materials and chemical composition calculations and is
kept independent of DIPL. :doc:`DIP <dip/index>` combines values, expressions,
and quantities to define and evaluate scientific input parameters, while
:doc:`API <api/index>` exposes them to applications and services.

The module structure appears in the C++ namespaces and, where exposed, the
Python modules. Each linked module page provides details and usage guides.

.. image:: ../_static/module-dependencies.svg
   :alt: CORE feeds VAL; VAL and EXS feed PUQ; PUQ feeds MAT and DIP; DIP and optional MAT feed API.
   :width: 100%
