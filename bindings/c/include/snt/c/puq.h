#ifndef SNT_C_PUQ_H
#define SNT_C_PUQ_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Opaque handle for a parsed PUQ quantity. */
typedef struct snt_puq_quantity snt_puq_quantity;
/** Error code and diagnostic message returned by a PUQ ABI function. */
typedef struct {
    int code;
    const char* message;
} snt_puq_error;

/** Built-in PUQ catalog returned as text or JSON. */
typedef enum {
    SNT_PUQ_CATALOG_UNIT_SYSTEMS,
    SNT_PUQ_CATALOG_PREFIXES,
    SNT_PUQ_CATALOG_BASE_UNITS,
    SNT_PUQ_CATALOG_DERIVED_UNITS,
    SNT_PUQ_CATALOG_CONSTANTS,
    SNT_PUQ_CATALOG_QUANTITIES,
    SNT_PUQ_CATALOG_TEMPERATURE_UNITS,
    SNT_PUQ_CATALOG_LOGARITHMIC_UNITS,
} snt_puq_catalog;

/** Construct the native Quantity object; result is independently owned. */
int snt_puq_quantity_create(const char* expression, snt_puq_quantity** result, snt_puq_error* error);
int snt_puq_quantity_create_value(double value, const char* units, snt_puq_quantity** result, snt_puq_error* error);
/** Copy a formatted quantity; NULL/0 queries required bytes including NUL. */
int snt_puq_quantity_to_string(
    const snt_puq_quantity* quantity, char* buffer, size_t capacity, size_t* required, snt_puq_error* error
);
/** Read the scalar estimate in the quantity's current units. */
int snt_puq_quantity_get_value(const snt_puq_quantity* quantity, double* result, snt_puq_error* error);
/** Set result to 1 when the scalar quantity carries an uncertainty, otherwise 0. */
int snt_puq_quantity_has_uncertainty(const snt_puq_quantity* quantity, int* result, snt_puq_error* error);
/** Read the scalar absolute uncertainty in the quantity's current units. */
int snt_puq_quantity_get_uncertainty(
    const snt_puq_quantity* quantity, double* result, snt_puq_error* error
);

/** Copy a built-in catalog. Query required bytes with buffer=NULL and capacity=0. */
int snt_puq_catalog_text(
    snt_puq_catalog catalog, int json, char* buffer, size_t capacity, size_t* required, snt_puq_error* error
);

/** Evaluate a PUEL quantity expression. */
int snt_puq_quantity_eval(const char* expression, snt_puq_quantity** result, snt_puq_error* error);
/** Convert a quantity to another unit expression. */
int snt_puq_quantity_convert(
    const snt_puq_quantity* quantity, const char* units, snt_puq_quantity** result, snt_puq_error* error
);
/** Format a quantity into a caller-provided buffer. */
int snt_puq_quantity_format(const snt_puq_quantity* quantity, char* buffer, size_t capacity, snt_puq_error* error);
/** Release a quantity returned by the C ABI. Accepts null. */
void snt_puq_quantity_free(snt_puq_quantity* quantity);

#ifdef __cplusplus
}
#endif

#endif
