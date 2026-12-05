#ifndef SNT_C_PATTERN_H
#define SNT_C_PATTERN_H

#include <snt/c/dip.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct snt_dip_pattern_extractor snt_dip_pattern_extractor;
typedef struct snt_dip_pattern snt_dip_pattern;
typedef struct snt_dip_pattern_checker snt_dip_pattern_checker;
typedef struct snt_dip_pattern_check_result snt_dip_pattern_check_result;
typedef struct {
    const char* path;
    const char* category;
    const char* message;
} snt_dip_pattern_difference;

typedef struct {
    int include_dataset_values;
    int include_attributes;
    int include_attribute_values;
    int include_dimensions;
    int include_unlimited_dimensions;
    size_t max_dataset_values;
    size_t max_attribute_values;
    size_t max_objects;
    size_t max_depth;
    size_t max_bytes;
} snt_dip_pattern_options;

/** Fill options with the native extraction defaults. */
void snt_dip_pattern_options_default(snt_dip_pattern_options* options);
/** Configure without opening the UTF-8 input path. The caller owns *extractor. */
int snt_dip_pattern_extractor_create(const char* input, snt_dip_pattern_extractor** extractor, snt_dip_error* error);
int snt_dip_pattern_extractor_argument_format(snt_dip_pattern_extractor*, const char* format, snt_dip_error* error);
int snt_dip_pattern_extractor_argument_options(
    snt_dip_pattern_extractor*, const snt_dip_pattern_options*, snt_dip_error* error
);
/** Newline-separated reader names; use NULL/0 to query required bytes including NUL. */
int snt_dip_pattern_extractor_formats(
    const snt_dip_pattern_extractor*, char* buffer, size_t capacity, size_t* required, snt_dip_error* error
);
/** Execute once and return an independent owned result. */
int snt_dip_pattern_extractor_execute(
    const snt_dip_pattern_extractor*, snt_dip_pattern** pattern, snt_dip_error* error
);
void snt_dip_pattern_extractor_free(snt_dip_pattern_extractor*);
/** UTF-8 strings are borrowed until pattern_free; NULL input returns NULL. */
const char* snt_dip_pattern_to_dipl(const snt_dip_pattern*);
const char* snt_dip_pattern_format(const snt_dip_pattern*);
const char* snt_dip_pattern_source(const snt_dip_pattern*);
void snt_dip_pattern_free(snt_dip_pattern*);

/** Configure a file-against-pattern check. UTF-8 paths; files are read only on execute. */
int snt_dip_pattern_checker_create(
    const char* input, const char* pattern, snt_dip_pattern_checker** result, snt_dip_error* error
);
int snt_dip_pattern_checker_argument_max_differences(snt_dip_pattern_checker*, size_t count, snt_dip_error* error);
int snt_dip_pattern_checker_argument_options(
    snt_dip_pattern_checker*, const snt_dip_pattern_options*, snt_dip_error* error
);
/** Mismatches are successful operations; inspect result_matches separately. */
int snt_dip_pattern_checker_execute(
    const snt_dip_pattern_checker*, snt_dip_pattern_check_result** result, snt_dip_error* error
);
void snt_dip_pattern_checker_free(snt_dip_pattern_checker*);
int snt_dip_pattern_check_result_matches(const snt_dip_pattern_check_result*);
int snt_dip_pattern_check_result_truncated(const snt_dip_pattern_check_result*);
size_t snt_dip_pattern_check_result_count(const snt_dip_pattern_check_result*);
/** JSON and difference strings are borrowed until result_free. */
const char* snt_dip_pattern_check_result_to_json(const snt_dip_pattern_check_result*);
int snt_dip_pattern_check_result_get(
    const snt_dip_pattern_check_result*, size_t index, snt_dip_pattern_difference*, snt_dip_error* error
);
void snt_dip_pattern_check_result_free(snt_dip_pattern_check_result*);

#ifdef __cplusplus
}
#endif
#endif
