#include "node_source.h"

#include "../helpers.h"
#include "../parsers.h"

#include <filesystem>
#include <snt/dip/dip.h>
#include <snt/dip/environment.h>
#include <snt/val/values.h>

namespace snt::dip {

    BaseNode::PointerType SourceNode::is_node(Parser& parser) {
        if (parser.kwd_source()) {
            parser.part_keyword();
            parser.part_equal();
            if (!parser.part_reference())
                parser.part_string();
            parser.part_comment();
            return std::make_shared<SourceNode>(parser);
        }
        return nullptr;
    }

    BaseNode::ListType SourceNode::parse(Environment& env) {
        // TODO: implement import of a source
        std::string source_file = value_raw.at(1);
        if (value_origin == ValueOrigin::Reference) {
            ValueNodeData data = env.request_node_data(value_raw.at(1));
            if (!data.value) {
                throw dip::SyntaxException(
                    "Undefined source reference",
                    "The requested source value reference `" + value_raw.at(1) + "` does not resolve to a value.",
                    "Ensure that the referenced node exists and has a defined scalar string value.",
                    __FILE__,
                    __LINE__,
                    line
                );
            }
            if (data.value->get_dtype() != core::DataType::String || data.value->get_size() != 1) {
                throw dip::SyntaxException(
                    "Invalid source reference value",
                    "A `$source` value reference must resolve to a scalar string value.",
                    "Reference a scalar `str` node containing the source file path.",
                    __FILE__,
                    __LINE__,
                    line
                );
            }
            const auto* source_path = dynamic_cast<const val::ArrayValue<std::string>*>(data.value.get());
            source_file = source_path->get_value(0);
        } else if (value_origin != ValueOrigin::String) {
            throw dip::SyntaxException(
                "Invalid source value reference",
                "A `$source` value injection must reference a node value using a `?` path.",
                "Use a node reference such as `{?source_path}` or provide a quoted source file path.",
                __FILE__,
                __LINE__,
                line
            );
        }
        // A declaration in a file owns its relative paths. Resolve them here
        // before parsing the named source, so nested sources and raw files use
        // the declaring file's directory regardless of the caller's cwd.
        const std::filesystem::path requested = path_from_utf8(source_file);
        if (!requested.empty() && requested.is_relative()) {
            const std::filesystem::path declaring_file = path_from_utf8(env.sources.at(line.source.name).path);
            if (!declaring_file.empty()) {
                const auto base = std::filesystem::absolute(declaring_file).parent_path();
                source_file = path_to_utf8((base / requested).lexically_normal());
            }
        }
        EnvSource senv = parse_source(
            value_raw.at(0), path_from_utf8(source_file), line.source, env.project_file_reader()
        );
        senv.named_source = true;
        env.sources.append(value_raw.at(0), senv);
        return {};
    }

} // namespace snt::dip
