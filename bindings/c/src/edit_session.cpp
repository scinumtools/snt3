#include "../../../src/snt/core/path.h"
#include "comparison_internal.h"
#include "dip_internal.h"

#include <snt/c/edit_session.h>
#include <snt/dip/edit_session.h>

struct snt_dip_edit_session {
    snt::dip::EditSession session;
};
struct snt_dip_value_edit_targets {
    std::vector<snt::dip::ValueEditTarget> targets;
};
struct snt_dip_preview_result {
    snt::dip::PreviewResult preview;
    snt_dip_comparison comparison;
    explicit snt_dip_preview_result(snt::dip::PreviewResult value)
        : preview(std::move(value)), comparison(std::move(preview.comparison)) {}
};

namespace {
    snt::dip::ValueEditPolicy policy_value(const snt_dip_value_edit_policy* policy) {
        if (!policy || *policy == SNT_DIP_EDIT_LITERAL_ONLY)
            return snt::dip::ValueEditPolicy::LiteralOnly;
        if (*policy == SNT_DIP_EDIT_REPLACE_EXPRESSION)
            return snt::dip::ValueEditPolicy::ReplaceExpression;
        throw std::invalid_argument("Unknown value edit policy");
    }
} // namespace
using namespace snt::c::dip_detail;
extern "C" {
int snt_dip_edit_session_create(
    const char* artifact, int allow_unset, snt_dip_edit_session** result, snt_dip_error* error
) {
    if (result)
        *result = nullptr;
    return node_call(error, [&] {
        if (!artifact || !result)
            throw std::invalid_argument("Artifact and session output are required");
        *result =
            new snt_dip_edit_session{snt::dip::EditSession(snt::core::path_from_utf8(artifact), allow_unset != 0)};
    });
}
void snt_dip_edit_session_free(snt_dip_edit_session* session) {
    delete session;
}
int snt_dip_edit_session_value_edit_targets(
    snt_dip_edit_session* session, const char* path, snt_dip_value_edit_targets** result, snt_dip_error* error
) {
    if (result)
        *result = nullptr;
    return node_call(error, [&] {
        if (!session || !path || !result)
            throw std::invalid_argument("Session, path and targets output are required");
        *result = new snt_dip_value_edit_targets{session->session.value_edit_targets(path)};
    });
}
size_t snt_dip_value_edit_targets_count(const snt_dip_value_edit_targets* targets) {
    return targets ? targets->targets.size() : 0;
}
int snt_dip_value_edit_targets_get(
    const snt_dip_value_edit_targets* targets, size_t index, snt_dip_value_edit_target* result, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!targets || !result || index >= targets->targets.size())
            throw std::invalid_argument("Targets, valid index and output are required");
        const auto& t = targets->targets[index];
        *result = {
            t.id,
            t.path.c_str(),
            t.document.c_str(),
            t.range.begin,
            t.range.end,
            t.value_text.c_str(),
            t.literal,
            t.unavailable_reason.c_str(),
            static_cast<snt_dip_source_location_role>(t.location.role),
            t.location.source.name.c_str(),
            t.location.source.path.c_str(),
            t.location.line,
            t.location.logical_source_name.c_str(),
            t.location.logical_line,
            t.location.modification_index,
            t.location.embedded_registration,
            t.location.source_text_available
        };
    });
}
void snt_dip_value_edit_targets_free(snt_dip_value_edit_targets* targets) {
    delete targets;
}
int snt_dip_edit_session_document_text(
    const snt_dip_edit_session* session,
    const char* path,
    char* buffer,
    size_t capacity,
    size_t* required,
    snt_dip_error* error
) {
    try {
        if (!session || !path)
            throw std::invalid_argument("Session and document path are required");
        return copy_string(session->session.document_text(path), buffer, capacity, required, error);
    } catch (const std::exception& e) {
        return fail(error, e);
    }
}
int snt_dip_edit_session_contains_document(
    const snt_dip_edit_session* session, const char* path, int* result, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!session || !path || !result)
            throw std::invalid_argument("Session, document path and output are required");
        *result = session->session.contains_document(path);
    });
}
int snt_dip_edit_session_preview_value(
    const snt_dip_edit_session* session,
    uint64_t target,
    const char* value,
    const snt_dip_value_edit_policy* policy,
    snt_dip_preview_result** result,
    snt_dip_error* error
) {
    if (result)
        *result = nullptr;
    return node_call(error, [&] {
        if (!session || !value || !result)
            throw std::invalid_argument("Session, value and preview output are required");
        *result = new snt_dip_preview_result(session->session.preview_value(target, value, policy_value(policy)));
    });
}
int snt_dip_edit_session_save_value(
    snt_dip_edit_session* session,
    uint64_t target,
    const char* value,
    const snt_dip_value_edit_policy* policy,
    snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!session || !value)
            throw std::invalid_argument("Session and value are required");
        session->session.save_value(target, value, policy_value(policy));
    });
}
int snt_dip_preview_result_baseline_valid(const snt_dip_preview_result* result) {
    return result && result->preview.baseline_valid;
}
int snt_dip_preview_result_candidate_valid(const snt_dip_preview_result* result) {
    return result && result->preview.candidate_valid;
}
size_t snt_dip_preview_result_diagnostic_count(const snt_dip_preview_result* result, int baseline) {
    if (!result)
        return 0;
    return (baseline ? result->preview.baseline_diagnostics : result->preview.candidate_diagnostics).size();
}
int snt_dip_preview_result_diagnostic_get(
    const snt_dip_preview_result* result,
    int baseline,
    size_t index,
    snt_dip_edit_diagnostic* output,
    snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!result || !output)
            throw std::invalid_argument("Preview and diagnostic output are required");
        const auto& diagnostics =
            baseline ? result->preview.baseline_diagnostics : result->preview.candidate_diagnostics;
        if (index >= diagnostics.size())
            throw std::out_of_range("Diagnostic index out of range");
        const auto& d = diagnostics[index];
        *output = {
            static_cast<int>(d.severity),
            d.code.c_str(),
            d.message.c_str(),
            d.details.c_str(),
            d.suggestion.c_str(),
            d.node_path ? d.node_path->c_str() : nullptr,
            d.location ? d.location->source.c_str() : nullptr,
            d.location ? d.location->line : 0,
            d.origin ? d.origin->source.c_str() : nullptr,
            d.origin ? d.origin->line : 0
        };
    });
}
const snt_dip_comparison* snt_dip_preview_result_comparison(const snt_dip_preview_result* result) {
    return result ? &result->comparison : nullptr;
}
void snt_dip_preview_result_free(snt_dip_preview_result* result) {
    delete result;
}
}
