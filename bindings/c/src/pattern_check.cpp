#include "../../../src/snt/core/path.h"
#include "dip_internal.h"

#include <memory>
#include <snt/c/pattern.h>
#include <snt/dip/pattern/pattern.h>
#include <stdexcept>
#include <string>
#include <utility>

struct snt_dip_pattern_checker {
    snt::dip::pattern::Checker command;
};
struct snt_dip_pattern_check_result {
    snt::dip::pattern::CheckResult value;
    std::string json;
};
using namespace snt::c::dip_detail;
extern "C" {
int snt_dip_pattern_checker_create(
    const char* input, const char* pattern, snt_dip_pattern_checker** output, snt_dip_error* error
) {
    if (output)
        *output = nullptr;
    return node_call(error, [&] {
        if (!input || !pattern || !output)
            throw std::invalid_argument("Input, pattern and checker output are required");
        auto value = std::make_unique<snt_dip_pattern_checker>(snt_dip_pattern_checker{
            snt::dip::pattern::Checker(snt::core::path_from_utf8(input), snt::core::path_from_utf8(pattern))
        });
        *output = value.release();
    });
}
int snt_dip_pattern_checker_argument_max_differences(
    snt_dip_pattern_checker* command, size_t count, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!command)
            throw std::invalid_argument("Checker is required");
        command->command.argument_max_differences(count);
    });
}
int snt_dip_pattern_checker_argument_options(
    snt_dip_pattern_checker* command, const snt_dip_pattern_options* options, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!command || !options)
            throw std::invalid_argument("Checker and options are required");
        snt::dip::pattern::Options value{
            options->include_dataset_values != 0,
            options->include_attributes != 0,
            options->include_attribute_values != 0,
            options->include_dimensions != 0,
            options->include_unlimited_dimensions != 0,
            options->max_dataset_values,
            options->max_attribute_values,
            options->max_objects,
            options->max_depth,
            options->max_bytes
        };
        command->command.argument_options(value);
    });
}
int snt_dip_pattern_checker_execute(
    const snt_dip_pattern_checker* command, snt_dip_pattern_check_result** output, snt_dip_error* error
) {
    if (output)
        *output = nullptr;
    return node_call(error, [&] {
        if (!command || !output)
            throw std::invalid_argument("Checker and result output are required");
        auto value = std::make_unique<snt_dip_pattern_check_result>();
        value->value = command->command.execute();
        value->json = value->value.to_json();
        *output = value.release();
    });
}
void snt_dip_pattern_checker_free(snt_dip_pattern_checker* command) {
    delete command;
}
int snt_dip_pattern_check_result_matches(const snt_dip_pattern_check_result* result) {
    return result && result->value.matches();
}
int snt_dip_pattern_check_result_truncated(const snt_dip_pattern_check_result* result) {
    return result && result->value.truncated;
}
size_t snt_dip_pattern_check_result_count(const snt_dip_pattern_check_result* result) {
    return result ? result->value.differences.size() : 0;
}
const char* snt_dip_pattern_check_result_to_json(const snt_dip_pattern_check_result* result) {
    return result ? result->json.c_str() : nullptr;
}
int snt_dip_pattern_check_result_get(
    const snt_dip_pattern_check_result* result, size_t index, snt_dip_pattern_difference* output, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!result || !output || index >= result->value.differences.size())
            throw std::invalid_argument("Valid result, index and difference output are required");
        const auto& value = result->value.differences[index];
        *output = {value.path.c_str(), value.category.c_str(), value.message.c_str()};
    });
}
void snt_dip_pattern_check_result_free(snt_dip_pattern_check_result* result) {
    delete result;
}
}
