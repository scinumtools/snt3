#include "dip_internal.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>
#include <string>

#include <snt/dip/report/report.h>
#include <snt/dip/functions/hdf5.h>
#include <snt/dip/tools/formatter.h>
#include <snt/dip/nodes/node_boolean.h>
#include <snt/dip/nodes/node_integer.h>
#include <snt/dip/nodes/node_float.h>
#include <snt/dip/nodes/node_string.h>

struct snt_dip_function_context {
    const snt::dip::Environment& environment;
    const snt::dip::FunctionArguments& arguments;
};

struct snt_dip_function_result {
    bool nodes_function;
    bool assigned = false;
    snt::dip::ValueNodeData value;
    snt::dip::ValueNode::ListType nodes;
    std::string message;
};

namespace snt::c::dip_detail {
thread_local std::string last_error;
}

namespace {
using namespace snt::c::dip_detail;

struct CallbackState {
    snt_dip_function_callback callback;
    void* user_data;
    snt_dip_function_destroy destroy = nullptr;
    ~CallbackState() { if (destroy) destroy(user_data); }
};

snt_dip_function_result invoke_callback(
    const CallbackState& callback, const std::string& name, bool nodes,
    const snt::dip::Environment& environment, const snt::dip::FunctionArguments& arguments
) {
    const snt_dip_function_context context{environment, arguments};
    snt_dip_function_result result{nodes};
    last_error.clear();
    const int status = callback.callback(&context, &result, callback.user_data);
    if (status != 0 || !result.message.empty()) {
        const auto message = !result.message.empty() ? result.message :
            (!last_error.empty() ? last_error : "callback returned a nonzero status");
        throw snt::dip::EnvironmentException(
            "Function callback failed", "The function `" + name + "` failed: " + message,
            "Check the callback arguments and implementation.", __FILE__, __LINE__
        );
    }
    if (!nodes && !result.assigned)
        throw std::invalid_argument("value function `" + name + "` did not set a result");
    return result;
}

template <typename T> std::vector<T> callback_values(const void* values, size_t count) {
    if (!count) return {};
    const auto* typed = static_cast<const T*>(values);
    return {typed, typed + count};
}

snt::dip::ValueNodeData callback_value(
    snt_dip_value_type type, const void* values, size_t count, const size_t* shape, size_t rank, const char* units
) {
    if ((count && !values) || (rank && !shape))
        throw std::invalid_argument("value and shape buffers are required for nonzero sizes");
    size_t expected = 1;
    snt::val::Array::ShapeType dimensions;
    for (size_t i = 0; i < rank; ++i) {
        if (shape[i] && expected > std::numeric_limits<size_t>::max() / shape[i])
            throw std::invalid_argument("array shape overflows size_t");
        expected *= shape[i];
        dimensions.push_back(shape[i]);
    }
    if (expected != count)
        throw std::invalid_argument("value count does not match the result shape");
    if (!rank) dimensions = {1};
    snt::dip::ValueNodeData result;
    switch (type) {
    case SNT_DIP_VALUE_BOOL: {
        std::vector<bool> booleans;
        for (auto value : callback_values<int>(values, count)) booleans.push_back(value != 0);
        result.value = std::make_unique<snt::val::ArrayValueBool>(booleans, dimensions);
        break;
    }
    case SNT_DIP_VALUE_INT64:
        result.value = std::make_unique<snt::val::ArrayValueInt64>(callback_values<int64_t>(values, count), dimensions);
        break;
    case SNT_DIP_VALUE_UINT64:
        result.value = std::make_unique<snt::val::ArrayValueUint64>(callback_values<uint64_t>(values, count), dimensions);
        break;
    case SNT_DIP_VALUE_FLOAT64:
        result.value = std::make_unique<snt::val::ArrayValueFloat64>(callback_values<double>(values, count), dimensions);
        break;
    case SNT_DIP_VALUE_STRING: {
        std::vector<std::string> strings;
        for (auto value : callback_values<const char*>(values, count)) {
            if (!value) throw std::invalid_argument("string elements must not be NULL");
            strings.emplace_back(value);
        }
        result.value = std::make_unique<snt::val::ArrayValueStr>(strings, dimensions);
        break;
    }
    default: throw std::invalid_argument("unsupported callback result type");
    }
    if (units && *units) {
        if (type == SNT_DIP_VALUE_BOOL || type == SNT_DIP_VALUE_STRING)
            throw std::invalid_argument("only numerical callback results support units");
        result.units = snt::puq::Quantity(units);
    }
    return result;
}

snt::dip::ValueNode::PointerType callback_node(const char* path, snt::dip::ValueNodeData data, size_t rank) {
    if (!path || !*path) throw std::invalid_argument("a nonempty result node path is required");
    const snt::dip::Path name(path);
    snt::dip::ValueNode::PointerType node;
    switch (data.value->get_dtype()) {
    case snt::core::DataType::Boolean:
        node = std::make_shared<snt::dip::BooleanNode>(name, std::move(data.value)); break;
    case snt::core::DataType::String:
        node = std::make_shared<snt::dip::StringNode>(name, std::move(data.value)); break;
    case snt::core::DataType::Float64:
        node = std::make_shared<snt::dip::FloatNode>(name, std::move(data.value), data.units); break;
    default:
        node = std::make_shared<snt::dip::IntegerNode>(name, std::move(data.value), data.units); break;
    }
    if (rank) {
        node->value_shape = node->value->get_shape();
        node->dimension.clear();
        for (auto size : node->value_shape) node->dimension.push_back({size, size});
    }
    return node;
}

snt::dip::ExportFormat export_format(snt_dip_export_format format) {
    switch (format) {
    case SNT_DIP_EXPORT_CPP:
        return snt::dip::ExportFormat::CPP;
    case SNT_DIP_EXPORT_C:
        return snt::dip::ExportFormat::C;
    case SNT_DIP_EXPORT_FORTRAN:
        return snt::dip::ExportFormat::FORTRAN;
    case SNT_DIP_EXPORT_RUST:
        return snt::dip::ExportFormat::RUST;
    case SNT_DIP_EXPORT_R:
        return snt::dip::ExportFormat::R;
    case SNT_DIP_EXPORT_JULIA:
        return snt::dip::ExportFormat::JULIA;
    case SNT_DIP_EXPORT_JSON:
        return snt::dip::ExportFormat::JSON;
    case SNT_DIP_EXPORT_TOML:
        return snt::dip::ExportFormat::TOML;
    case SNT_DIP_EXPORT_YAML:
        return snt::dip::ExportFormat::YAML;
    default:
        throw std::invalid_argument("invalid DIP output format");
    }
}

snt::dip::report::ReportFormat report_format(snt_dip_report_format format) {
    switch (format) {
    case SNT_DIP_REPORT_TEX: return snt::dip::report::ReportFormat::Tex;
    case SNT_DIP_REPORT_PDF: return snt::dip::report::ReportFormat::Pdf;
    case SNT_DIP_REPORT_MD: return snt::dip::report::ReportFormat::Markdown;
    case SNT_DIP_REPORT_RST: return snt::dip::report::ReportFormat::Rst;
    case SNT_DIP_REPORT_HTML: return snt::dip::report::ReportFormat::Html;
    case SNT_DIP_REPORT_TYP: return snt::dip::report::ReportFormat::Typst;
    case SNT_DIP_REPORT_TXT: return snt::dip::report::ReportFormat::Text;
    case SNT_DIP_REPORT_JSON: return snt::dip::report::ReportFormat::Json;
    default: throw std::invalid_argument("invalid DIP report format");
    }
}

std::string format_dip_file(const char* path) {
    const std::filesystem::path input = std::filesystem::u8path(path);
    std::ifstream stream(input, std::ios::binary);
    if (!stream)
        throw std::runtime_error("Cannot read DIPL file: " + std::string(path));
    const std::string source(std::istreambuf_iterator<char>{stream}, std::istreambuf_iterator<char>{});
    snt::dip::tools::FormatOptions options;
    if (const auto manifest = snt::dip::nearest_project_manifest(input)) {
        const auto project = snt::dip::parse_project_manifest(*manifest);
        options.blank_lines_between_nodes = project["format.blank_lines_between_nodes"].as<int>();
        options.final_newline = project["format.final_newline"].as<bool>();
    }
    return snt::dip::tools::format(source, options);
}

std::filesystem::path path_from_utf8(const char* path) {
    return std::filesystem::u8path(path);
}
} // namespace

extern "C" int snt_dip_parser_create(snt_dip** result, snt_dip_error* error) {
    try {
        if (!result)
            throw std::invalid_argument("output is required");
        *result = new snt_dip;
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_parser_load_functions(snt_dip* dip, const char* module, snt_dip_error* error) {
    return node_call(error, [&] {
        if (!dip || dip->parsed || !module)
            throw std::invalid_argument("unparsed DIP and module name are required");
        if (std::strcmp(module, "hdf5") == 0)
            snt::dip::hdf5::enable_function_module();
        dip->parser.load_functions(module);
    });
}

extern "C" int snt_dip_parser_add_function_value(
    snt_dip* dip, const char* name, snt_dip_function_callback callback,
    void* user_data, snt_dip_function_destroy destroy, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!dip || dip->parsed || !name || !*name || !callback)
            throw std::invalid_argument("unparsed DIP, nonempty name, and callback are required");
        auto state = std::make_shared<CallbackState>();
        state->callback = callback;
        state->user_data = user_data;
        dip->parser.add_function_value(name, [state, name = std::string(name)](
            const snt::dip::Environment& env, const snt::dip::FunctionArguments& args
        ) { return invoke_callback(*state, name, false, env, args).value; });
        state->destroy = destroy;
    });
}

extern "C" int snt_dip_parser_add_function_nodes(
    snt_dip* dip, const char* name, snt_dip_function_callback callback,
    void* user_data, snt_dip_function_destroy destroy, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!dip || dip->parsed || !name || !*name || !callback)
            throw std::invalid_argument("unparsed DIP, nonempty name, and callback are required");
        auto state = std::make_shared<CallbackState>();
        state->callback = callback;
        state->user_data = user_data;
        dip->parser.add_function_nodes(name, [state, name = std::string(name)](
            const snt::dip::Environment& env, const snt::dip::FunctionArguments& args
        ) { return invoke_callback(*state, name, true, env, args).nodes; });
        state->destroy = destroy;
    });
}

extern "C" size_t snt_dip_function_argument_count(const snt_dip_function_context* context) {
    return context ? context->arguments.size() : 0;
}

extern "C" int snt_dip_function_argument(
    const snt_dip_function_context* context, size_t index, snt_dip_node** result, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!context || !result) throw std::invalid_argument("context and node output are required");
        *result = nullptr;
        *result = snapshot_node(context->arguments.at(index)).release();
    });
}

extern "C" int snt_dip_function_get_node(
    const snt_dip_function_context* context, const char* path, snt_dip_node** result, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!context || !path || !result) throw std::invalid_argument("context, path and node output are required");
        *result = nullptr;
        const auto node = context->environment.get_node(path);
        node->validate_definition();
        (void)context->environment.request_node_data("?" + std::string(path));
        *result = snapshot_node(node).release();
    });
}

extern "C" int snt_dip_function_result_set_value(
    snt_dip_function_result* result, snt_dip_value_type type, const void* values, size_t count,
    const size_t* shape, size_t rank, const char* units, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!result || result->nodes_function) throw std::invalid_argument("a value-function result is required");
        result->value = callback_value(type, values, count, shape, rank, units);
        result->assigned = true;
    });
}

extern "C" int snt_dip_function_result_set_value_from_node(
    snt_dip_function_result* result, const snt_dip_node* node, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!result || result->nodes_function) throw std::invalid_argument("a value-function result is required");
        const auto current = cursor(node);
        result->value = {current.get_value(), current.get_units()};
        result->assigned = true;
    });
}

extern "C" int snt_dip_function_result_add_node(
    snt_dip_function_result* result, const char* path, snt_dip_value_type type, const void* values, size_t count,
    const size_t* shape, size_t rank, const char* units, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!result || !result->nodes_function) throw std::invalid_argument("a node-function result is required");
        result->nodes.push_back(callback_node(path, callback_value(type, values, count, shape, rank, units), rank));
    });
}

extern "C" int snt_dip_function_result_add_node_from_node(
    snt_dip_function_result* result, const char* path, const snt_dip_node* node, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!result || !result->nodes_function || !path || !*path)
            throw std::invalid_argument("node-function result and nonempty path are required");
        const auto original = cursor(node).get_node();
        auto copy = std::dynamic_pointer_cast<snt::dip::ValueNode>(original->clone(snt::dip::Path(path), 0));
        copy->value_dtype = original->value_dtype;
        result->nodes.push_back(std::move(copy));
    });
}

extern "C" int snt_dip_function_result_set_error(
    snt_dip_function_result* result, const char* message, snt_dip_error* error
) {
    return node_call(error, [&] {
        if (!result || !message) throw std::invalid_argument("result and error message are required");
        result->message = message;
    });
}

extern "C" int snt_dip_parser_add_string(snt_dip* dip, const char* source, snt_dip_error* error) {
    try {
        if (!dip || !source)
            throw std::invalid_argument("DIP and source text are required");
        dip->parser.add_string(source);
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_parser_add_source(snt_dip* dip, const char* name, const char* path, snt_dip_error* error) {
    return node_call(error, [&] {
        if (!dip || dip->parsed || !name || !path) throw std::invalid_argument("unparsed DIP, name, and source path are required");
        dip->parser.add_source(name, path);
    });
}

extern "C" int snt_dip_parser_add_unit(snt_dip* dip, const char* name, const char* expression, snt_dip_error* error) {
    return node_call(error, [&] {
        if (!dip || dip->parsed || !name || !expression) throw std::invalid_argument("unparsed DIP, name, and unit expression are required");
        dip->parser.add_unit(name, expression);
    });
}

extern "C" int snt_dip_parser_add_file(snt_dip* dip, const char* path, snt_dip_error* error) {
    try {
        if (!dip || !path)
            throw std::invalid_argument("DIP and filename are required");
        dip->parser.add_file(path_from_utf8(path));
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_parser_add_override_string(snt_dip* dip, const char* source, snt_dip_error* error) {
    try {
        if (!dip || !source)
            throw std::invalid_argument("DIP and override text are required");
        dip->parser.add_override_string(source);
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_parser_add_override_file(snt_dip* dip, const char* path, snt_dip_error* error) {
    try {
        if (!dip || !path)
            throw std::invalid_argument("DIP and override file path are required");
        dip->parser.add_override_file(path_from_utf8(path));
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_parser_is_overridden(
    const snt_dip* dip, const char* path, int* result, snt_dip_error* error
) {
    try {
        if (!dip || !dip->parsed || !path || !result)
            throw std::invalid_argument("parsed DIP, path, and output are required");
        *result = dip->env.get_node(path)->override ? 1 : 0;
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_parser_add_project(snt_dip* dip, const char* path, snt_dip_error* error) {
    try {
        if (!dip || !path)
            throw std::invalid_argument("DIP and project filename are required");
        dip->parser.add_project(path_from_utf8(path));
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_format_source(
    const char* source, const snt_dip_format_options* options,
    char* buffer, size_t capacity, size_t* required, snt_dip_error* error
) {
    try {
        if (!source)
            throw std::invalid_argument("DIPL source is required");
        snt::dip::tools::FormatOptions format_options;
        if (options) {
            format_options.blank_lines_between_nodes = options->blank_lines_between_nodes;
            format_options.final_newline = options->final_newline != 0;
        }
        return copy_string(snt::dip::tools::format(source, format_options), buffer, capacity, required, error);
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_format_file(
    const char* path, char* buffer, size_t capacity, size_t* required, snt_dip_error* error
) {
    try {
        if (!path || !*path)
            throw std::invalid_argument("DIPL filename is required");
        return copy_string(format_dip_file(path), buffer, capacity, required, error);
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_parser_parse(snt_dip* dip, snt_dip_error* error) {
    return snt_dip_parser_parse_with_graph(dip, 0, error);
}

extern "C" int snt_dip_parser_parse_with_graph(snt_dip* dip, int record_dependency_graph, snt_dip_error* error) {
    try {
        if (!dip)
            throw std::invalid_argument("DIP is required");
        dip->env = dip->parser.parse(record_dependency_graph != 0);
        dip->parsed = true;
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_parser_get(
    const snt_dip* dip, const char* path, char* buffer, size_t capacity, snt_dip_error* error
) {
    try {
        if (!dip || !dip->parsed || !path || !buffer || !capacity)
            throw std::invalid_argument("parsed DIP, path, buffer, and capacity are required");
        auto value = dip->env.request_node_data(std::string("?") + path);
        if (!value.value)
            throw std::runtime_error("DIPL path has no value");
        auto output = value.value->to_string();
        if (output.size() + 1 > capacity)
            throw std::invalid_argument("output buffer is too small");
        std::memcpy(buffer, output.c_str(), output.size() + 1);
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_environment_load(snt_dip* dip, const char* path, snt_dip_error* error) {
    try {
        if (!dip || !path)
            throw std::invalid_argument("DIP and filename are required");
        dip->env.load(path_from_utf8(path));
        dip->parsed = true;
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_environment_save(snt_dip* dip, const char* path, snt_dip_error* error) {
    try {
        if (!dip || !path)
            throw std::invalid_argument("DIP and filename are required");
        dip->env.save(path_from_utf8(path));
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_environment_get_source_count(const snt_dip* dip, size_t* result, snt_dip_error* error) {
    try {
        if (!dip || !dip->parsed || !result)
            throw std::invalid_argument("parsed DIP and result pointer are required");
        *result = dip->env.get_source_manifest().size();
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_environment_get_source_path(
    const snt_dip* dip, size_t index, char* buffer, size_t capacity, size_t* required, snt_dip_error* error
) {
    try {
        if (!dip || !dip->parsed)
            throw std::invalid_argument("parsed DIP is required");
        const auto manifest = dip->env.get_source_manifest();
        if (index >= manifest.size())
            throw std::out_of_range("source index out of range");
        return copy_string(manifest[index].path, buffer, capacity, required, error);
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_environment_get_source_name(
    const snt_dip* dip, size_t index, char* buffer, size_t capacity, size_t* required, snt_dip_error* error
) {
    try {
        if (!dip || !dip->parsed)
            throw std::invalid_argument("parsed DIP is required");
        const auto manifest = dip->env.get_source_manifest();
        if (index >= manifest.size())
            throw std::out_of_range("source index out of range");
        return copy_string(manifest[index].name, buffer, capacity, required, error);
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_environment_generate(
    snt_dip* dip, snt_dip_export_format format, const char* path, snt_dip_error* error
) {
    try {
        if (!dip || !path)
            throw std::invalid_argument("DIP and filename are required");
        dip->env.generate(export_format(format), path_from_utf8(path));
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_environment_generate_report(
    snt_dip* dip, snt_dip_report_format format, const char* path,
    const char* input_label, const char* intro_file, const char* tex_compiler,
    snt_dip_error* error
) {
    const snt_dip_report_options options{input_label, intro_file, tex_compiler, nullptr, nullptr, nullptr, nullptr};
    return snt_dip_environment_generate_report_with_options(dip, format, path, &options, error);
}

extern "C" int snt_dip_environment_generate_report_with_options(
    snt_dip* dip, snt_dip_report_format format, const char* path,
    const snt_dip_report_options* cover, snt_dip_error* error
) {
    try {
        if (!dip || !dip->parsed || !path || !*path)
            throw std::invalid_argument("parsed DIP and output path are required");
        snt::dip::report::ReportOptions options;
        if (cover) {
            if (cover->input_label) options.input_label = cover->input_label;
            if (cover->intro_file) options.introduction_file = path_from_utf8(cover->intro_file);
            if (cover->tex_compiler) options.tex_compiler = cover->tex_compiler;
            if (cover->title) options.title = cover->title;
            if (cover->author) options.author = cover->author;
            if (cover->date) options.date = cover->date;
            if (cover->version) options.version = cover->version;
        }
        snt::dip::report::generate(
            dip->env, report_format(format), path_from_utf8(path), options
        );
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" void snt_dip_parser_free(snt_dip* dip) {
    delete dip;
}

extern "C" int snt_dip_parser_add_schema_string(snt_dip* dip, const char* name, const char* source, snt_dip_error* error) {
    try {
        if (!dip || !name || !source)
            throw std::invalid_argument("DIP, schema name, and schema input are required");
        dip->parser.add_schema_string(name, source);
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}

extern "C" int snt_dip_parser_add_schema_file(snt_dip* dip, const char* name, const char* path, snt_dip_error* error) {
    try {
        if (!dip || !name || !path)
            throw std::invalid_argument("DIP, schema name, and schema input are required");
        dip->parser.add_schema_file(name, path_from_utf8(path));
        ok(error);
        return 0;
    } catch (const std::exception& exception) {
        return fail(error, exception);
    }
}
