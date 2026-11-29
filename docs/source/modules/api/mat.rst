.. _module-api-mat:

MAT commands
============

The MAT facade exposes the standalone MAT library through typed application
functions. It is the boundary used by the native CLI and by other applications
that need element, formula, or mixture results without depending on CLI text
parsing:

.. code-block:: cpp

   #include <snt/api/mat_eval.h>
   #include <snt/mat/settings.h>

   snt::mat::MatterSpec matter;
   matter.mass_density = snt::puq::Quantity(1.02, "g/cm3");
   matter.volume = snt::puq::Quantity(1.0, "L");

   const auto result = snt::api::evaluate_mat_material(
       "0.965 <H2O> 0.035 <NaCl>",
       "mass_fraction",
       true,
       matter
   );

   const double total_mass_g = snt::mat::quantity_value(*result.matter.mass, "g");

``evaluate_mat_element()``, ``evaluate_mat_substance()``, and
``evaluate_mat_material()`` return ``MatElementResult``,
``MatSubstanceResult``, and ``MatMaterialResult``. Each result contains the
corresponding typed MAT data records and optional matter values. The facade
does not add formatting, DIPL state, or a second physics implementation.

The ``snt mat`` command parses options and formats these results. In a build
with ``ENABLE_MAT=ON``, ``snt-api`` links ``snt-mat`` and the CLI links only
``snt-api``. When MAT is disabled, its facade source and CLI command are
excluded and the command reports the required configuration option.

See the :doc:`MAT module guide <../mat/index>` for the model and physical
conventions, the :doc:`CLI guide <../../integrations/cli>` for command usage,
and the :doc:`generated MAT facade declarations <../../api/cpp/api/mat>` for
the complete interface.
