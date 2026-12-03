.. _mat-c:

C ABI
=====

The C ABI exposes native ``Element``, ``Substance``, and ``Material`` objects
through corresponding opaque handles, plus compatibility JSON record functions.

Basic examples
--------------

Create a native Substance and read its component mass as an owned PUQ quantity.
Link against ``snt-c``:

.. code-block:: c

   #include <snt/c/mat.h>
   #include <snt/c/puq.h>
   #include <stdio.h>

   int main(void) {
       snt_mat_substance* water = NULL;
       snt_puq_quantity* mass = NULL;
       snt_mat_error error = {0};
       snt_puq_error quantity_error = {0};
       char text[128];
       int failed = snt_mat_substance_create("H2O", &water, &error) ||
                    snt_mat_substance_get_component_mass(water, &mass, &error);
       if (!failed) failed = snt_puq_quantity_format(mass, text, sizeof(text), &quantity_error);
       if (!failed) puts(text);
       snt_puq_quantity_free(mass);
       snt_mat_substance_free(water);
       return failed;
   }

Compatibility evaluation functions also expose complete canonical JSON records:


.. code-block:: c

   #include <snt/c/mat.h>
   #include <stdio.h>
   #include <stdlib.h>

   int main(void) {
       snt_mat_result* water = NULL;
       snt_mat_error error = {0};
       size_t required = 0;
       if (snt_mat_substance_eval("H2O", 1, NULL, NULL, NULL, NULL, &water, &error))
           return 1;
       int failed = snt_mat_result_json(water, NULL, 0, &required, &error);
       char* json = failed ? NULL : malloc(required);
       failed = failed || !json ||
                snt_mat_result_json(water, json, required, &required, &error);
       if (!failed) puts(json);
       free(json);
       snt_mat_result_free(water);
       return failed;
   }

Supply physical inputs for a material mixture:

.. code-block:: c

   #include <snt/c/mat.h>
   #include <stdio.h>
   #include <stdlib.h>

   int main(void) {
       snt_mat_result* brine = NULL;
       snt_mat_error error = {0};
       size_t required = 0;
       if (snt_mat_material_eval("0.965 <H2O> 0.035 <NaCl>", "mass_fraction",
               1, NULL, "1.02*g/cm3", "1*L", NULL, &brine, &error))
           return 1;
       int failed = snt_mat_result_json(brine, NULL, 0, &required, &error);
       char* json = failed ? NULL : malloc(required);
       failed = failed || !json ||
                snt_mat_result_json(brine, json, required, &required, &error);
       if (!failed) puts(json);
       free(json);
       snt_mat_result_free(brine);
       return failed;
   }

Common workflows
----------------

.. list-table::
   :header-rows: 1

   * - Task
     - Call chain
     - Result
   * - Construct and read native objects
     - ``snt_mat_*_create``; typed mass/matter getters; matching ``*_free``
     - Native object and independently owned PUQ quantities
   * - Evaluate a record
     - ``snt_mat_*_eval``
     - Owned ``snt_mat_result*``
   * - Size the JSON
     - ``snt_mat_result_json(result, NULL, 0, ...)``
     - Required byte count
   * - Copy the JSON
     - ``snt_mat_result_json(result, buffer, capacity, ...)``
     - UTF-8 JSON in caller buffer
   * - Release the record
     - ``snt_mat_result_free``
     - No result; accepts ``NULL``
   * - Handle failure
     - Check the integer return value and ``snt_mat_error``
     - ``code`` and borrowed ``message``

Native objects expose typed getters and incremental ``add``/``set_matter``
operations with C++ semantics. Returned quantities are independent of their
object. Missing derived matter quantities return NULL on success.

For the compatibility JSON API, the normal chain is evaluate, query the JSON size, allocate the caller-owned
buffer, copy the JSON, then free the result handle. Use
``snt_mat_element_eval``, ``snt_mat_substance_eval``, or
``snt_mat_material_eval`` at the first step.

See the :doc:`C binding guide <../../../integrations/c>` and
:doc:`C API reference <../../../api/c_mat>` for the complete ownership rules.

Current limitations and differences
-----------------------------------

Compared with the canonical C++ implementation:

- Native objects expose mass and matter getters, particle counts, formatting,
  ``set_matter``, and incremental composition ``add`` calls. Full composition-row
  structures and all constructor overloads are not yet exposed as typed C data.
- Native matter inputs borrow PUQ quantities; absent derived matter outputs
  are NULL on success. The compatibility evaluation API uses quantity strings
  and JSON records, where absent values are JSON ``null``.
- Callers own the serialization buffer and must free every result. Return
  codes and ``snt_mat_error`` replace C++ exceptions. The calculation rules
  and physical limits remain those of the native implementation.

Binding reference
-----------------

This is a lookup index, not a sequence to read from top to bottom. Use
`Common workflows` above to choose a task, then find the exact C function
below. Integer-returning calls return zero on success. Output handles and
buffers are passed by pointer, and references such as ``&result`` are replaced
by the caller's variables in real code.

- ``snt_mat_element_eval(expression, natural, number_density, mass_density,
  volume, mass, &result, &error)``.
- ``snt_mat_substance_eval(...)`` with the same arguments.
- ``snt_mat_material_eval(expression, normalization, natural, number_density,
  mass_density, volume, mass, &result, &error)``.
- ``snt_mat_result_json(result, buffer, capacity, &required, &error)``;
  pass ``NULL`` and zero capacity to query the required byte count.
- ``snt_mat_result_free(result)`` releases a record and accepts ``NULL``.

Matter arguments are optional PUQ expression strings. Passing ``NULL`` or an
empty string omits an input. ``normalization`` accepts ``number``,
``number_fraction``, or ``mass_fraction``; ``NULL`` means
``number_fraction``. The ABI returns canonical JSON rather than exposing typed
Element, Substance, or Material records directly.

Failures report ``code`` and ``message`` through ``snt_mat_error``.

Native object API
~~~~~~~~~~~~~~~~~

Owned types are ``snt_mat_element``, ``snt_mat_substance``, and
``snt_mat_material``. ``snt_mat_matter_spec`` borrows optional quantity fields
``number_density``, ``mass_density``, ``volume``, and ``mass``. Normalization
constants are ``SNT_MAT_NUMBER``, ``SNT_MAT_NUMBER_FRACTION``, and
``SNT_MAT_MASS_FRACTION``. The complete native-object function inventory is:

- ``snt_mat_element_create``.
- ``snt_mat_element_free``.
- ``snt_mat_element_to_string``.
- ``snt_mat_element_set_matter``.
- ``snt_mat_element_get_mass``.
- ``snt_mat_element_get_mass_density``.
- ``snt_mat_element_get_number_density``.
- ``snt_mat_element_get_total_number_density``.
- ``snt_mat_element_get_volume``.
- ``snt_mat_element_get_component_mass``.
- ``snt_mat_element_protons``.
- ``snt_mat_element_neutrons``.
- ``snt_mat_element_electrons``.
- ``snt_mat_substance_create``.
- ``snt_mat_substance_free``.
- ``snt_mat_substance_to_string``.
- ``snt_mat_substance_set_matter``.
- ``snt_mat_substance_get_mass``.
- ``snt_mat_substance_get_mass_density``.
- ``snt_mat_substance_get_number_density``.
- ``snt_mat_substance_get_total_number_density``.
- ``snt_mat_substance_get_volume``.
- ``snt_mat_substance_get_component_mass``.
- ``snt_mat_substance_get_composite_mass``.
- ``snt_mat_substance_protons``.
- ``snt_mat_substance_neutrons``.
- ``snt_mat_substance_electrons``.
- ``snt_mat_material_create``.
- ``snt_mat_material_free``.
- ``snt_mat_material_to_string``.
- ``snt_mat_material_set_matter``.
- ``snt_mat_material_get_mass``.
- ``snt_mat_material_get_mass_density``.
- ``snt_mat_material_get_number_density``.
- ``snt_mat_material_get_total_number_density``.
- ``snt_mat_material_get_volume``.
- ``snt_mat_material_get_composite_mass``.
- ``snt_mat_material_protons``.
- ``snt_mat_material_neutrons``.
- ``snt_mat_material_electrons``.
- ``snt_mat_substance_add``.
- ``snt_mat_material_add``.
- ``snt_mat_material_create_with_norm``.
