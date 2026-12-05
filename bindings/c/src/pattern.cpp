#include "../../../src/snt/core/path.h"
#include "dip_internal.h"

#include <memory>
#include <snt/c/pattern.h>
#include <snt/dip/pattern/pattern.h>
#include <stdexcept>
#include <string>
#include <utility>

struct snt_dip_pattern_extractor {
    snt::dip::pattern::Extractor command;
};
struct snt_dip_pattern {
    std::string dipl, format, source;
};

using namespace snt::c::dip_detail;
extern "C" {
void snt_dip_pattern_options_default(snt_dip_pattern_options* result) {
    if (!result)
        return;
    const snt::dip::pattern::Options value;
    *result = {
        value.include_dataset_values,
        value.include_attributes,
        value.include_attribute_values,
        value.include_dimensions,
        value.include_unlimited_dimensions,
        value.max_dataset_values,
        value.max_attribute_values,
        value.max_objects,
        value.max_depth,
        value.max_bytes
    };
}
int snt_dip_pattern_extractor_create(const char* input, snt_dip_pattern_extractor** output, snt_dip_error* error) {
    if (output)
        *output = nullptr;
    return node_call(error, [&] {
        if (!input || !output)
            throw std::invalid_argument("Input path and extractor output are required");
        auto result = std::make_unique<snt_dip_pattern_extractor>(
            snt_dip_pattern_extractor{snt::dip::pattern::Extractor(snt::core::path_from_utf8(input))}
        );
        *output = result.release();
    });
}
int snt_dip_pattern_extractor_argument_format(
    snt_dip_pattern_extractor* command, const char* format, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!command || !format)
            throw std::invalid_argument("Extractor and format are required");
        command->command.argument_format(format);
    });
}
int snt_dip_pattern_extractor_argument_options(
    snt_dip_pattern_extractor* command, const snt_dip_pattern_options* options, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!command || !options)
            throw std::invalid_argument("Extractor and options are required");
        snt::dip::pattern::Options value;
        value.include_dataset_values = options->include_dataset_values != 0;
        value.include_attributes = options->include_attributes != 0;
        value.include_attribute_values = options->include_attribute_values != 0;
        value.include_dimensions = options->include_dimensions != 0;
        value.include_unlimited_dimensions = options->include_unlimited_dimensions != 0;
        value.max_dataset_values = options->max_dataset_values;
        value.max_attribute_values = options->max_attribute_values;
        value.max_objects = options->max_objects;
        value.max_depth = options->max_depth;
        value.max_bytes = options->max_bytes;
        command->command.argument_options(value);
    });
}
int snt_dip_pattern_extractor_execute(
    const snt_dip_pattern_extractor* command, snt_dip_pattern** output, snt_dip_error* error
) {
    if (output)
        *output = nullptr;
    return node_call(error, [&] {
        if (!command || !output)
            throw std::invalid_argument("Extractor and pattern output are required");
        const auto pattern = command->command.execute();
        auto result = std::make_unique<snt_dip_pattern>(
            snt_dip_pattern{pattern.to_dipl(), pattern.format, snt::core::path_to_utf8(pattern.source)}
        );
        *output = result.release();
    });
}
int snt_dip_pattern_extractor_formats(
    const snt_dip_pattern_extractor* command, char* buffer, size_t capacity, size_t* required, snt_dip_error* error
) {
    try {
        if (!command)
            throw std::invalid_argument("Extractor is required");
        std::string result;
        for (const auto& format : command->command.formats())
            result += format + '\n';
        return copy_string(result, buffer, capacity, required, error);
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}
void snt_dip_pattern_extractor_free(snt_dip_pattern_extractor* command) {
    delete command;
}
const char* snt_dip_pattern_to_dipl(const snt_dip_pattern* pattern) {
    return pattern ? pattern->dipl.c_str() : nullptr;
}
const char* snt_dip_pattern_format(const snt_dip_pattern* pattern) {
    return pattern ? pattern->format.c_str() : nullptr;
}
const char* snt_dip_pattern_source(const snt_dip_pattern* pattern) {
    return pattern ? pattern->source.c_str() : nullptr;
}
void snt_dip_pattern_free(snt_dip_pattern* pattern) {
    delete pattern;
}
}
