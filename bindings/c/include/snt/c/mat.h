#ifndef SNT_C_MAT_H
#define SNT_C_MAT_H

#include <stddef.h>
#include <snt/c/puq.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Opaque handle for one evaluated MAT record. */
typedef struct snt_mat_result snt_mat_result;
/** Owned native MAT objects, corresponding to the C++ classes. */
typedef struct snt_mat_element snt_mat_element;
typedef struct snt_mat_substance snt_mat_substance;
typedef struct snt_mat_material snt_mat_material;
/** Borrowed optional quantity inputs. Set a field to NULL to omit it. */
typedef struct {
    const snt_puq_quantity* number_density;
    const snt_puq_quantity* mass_density;
    const snt_puq_quantity* volume;
    const snt_puq_quantity* mass;
} snt_mat_matter_spec;
typedef enum {
    SNT_MAT_NUMBER = 0, SNT_MAT_NUMBER_FRACTION = 1, SNT_MAT_MASS_FRACTION = 2
} snt_mat_norm;
/** Error code and diagnostic message returned by a MAT ABI function. */
typedef struct {
    int code;
    const char* message;
} snt_mat_error;

/** Native constructors use the same defaults as C++. All handles are owned.
 * Quantity getters return independent handles freed with snt_puq_quantity_free.
 * An unknown derived matter value returns success and a NULL quantity.
 * Object string getters support NULL/0 to query required bytes including NUL.
 * set_matter copies inputs and validates atomically; NULL clears the constraints.
 */
int snt_mat_element_create(const char* expression, snt_mat_element** result, snt_mat_error* error);
void snt_mat_element_free(snt_mat_element* object);
int snt_mat_element_to_string(const snt_mat_element* object, char* buffer, size_t capacity, size_t* required, snt_mat_error* error);
int snt_mat_element_set_matter(snt_mat_element* object, const snt_mat_matter_spec* inputs, snt_mat_error* error);
int snt_mat_element_get_mass(const snt_mat_element* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_element_get_mass_density(const snt_mat_element* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_element_get_number_density(const snt_mat_element* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_element_get_total_number_density(const snt_mat_element* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_element_get_volume(const snt_mat_element* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_element_get_component_mass(const snt_mat_element* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_element_protons(const snt_mat_element* object, double* result, snt_mat_error* error);
int snt_mat_element_neutrons(const snt_mat_element* object, double* result, snt_mat_error* error);
int snt_mat_element_electrons(const snt_mat_element* object, double* result, snt_mat_error* error);
int snt_mat_substance_create(const char* expression, snt_mat_substance** result, snt_mat_error* error);
void snt_mat_substance_free(snt_mat_substance* object);
int snt_mat_substance_to_string(const snt_mat_substance* object, char* buffer, size_t capacity, size_t* required, snt_mat_error* error);
int snt_mat_substance_set_matter(snt_mat_substance* object, const snt_mat_matter_spec* inputs, snt_mat_error* error);
int snt_mat_substance_get_mass(const snt_mat_substance* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_substance_get_mass_density(const snt_mat_substance* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_substance_get_number_density(const snt_mat_substance* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_substance_get_total_number_density(const snt_mat_substance* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_substance_get_volume(const snt_mat_substance* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_substance_get_component_mass(const snt_mat_substance* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_substance_get_composite_mass(const snt_mat_substance* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_substance_protons(const snt_mat_substance* object, double* result, snt_mat_error* error);
int snt_mat_substance_neutrons(const snt_mat_substance* object, double* result, snt_mat_error* error);
int snt_mat_substance_electrons(const snt_mat_substance* object, double* result, snt_mat_error* error);
int snt_mat_material_create(const char* expression, snt_mat_material** result, snt_mat_error* error);
void snt_mat_material_free(snt_mat_material* object);
int snt_mat_material_to_string(const snt_mat_material* object, char* buffer, size_t capacity, size_t* required, snt_mat_error* error);
int snt_mat_material_set_matter(snt_mat_material* object, const snt_mat_matter_spec* inputs, snt_mat_error* error);
int snt_mat_material_get_mass(const snt_mat_material* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_material_get_mass_density(const snt_mat_material* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_material_get_number_density(const snt_mat_material* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_material_get_total_number_density(const snt_mat_material* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_material_get_volume(const snt_mat_material* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_material_get_composite_mass(const snt_mat_material* object, snt_puq_quantity** result, snt_mat_error* error);
int snt_mat_material_protons(const snt_mat_material* object, double* result, snt_mat_error* error);
int snt_mat_material_neutrons(const snt_mat_material* object, double* result, snt_mat_error* error);
int snt_mat_material_electrons(const snt_mat_material* object, double* result, snt_mat_error* error);
int snt_mat_substance_add(snt_mat_substance* object, const char* expression, int proportion, snt_mat_error* error);
int snt_mat_material_add(snt_mat_material* object, const char* expression, double proportion, snt_mat_error* error);
/** Construct a mixture with an explicit native normalization mode. */
int snt_mat_material_create_with_norm(const char* expression, snt_mat_norm normalization, snt_mat_material** result, snt_mat_error* error);

/**
 * Evaluate one element expression.
 *
 * Matter arguments are optional PUQ quantity expressions; pass NULL or an
 * empty string to omit one. `natural` uses natural isotope abundances when
 * nonzero and the deterministic default isotope otherwise.
 */
int snt_mat_element_eval(
    const char* expression,
    int natural,
    const char* number_density,
    const char* mass_density,
    const char* volume,
    const char* mass,
    snt_mat_result** result,
    snt_mat_error* error
);

/** Evaluate one chemical formula with the same optional matter arguments. */
int snt_mat_substance_eval(
    const char* expression,
    int natural,
    const char* number_density,
    const char* mass_density,
    const char* volume,
    const char* mass,
    snt_mat_result** result,
    snt_mat_error* error
);

/**
 * Evaluate one material mixture.
 *
 * `normalization` is `number`, `number_fraction`, or `mass_fraction`; NULL
 * selects `number_fraction`.
 */
int snt_mat_material_eval(
    const char* expression,
    const char* normalization,
    int natural,
    const char* number_density,
    const char* mass_density,
    const char* volume,
    const char* mass,
    snt_mat_result** result,
    snt_mat_error* error
);

/**
 * Serialize a MAT record as UTF-8 JSON.
 *
 * Pass a null buffer and zero capacity to query `required`, including the
 * terminating NUL. Returns nonzero and reports the required size when the
 * supplied buffer is too small.
 */
int snt_mat_result_json(
    const snt_mat_result* result, char* buffer, size_t capacity, size_t* required, snt_mat_error* error
);

/** Release a MAT record returned by the C ABI. Accepts null. */
void snt_mat_result_free(snt_mat_result* result);

#ifdef __cplusplus
}
#endif

#endif
