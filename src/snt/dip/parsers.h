#ifndef DIP_PARSERS_H
#define DIP_PARSERS_H

#include <cstddef>
#include <filesystem>
#include <optional>
#include <queue>
#include <snt/core/diagnostic.h>
#include <snt/dip/lists/list_source.h>
#include <snt/dip/project_bundle.h>
#include <vector>

namespace snt::dip {

    struct FunctionCall {
        std::string name;
        std::vector<std::string> arguments;
        size_t length = 0;
    };

    // Parse a call prefix, leaving any unit/comment suffix to the caller.
    std::optional<FunctionCall> parse_function_call(const std::string& text, const Line& line = {});
    [[noreturn]] void throw_invalid_function_argument(const Line& line);
    ValueNode::PointerType parse_literal_node(const Line& line);

    void check_indent(const BaseNode::PointerType& previous_node, const BaseNode::PointerType& current_node);
    EnvSource parse_source(
        const std::string& source_name,
        const std::filesystem::path& source_file,
        const Source& parent,
        const ProjectFileReader& reader
    );
    std::queue<Line> parse_lines(
        std::queue<Line>& lines, const std::string& source_code, const std::string& source_name
    );
    BaseNode::ListType parse_code_nodes(
        std::queue<Line>& lines,
        std::vector<core::Diagnostic>* diagnostics = nullptr,
        std::size_t max_diagnostics = 100,
        bool retain_value_ranges = false
    );
    BaseNode::ListType parse_table_nodes(
        std::queue<Line>& lines, ValueMetadata& table_metadata, const char delimiter = ' '
    );
    std::string parse_array(
        const std::string& value_string, val::Array::StringType& value_raw, val::Array::ShapeType& value_shape
    );
    void parse_value(std::string value_string, val::Array::StringType& value_raw, val::Array::ShapeType& value_shape);
    void parse_slices(const std::string& value_string, val::Array::RangeType& dimension);

} // namespace snt::dip

#endif // DIP_PARSERS_H
