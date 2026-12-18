#ifndef SNT_C_EDIT_SESSION_H
#define SNT_C_EDIT_SESSION_H

#include <snt/c/dip.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct snt_dip_edit_session snt_dip_edit_session;
typedef struct snt_dip_value_edit_targets snt_dip_value_edit_targets;
typedef struct snt_dip_preview_result snt_dip_preview_result;

typedef enum { SNT_DIP_EDIT_LITERAL_ONLY, SNT_DIP_EDIT_REPLACE_EXPRESSION } snt_dip_value_edit_policy;

typedef enum {
    SNT_DIP_LOCATION_SOURCE,
    SNT_DIP_LOCATION_DECLARATION,
    SNT_DIP_LOCATION_MODIFICATION,
    SNT_DIP_LOCATION_OVERRIDE,
    SNT_DIP_LOCATION_DEFINITION,
    SNT_DIP_LOCATION_REGISTRATION
} snt_dip_source_location_role;

/** Pointers are borrowed from the targets snapshot until it is freed.
 * Source identity exposes name/path; ranges are half-open UTF-8 byte offsets.
 * An empty unavailable_reason means editable. Display fields are not edit authority.
 */
typedef struct {
    uint64_t id;
    const char* path;
    const char* document;
    size_t range_begin, range_end;
    const char* value_text;
    int literal;
    const char* unavailable_reason;
    snt_dip_source_location_role role;
    const char* source_name;
    const char* source_path;
    size_t line;
    const char* logical_source_name;
    size_t logical_line, modification_index;
    int embedded_registration, source_text_available;
} snt_dip_value_edit_target;

/** Borrowed diagnostic. Optional path/location/origin strings are NULL when absent.
 * Severity is 0=info, 1=warning, 2=error. All lines are one-based.
 */
typedef struct {
    int severity;
    const char* code;
    const char* message;
    const char* details;
    const char* suggestion;
    const char* node_path;
    const char* location_source;
    size_t location_line;
    const char* origin_source;
    size_t origin_line;
} snt_dip_edit_diagnostic;

/** UTF-8 artifact path. The output is owned; NULL on failure. */
int snt_dip_edit_session_create(
    const char* artifact, int allow_unset_setup_values, snt_dip_edit_session** result, snt_dip_error* error
);
void snt_dip_edit_session_free(snt_dip_edit_session* session);
/** Returns an owned snapshot, independent of the session lifetime. IDs are session/revision-specific. */
int snt_dip_edit_session_value_edit_targets(
    snt_dip_edit_session* session, const char* path, snt_dip_value_edit_targets** result, snt_dip_error* error
);
size_t snt_dip_value_edit_targets_count(const snt_dip_value_edit_targets* targets);
int snt_dip_value_edit_targets_get(
    const snt_dip_value_edit_targets* targets, size_t index, snt_dip_value_edit_target* result, snt_dip_error* error
);
void snt_dip_value_edit_targets_free(snt_dip_value_edit_targets* targets);
/** Query UTF-8 bytes including NUL with buffer=NULL/capacity=0. */
int snt_dip_edit_session_document_text(
    const snt_dip_edit_session* session,
    const char* path,
    char* buffer,
    size_t capacity,
    size_t* required,
    snt_dip_error* error
);
int snt_dip_edit_session_contains_document(
    const snt_dip_edit_session* session, const char* path, int* result, snt_dip_error* error
);
/** Returns an owned preview even for invalid candidates; inspect candidate_valid and diagnostics.
 * Value is one complete UTF-8 RHS including units/quotes. NULL policy uses LiteralOnly.
 */
int snt_dip_edit_session_preview_value(
    const snt_dip_edit_session* session,
    uint64_t target,
    const char* value,
    const snt_dip_value_edit_policy* policy,
    snt_dip_preview_result** result,
    snt_dip_error* error
);
/** Validate and atomically save. Rejects external changes; success invalidates all target IDs.
 * NULL policy uses LiteralOnly. Failures leave source unchanged.
 */
int snt_dip_edit_session_save_value(
    snt_dip_edit_session* session,
    uint64_t target,
    const char* value,
    const snt_dip_value_edit_policy* policy,
    snt_dip_error* error
);
int snt_dip_preview_result_baseline_valid(const snt_dip_preview_result* result);
int snt_dip_preview_result_candidate_valid(const snt_dip_preview_result* result);
/** baseline=0 selects candidate diagnostics; nonzero selects baseline diagnostics. */
size_t snt_dip_preview_result_diagnostic_count(const snt_dip_preview_result* result, int baseline);
int snt_dip_preview_result_diagnostic_get(
    const snt_dip_preview_result* result,
    int baseline,
    size_t index,
    snt_dip_edit_diagnostic* diagnostic,
    snt_dip_error* error
);
/** Borrowed comparison, valid until preview is freed. Do not call comparison_free on it. */
const snt_dip_comparison* snt_dip_preview_result_comparison(const snt_dip_preview_result* result);
void snt_dip_preview_result_free(snt_dip_preview_result* result);

#ifdef __cplusplus
}
#endif
#endif
