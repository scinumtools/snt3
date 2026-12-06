#include "node_table.h"

#include "../parsers.h"
#include "node_deferred.h"

#include <snt/dip/environment.h>
#include <snt/dip/exceptions.h>
#include <stdexcept>

namespace snt::dip {

    BaseNode::PointerType TableNode::is_node(Parser& parser) {
        if (parser.dtype_raw[1] == "table") {
            parser.part_dimension();
            if (parser.part_equal(false))
                parser.part_value();
            parser.part_units();
            parser.part_comment();
            return std::make_shared<TableNode>(parser);
        }
        return nullptr;
    }

    inline BaseNode::ListType parse_nodes(
        const std::string& value_raw, const std::string& source_name, ValueMetadata& metadata, const char delimiter
    ) {
        std::queue<Line> lines;
        parse_lines(lines, value_raw, source_name);
        return parse_table_nodes(lines, metadata, delimiter);
    }

    BaseNode::ListType TableNode::parse(Environment& env) {
        std::string source_name = line.source.name + "_" + std::string(TABLE_SOURCE);
        BaseNode::ListType nodes;
        ValueMetadata header_metadata;
        switch (value_origin) {
        case ValueOrigin::Function: {
            ValueNode::ListType vnodes = env.request_group(
                value_raw.at(0), RequestType::Function, {}, {}, env.hierarchy.get_current_path(indent, path.name)
            );
            for (const auto& node : vnodes) {
                node->line = line;
                nodes.push_back(node);
            }
            break;
        }
        case ValueOrigin::Reference: {
            ValueNode::ListType vnodes = env.request_group(value_raw.at(0), RequestType::Reference);
            for (const auto& node : vnodes)
                nodes.push_back(node);
            break;
        }
        case ValueOrigin::ReferenceRaw:
            nodes = parse_nodes(env.request_code(value_raw.at(0)), source_name, header_metadata, delimiter);
            break;
        case ValueOrigin::String:
            nodes = parse_nodes(value_raw.at(0), source_name, header_metadata, delimiter);
            break;
        case ValueOrigin::Empty: {
            // if value is empty, we have to defer this node until its value will be defined
            DeferredNode::PointerType node = std::make_shared<DeferredNode>(shared_from_this());
            nodes.push_back(node);
            return nodes;
        }
        default:
            throw dip::SyntaxException(
                "Invalid table node origin",
                "The node has an unsupported value origin.",
                "Use a function, reference, string, or empty value origin.",
                __FILE__,
                __LINE__,
                line
            );
        }
        metadata.merge_explicit(header_metadata);
        const std::string full_name = env.hierarchy.get_current_path(indent, path.name).name;
        if (!metadata.present.empty())
            env.hierarchy.merge_metadata(full_name, metadata);
        env.record_declaration(full_name, line);
        env.record_block_input(*this, *this, full_name, delimiter);
        // we have to check if a deferred table node is already in the node list
        for (size_t i = 0; i < env.nodes.size(); i++) {
            auto node = env.nodes.at(i);
            if (node->dtype != NodeDtype::Deferred)
                continue;
            // if yes, erase it
            auto dnode = std::dynamic_pointer_cast<DeferredNode>(node);
            if (dnode && dnode->path.name == full_name) {
                env.nodes.erase(i);
                break;
            }
        }
        // update node settings
        size_t column_index = 0;
        for (const auto& node : nodes) {
            size_t size = node->value_raw.size();
            node->indent += indent;
            node->path.name = path.name + std::string(1, SIGN_SEPARATOR) + node->path.name;
            if (auto column = std::dynamic_pointer_cast<ValueNode>(node)) {
                column->table_path = full_name;
                column->table_column_index = column_index;
            }
            ++column_index;
            node->path.collections.insert(
                node->path.collections.begin(), path.collections.begin(), path.collections.end()
            );
            node->value_shape = {size};
            if (node->dimension.empty())
                node->dimension = {{size, size}};
        }
        return nodes;
    }

    BaseNode::PointerType TableNode::clone(const Path& pth, std::optional<size_t> indent) const {
        auto copy = std::make_shared<TableNode>(*this);
        copy->path = pth;
        if (indent)
            copy->indent = *indent;
        return copy;
    }

    bool TableNode::set_property(PropertyType property, val::Array::StringType& values, std::string& units) {
        if (property == PropertyType::Delimiter && !values.empty() && !values[0].empty()) {
            delimiter = values[0][0];
            return true;
        }
        return BaseNode::set_property(property, values, units);
    }

} // namespace snt::dip
