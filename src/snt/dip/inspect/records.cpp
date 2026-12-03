#include <snt/dip/inspect/inspector.h>

#include <stdexcept>
#include <limits>
#include <unordered_set>

namespace snt::dip {
    namespace {
        void check_field(const std::string& field) {
            if (field.empty() || field.front() == '.' || field.back() == '.' ||
                field.find("..") != std::string::npos || field.find_first_of("[]?") != std::string::npos)
                throw std::invalid_argument("Record fields must be relative named paths: " + field);
            const Path path(field);
            if (path.kind == Path::Kind::Root)
                throw std::invalid_argument("Record fields must be relative named paths: " + field);
        }
    }

    RecordResult Inspector::records(const RecordQuery& query) const {
        if (query.collection.empty())
            throw std::invalid_argument("Specify a collection path.");
        const auto& collection = env_->hierarchy.get_collection(query.collection);
        if (collection.kind != Path::Kind::Map && collection.kind != Path::Kind::List)
            throw std::invalid_argument("Record queries require a map or list collection.");
        for (const auto& field : query.fields)
            check_field(field);
        for (const auto& filter : query.filters)
            check_field(filter.field);

        std::unordered_set<std::string> available;
        for (const auto& node : env_->nodes.get_nodes())
            if (node)
                available.insert(node->path.name);

        RecordResult result;
        for (const auto& key : collection.items) {
            const std::string item_path = query.collection + "[" + key + "]";
            bool matches = true;
            for (const auto& filter : query.filters) {
                const auto path = item_path + "." + filter.field;
                if (!available.count(path)) {
                    matches = false;
                    break;
                }
                const auto value = describe(path, 1);
                if (value.kind != "value" || value.stored_type != "str" || !value.shape.empty() ||
                    !value.value_text || cursor(path).as<std::string>() != filter.value) {
                    matches = false;
                    break;
                }
            }
            if (!matches)
                continue;
            if (result.total++ < query.offset || (query.limit && result.items.size() >= *query.limit))
                continue;
            RecordItem item;
            item.id = key;
            item.path = item_path;
            for (const auto& field : query.fields) {
                RecordField selected;
                selected.name = field;
                const auto path = item_path + "." + field;
                selected.present = available.count(path) != 0;
                if (selected.present)
                    selected.description = describe(path, 1);
                item.fields.push_back(std::move(selected));
            }
            result.items.push_back(std::move(item));
        }
        return result;
    }

    std::string Inspector::records_text(const RecordQuery& query, RecordFormat format, bool header) const {
        if (format != RecordFormat::Tsv && format != RecordFormat::Nul)
            throw std::invalid_argument("Unknown record output format.");
        if (query.fields.empty())
            throw std::invalid_argument("TSV and NUL record output require at least one --field.");
        if (header && format != RecordFormat::Tsv)
            throw std::invalid_argument("Record headers require TSV output.");

        const auto result = records(query);
        std::string output;
        const auto append_cell = [&](const std::string& value) {
            if (format == RecordFormat::Nul) {
                if (value.find('\0') != std::string::npos)
                    throw std::invalid_argument("A record field contains NUL and cannot use NUL-separated output.");
                output += value;
                output += '\0';
            } else {
                for (const char character : value) {
                    switch (character) {
                    case '\\': output += "\\\\"; break;
                    case '\t': output += "\\t"; break;
                    case '\r': output += "\\r"; break;
                    case '\n': output += "\\n"; break;
                    case '\0': output += "\\0"; break;
                    default: output += character;
                    }
                }
            }
        };
        if (header) {
            for (std::size_t index = 0; index < query.fields.size(); ++index) {
                if (index)
                    output += '\t';
                append_cell(query.fields[index]);
            }
            output += '\n';
        }
        for (const auto& item : result.items) {
            for (std::size_t index = 0; index < item.fields.size(); ++index) {
                if (format == RecordFormat::Tsv && index)
                    output += '\t';
                const auto& field = item.fields[index];
                if (!field.present) {
                    append_cell("");
                    continue;
                }
                // Read native values: bounded semantic previews may omit long strings.
                const auto path = item.path + "." + field.name;
                const auto node = env_->get_node(path);
                if (node->dtype == NodeDtype::Link)
                    throw std::invalid_argument("Record text output requires scalar value fields: " + path);
                if (!node->value) {
                    append_cell("");
                    continue;
                }
                if (!node->dimension.empty() || node->value->get_size() != 1)
                    throw std::invalid_argument("Record text output requires scalar value fields: " + path);
                core::StringFormatType cell_format;
                cell_format.stringQuotes = false;
                cell_format.valuePrecision = node->value_dtype == core::DataType::Float128
                                                 ? std::numeric_limits<long double>::max_digits10
                                                 : std::numeric_limits<double>::max_digits10;
                append_cell(node->value->to_string(cell_format));
            }
            if (format == RecordFormat::Tsv)
                output += '\n';
        }
        return output;
    }
}
