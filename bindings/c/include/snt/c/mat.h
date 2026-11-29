#ifndef SNT_C_MAT_H
#define SNT_C_MAT_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Opaque handle for one evaluated MAT record. */
typedef struct snt_mat_result snt_mat_result;
/** Error code and diagnostic message returned by a MAT ABI function. */
typedef struct {
    int code;
    const char* message;
} snt_mat_error;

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
