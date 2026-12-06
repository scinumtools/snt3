#include "dip_parse.h"

#include <iostream>
#include <limits>
#include <map>
#include <snt/api/exceptions.h>
#include <snt/dip/helpers.h>
#include <sstream>

namespace snt::api {

    void DIPParse::argument_functions(const std::vector<std::string>& modules) {
        if (!load_file.empty())
            throw api::ArgumentException(
                "Invalid function modules",
                "DIPH5 snapshots do not evaluate functions.",
                "Enable function modules only for DIPL source or project input.",
                __FILE__,
                __LINE__
            );
        function_modules.insert(function_modules.end(), modules.begin(), modules.end());
    }

    void DIPParse::argument_add(const std::string& add_type, const std::vector<std::string>& add_values) {
        if (!load_file.empty()) {
            throw api::ArgumentException(
                "Conflicting DIP inputs",
                "A DIPH5 input is already configured.",
                "Use either DIPL inputs or a DIPH5 load, not both.",
                __FILE__,
                __LINE__
            );
        }
        if (add_type == "project" && add_values.size() == 1) {
            if (has_model_input) {
                throw api::ArgumentException(
                    "Conflicting DIP inputs",
                    "A DIP project can only be combined with override inputs.",
                    "Use one project or individual model inputs; override_string and override_file may accompany "
                    "either.",
                    __FILE__,
                    __LINE__
                );
            }
            dip.add_project(dip::path_from_utf8(add_values[0]));
            has_project = true;
        } else if (has_project && add_type != "override_string" && add_type != "override_file") {
            throw api::ArgumentException(
                "Conflicting DIP inputs",
                "A DIP project is already configured.",
                "Use one project or individual model inputs; override_string and override_file may accompany either.",
                __FILE__,
                __LINE__
            );
        } else if (add_type == "file" && add_values.size() == 1) {
            dip.add_file(dip::path_from_utf8(add_values[0]));
        } else if (add_type == "string" && add_values.size() == 1) {
            dip.add_string(add_values[0]);
        } else if (add_type == "override_string" && add_values.size() == 1) {
            dip.add_override_string(add_values[0]);
        } else if (add_type == "override_file" && add_values.size() == 1) {
            dip.add_override_file(dip::path_from_utf8(add_values[0]));
        } else if (add_type == "schema_string" && add_values.size() == 2) {
            dip.add_schema_string(add_values[0], add_values[1]);
        } else if (add_type == "schema_file" && add_values.size() == 2) {
            dip.add_schema_file(add_values[0], dip::path_from_utf8(add_values[1]));
        } else if (add_type == "source" && add_values.size() == 2) {
            dip.add_source(add_values[0], add_values[1]);
        } else if (add_type == "unit" && add_values.size() == 2) {
            dip.add_unit(add_values[0], add_values[1]);
        } else {
            throw api::ArgumentException(
                "Invalid add argument",
                "The input type `" + add_type + "` was not recognized or has an invalid number of values.",
                "Use `project`, `file`, `string`, `override_string`, or `override_file` with one value, or `source`, "
                "`unit`, `schema_string`, or `schema_file` with two values.",
                __FILE__,
                __LINE__
            );
        }
        has_input = true;
        if (add_type != "override_string" && add_type != "override_file")
            has_model_input = true;
    }

    void DIPParse::argument_load(const std::string& file) {
        if (!function_modules.empty())
            throw api::ArgumentException(
                "Invalid function modules",
                "Function modules are configured for DIPL input.",
                "Use DIPL input or omit function modules when loading a snapshot.",
                __FILE__,
                __LINE__
            );
        if (has_input) {
            throw api::ArgumentException(
                "Conflicting DIP inputs",
                "DIPL inputs are already configured.",
                "Use either DIPL inputs or a DIPH5 load, not both.",
                __FILE__,
                __LINE__
            );
        }
        if (file.empty()) {
            throw api::ArgumentException(
                "Invalid load path", "The file path is empty.", "Provide a DIPH5 input file path.", __FILE__, __LINE__
            );
        }
        load_file = file;
    }

    void DIPParse::argument_save(const std::string& file) {
        if (file.empty()) {
            throw api::ArgumentException(
                "Invalid save path", "The file path is empty.", "Provide a DIPH5 output file path.", __FILE__, __LINE__
            );
        }
        save_file = file;
    }

    void DIPParse::argument_record_dependency_graph(bool enabled) {
        record_dependency_graph_ = enabled;
    }

    void DIPParse::argument_generate(const std::string& format, const std::string& file) {
        if (file.empty()) {
            throw api::ArgumentException(
                "Invalid generate path", "The file path is empty.", "Provide an output file path.", __FILE__, __LINE__
            );
        }
        const std::map<std::string, dip::ExportFormat> formats = {
            {"cpp", dip::ExportFormat::CPP},
            {"c", dip::ExportFormat::C},
            {"fortran", dip::ExportFormat::FORTRAN},
            {"rust", dip::ExportFormat::RUST},
            {"julia", dip::ExportFormat::JULIA},
            {"json", dip::ExportFormat::JSON},
            {"json-metadata", dip::ExportFormat::JSON_METADATA},
            {"yaml", dip::ExportFormat::YAML}
        };
        const auto selected = formats.find(format);
        if (selected == formats.end()) {
            throw api::ArgumentException(
                "Invalid export format",
                "Unknown static export format: " + format,
                "Use cpp, c, fortran, rust, julia, json, json-metadata, or yaml.",
                __FILE__,
                __LINE__
            );
        }
        generate_format = selected->second;
        generate_file = file;
    }

    void DIPParse::argument_request(const std::string& path) {
        request = (!path.empty() && path.front() == '?') ? path.substr(1) : path;
    }

    void DIPParse::argument_tags(const std::vector<std::string>& list) {
        tags = list;
    }

    void DIPParse::argument_print() {
        print = PrintOptions::ALL;
    }

    void DIPParse::argument_value(const std::string& type) {
        if (type != "" && type != "bool" && type != "integer" && type != "float" && type != "string") {
            throw api::ArgumentException(
                "Invalid scalar type",
                "Unknown type: " + type,
                "Use bool, integer, float, or string.",
                __FILE__,
                __LINE__
            );
        }
        print = PrintOptions::VALUE;
        value_type = type;
    }

    dip::Environment DIPParse::evaluate(bool record_dependency_graph) {
        dip::Environment env;
        for (const auto& module : function_modules)
            dip.load_functions(module);
        if (load_file.empty())
            env = dip.parse(record_dependency_graph);
        else
            env.load(dip::path_from_utf8(load_file));
        return env;
    }

    std::string DIPParse::execute() {
        if (record_dependency_graph_ && !load_file.empty()) {
            throw api::ArgumentException(
                "Invalid graph recording option",
                "Graph recording requires DIPL input.",
                "Remove --load or disable graph recording.",
                __FILE__,
                __LINE__
            );
        }
        dip::Environment env = evaluate(record_dependency_graph_);

        // request nodes
        dip::ValueNode::ListType vnodes;
        if (request.empty()) {
            vnodes = env.request_group("?", dip::RequestType::Reference, tags);
        } else {
            vnodes = env.request_group("?" + request, dip::RequestType::Reference, tags);
        }

        // print if required
        std::stringstream ss;
        if (print == PrintOptions::VALUE) {
            if (request.empty() || vnodes.size() != 1) {
                throw api::ArgumentException(
                    "Invalid scalar request",
                    "Request: " + request,
                    "Select exactly one scalar value with --request.",
                    __FILE__,
                    __LINE__
                );
            }
            const auto& node = vnodes.front();
            if (!node->value || !node->dimension.empty() || node->value->get_size() != 1 || node->units) {
                throw api::ArgumentException(
                    "Invalid scalar value",
                    "Request: " + request,
                    "Scalar output requires a defined value without arrays or units.",
                    __FILE__,
                    __LINE__
                );
            }
            const std::map<std::string, dip::NodeDtype> types = {
                {"bool", dip::NodeDtype::Boolean},
                {"integer", dip::NodeDtype::Integer},
                {"float", dip::NodeDtype::Float},
                {"string", dip::NodeDtype::String}
            };
            if (!value_type.empty() && node->dtype != types.at(value_type)) {
                throw api::ArgumentException(
                    "Scalar type mismatch",
                    "Request: " + request,
                    "Expected a DIPL " + value_type + " value.",
                    __FILE__,
                    __LINE__
                );
            }
            core::StringFormatType format;
            format.stringQuotes = false;
            format.valuePrecision = std::numeric_limits<double>::max_digits10;
            ss << node->value->to_string(format) << '\n';
        }
        if (print == PrintOptions::ALL) {
            for (const auto& node : vnodes) {
                ss << node->path.name << " = " << node->to_string() << '\n';
            }
        }
        if (!save_file.empty()) {
            env.save(dip::path_from_utf8(save_file));
        }
        if (generate_format)
            env.generate(*generate_format, dip::path_from_utf8(generate_file));
        return ss.str();
    }

} // namespace snt::api
