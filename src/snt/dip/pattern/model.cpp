#include "../input/utf8.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <ostream>
#include <set>
#include <snt/core/path.h>
#include <snt/dip/pattern/pattern.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <vector>

namespace snt::dip::pattern {
    namespace {
        std::string quote(const std::string& value) {
            if (!valid_utf8(value))
                throw std::invalid_argument("Data patterns require UTF-8 strings and object names");
            std::ostringstream out;
            out << '"';
            for (const unsigned char c : value) {
                switch (c) {
                case '"':
                    out << "\\\"";
                    break;
                case '\\':
                    out << "\\\\";
                    break;
                case '\n':
                    out << "\\n";
                    break;
                case '\r':
                    out << "\\r";
                    break;
                case '\t':
                    out << "\\t";
                    break;
                default:
                    if (c < 32 || c == 127)
                        out << "\\u" << std::hex << std::setfill('0') << std::setw(4) << unsigned(c) << std::dec;
                    else
                        out << char(c);
                }
            }
            out << '"';
            return out.str();
        }

        std::string name(const std::string& value) {
            quote(value); // Validate UTF-8 before encoding arbitrary native names.
            const auto legal = [](unsigned char c) {
                return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' ||
                       c == '-';
            };
            if (!value.empty() && value.front() != '-' && value.rfind("__", 0) != 0 &&
                std::all_of(value.begin(), value.end(), legal))
                return value;
            std::ostringstream out;
            out << "__enc_" << std::hex << std::uppercase << std::setfill('0');
            for (const unsigned char c : value)
                out << std::setw(2) << unsigned(c);
            return out.str();
        }

        std::string literal(const Value& value) {
            return std::visit(
                [](const auto& item) -> std::string {
                    using T = std::decay_t<decltype(item)>;
                    if constexpr (std::is_same_v<T, std::string>)
                        return quote(item);
                    else if constexpr (std::is_same_v<T, bool>)
                        return item ? "true" : "false";
                    else {
                        std::ostringstream out;
                        out.imbue(std::locale::classic());
                        if constexpr (std::is_floating_point_v<T>) {
                            if (std::isnan(item))
                                return "NaN";
                            if (std::isinf(item))
                                return item < 0 ? "-inf" : "inf";
                            out << std::setprecision(std::numeric_limits<T>::max_digits10);
                        }
                        out << item;
                        return out.str();
                    }
                },
                value
            );
        }

        std::vector<std::string> matching_flags(const Flags& flags) {
            std::vector<std::string> result;
            if (flags.optional)
                result.push_back("optional");
            if (flags.required)
                result.push_back("required");
            if (flags.allow_extra)
                result.push_back("allow-extra");
            if (flags.ignore_value)
                result.push_back("ignore-value");
            if (flags.ignore_attributes)
                result.push_back("ignore-attributes");
            if (flags.ignore_dimensions)
                result.push_back("ignore-dimensions");
            return result;
        }

        std::size_t count(const Field& field) {
            // A zero extent makes the logical array empty, even if other extents
            // exceed the addressable size on this platform.
            if (std::find(field.shape.begin(), field.shape.end(), 0) != field.shape.end())
                return 0;
            std::size_t result = 1;
            for (const auto extent : field.shape) {
                if (extent > (std::numeric_limits<std::size_t>::max)() / result)
                    throw std::invalid_argument("Pattern array shape exceeds this platform's size limit");
                result *= static_cast<std::size_t>(extent);
            }
            return result;
        }

        void array(std::ostream& out, const Field& field, std::size_t axis, std::size_t& index) {
            if (axis == field.shape.size()) {
                out << literal(field.values->at(index++));
                return;
            }
            out << '[';
            for (std::uint64_t i = 0; i < field.shape[axis]; ++i) {
                if (i)
                    out << ", ";
                array(out, field, axis + 1, index);
            }
            out << ']';
        }

        void field(std::ostream& out, const Field& value, const std::string& path, const std::string& indent) {
            static const std::vector<std::string> types = {
                "bool",
                "int8",
                "uint8",
                "int16",
                "uint16",
                "int32",
                "uint32",
                "int64",
                "uint64",
                "float32",
                "float64",
                "str"
            };
            if (std::find(types.begin(), types.end(), value.dtype) == types.end())
                throw std::invalid_argument("Unsupported pattern datatype: " + value.dtype);
            out << indent << path << ' ' << value.dtype;
            if (!value.shape.empty()) {
                out << '[';
                for (std::size_t i = 0; i < value.shape.size(); ++i) {
                    if (i)
                        out << ',';
                    out << value.shape[i];
                }
                out << ']';
            }
            out << " = ";
            if (!value.values || value.values->empty())
                out << "none";
            else {
                if (value.values->size() != count(value))
                    throw std::invalid_argument("Pattern value count does not match shape at " + path);
                std::size_t index = 0;
                array(out, value, 0, index);
            }
            out << '\n';
            const auto flags = matching_flags(value.flags);
            if (!flags.empty()) {
                out << indent << "  !tags [";
                for (std::size_t i = 0; i < flags.size(); ++i) {
                    if (i)
                        out << ", ";
                    out << quote(flags[i]);
                }
                out << "]\n";
            }
        }

        void shape_value(
            std::ostream& out,
            const std::vector<std::uint64_t>& shape,
            const std::string& key,
            const std::string& indent
        ) {
            Field extents;
            extents.dtype = "uint64";
            extents.shape = {static_cast<std::uint64_t>(shape.size())};
            extents.values.emplace();
            for (auto extent : shape)
                extents.values->emplace_back(extent);
            field(out, extents, key, indent);
        }

        struct Schemas {
            std::map<std::string, std::string> names;
            std::vector<std::string> definitions;
            bool extended = false;
            std::size_t nodes = 0;

            void prototype(
                std::ostream& out, const Datatype& type, const std::string& key, const std::string& indent
            ) const {
                if (type.kind != "compound" && type.kind != "vlen" && type.kind != "array") {
                    Field value;
                    value.dtype = type.kind;
                    field(out, value, key, indent);
                } else {
                    out << indent << key << '\n';
                    descriptor(out, type, indent + "  ");
                }
            }
            std::string body(const Datatype& type) const {
                std::ostringstream out;
                out.imbue(std::locale::classic());
                for (const auto& member : type.members)
                    prototype(out, member, name(member.name), "  ");
                return out.str();
            }
            void descriptor(std::ostream& out, const Datatype& type, const std::string& indent) const {
                out << indent << "__kind str = " << quote(type.kind) << '\n';
                if (type.kind == "compound")
                    out << indent << "__members : " << names.at(body(type)) << '\n';
                else {
                    if (type.kind == "array")
                        shape_value(out, type.shape, "__array_shape", indent);
                    prototype(out, *type.element, "__element", indent);
                }
            }
            void collect(const Datatype& type, std::size_t depth) {
                if (depth > 64 || ++nodes > 100000)
                    throw std::invalid_argument("Pattern datatype exceeds nesting/object limits");
                if (type.kind == "compound") {
                    if (type.members.empty() || type.element || !type.shape.empty())
                        throw std::invalid_argument("Invalid compound datatype layout");
                    std::set<std::string> members;
                    for (const auto& member : type.members) {
                        if (!members.insert(member.name).second)
                            throw std::invalid_argument("Duplicate compound member: " + member.name);
                        collect(member, depth + 1);
                    }
                    const auto definition = body(type);
                    if (!names.count(definition)) {
                        const auto key = "snt_record_" + std::to_string(definitions.size() + 1);
                        names.emplace(definition, key);
                        definitions.push_back("$schema " + key + '\n' + definition + '\n');
                    }
                } else if (type.kind == "vlen" || type.kind == "array") {
                    if (!type.element || !type.members.empty() ||
                        (type.kind == "vlen"
                             ? !type.shape.empty()
                             : type.shape.empty() || type.shape.size() > 32 ||
                                   std::find(type.shape.begin(), type.shape.end(), 0) != type.shape.end()))
                        throw std::invalid_argument("Invalid array datatype layout");
                    collect(*type.element, depth + 1);
                } else {
                    if (!type.members.empty() || type.element || !type.shape.empty())
                        throw std::invalid_argument("Invalid primitive datatype layout");
                    std::ostringstream ignored;
                    prototype(ignored, type, "element", "");
                }
            }
            void collect(const Field& value) {
                if (!value.layout)
                    return;
                extended = true;
                if (value.dtype != value.layout->kind ||
                    (value.dtype != "compound" && value.dtype != "vlen" && value.dtype != "array"))
                    throw std::invalid_argument("Pattern dtype and layout disagree");
                if (value.values)
                    throw std::invalid_argument("Compound/array payload values are not supported by pattern profile 2");
                collect(*value.layout, 0);
            }
            void collect(const Group& value, std::size_t depth = 0) {
                if (depth > 256)
                    throw std::invalid_argument("Pattern group nesting exceeds 256 levels");
                for (const auto& attribute : value.attributes)
                    collect(attribute);
                for (const auto& dataset : value.datasets) {
                    collect(dataset);
                    for (const auto& attribute : dataset.attributes)
                        collect(attribute);
                }
                for (const auto& child : value.groups)
                    collect(child, depth + 1);
            }
            void write(std::ostream& out, const Field& value, const std::string& key, const std::string& indent) const {
                if (!value.layout) {
                    field(out, value, key, indent);
                    return;
                }
                out << indent << key << '\n';
                descriptor(out, *value.layout, indent + "  ");
                shape_value(out, value.shape, "__shape", indent + "  ");
                const auto controls = matching_flags(value.flags);
                if (!controls.empty()) {
                    out << indent << "  __flags\n";
                    for (const auto& flag : controls)
                        out << indent << "    " << flag << " bool = true\n";
                }
            }
        };

        void attributes(
            std::ostream& out, const std::vector<Field>& values, const std::string& indent, const Schemas& schemas
        ) {
            if (values.empty())
                return;
            out << indent << "__attrs\n";
            for (const auto& value : values)
                schemas.write(out, value, name(value.name), indent + "  ");
        }

        void group(
            std::ostream& out, const Group& value, const std::string& path, bool unlimited, const Schemas& schemas
        ) {
            if (!path.empty())
                out << path << '\n';
            const auto controls = matching_flags(value.flags);
            if (!controls.empty()) {
                const std::string indent = path.empty() ? "" : "  ";
                out << indent << "__flags\n";
                for (const auto& flag : controls)
                    out << indent << "  " << flag << " bool = true\n";
            }
            attributes(out, value.attributes, path.empty() ? "" : "  ", schemas);
            if (!value.dimensions.empty()) {
                const std::string indent = path.empty() ? "" : "  ";
                out << indent << "__dims\n";
                for (const auto& dimension : value.dimensions) {
                    out << indent << "  " << name(dimension.name) << " uint64 = " << dimension.size << '\n';
                    if (unlimited && dimension.unlimited)
                        out << indent << "    unlimited bool = true\n";
                }
            }
            for (const auto& child : value.groups)
                group(out, child, path.empty() ? name(child.name) : path + '.' + name(child.name), unlimited, schemas);
            for (const auto& dataset : value.datasets) {
                const auto key = path.empty() ? name(dataset.name) : path + '.' + name(dataset.name);
                schemas.write(out, dataset, key, "");
                attributes(out, dataset.attributes, "  ", schemas);
                if (!dataset.dimensions.empty()) {
                    out << "  __dims\n";
                    for (std::size_t axis = 0; axis < dataset.dimensions.size(); ++axis) {
                        out << "    " << axis << " link = {?";
                        const auto& target = dataset.dimensions[axis];
                        for (std::size_t i = 0; i < target.size(); ++i) {
                            if (i)
                                out << '.';
                            out << (i + 2 == target.size() ? "__dims" : name(target[i]));
                        }
                        out << "}\n";
                    }
                }
            }
        }
    } // namespace

    std::string Pattern::to_dipl() const {
        Schemas schemas;
        schemas.collect(root);
        std::ostringstream out;
        out.imbue(std::locale::classic());
        out << "?title \"Scientific data pattern\"\n?authors \"SciNumTools\"\n?url "
            << quote(core::generic_path_to_utf8(source)) << "\n\n";
        for (const auto& definition : schemas.definitions)
            out << definition;
        out << "__data_pattern\n  schema_version uint64 = " << (schemas.extended ? 2 : 1);
        if (schemas.extended)
            out << "\n  complex_values str = \"metadata-only\"";
        out << "\n  format str = " << quote(format)
            << "\n  include_dataset_values bool = " << (options.include_dataset_values ? "true" : "false")
            << "\n  include_attributes bool = " << (options.include_attributes ? "true" : "false")
            << "\n  include_attribute_values bool = " << (options.include_attribute_values ? "true" : "false")
            << "\n  include_dimensions bool = " << (options.include_dimensions ? "true" : "false")
            << "\n  include_unlimited_dimensions bool = " << (options.include_unlimited_dimensions ? "true" : "false")
            << '\n'
            << "  max_dataset_values uint64 = " << options.max_dataset_values
            << "\n  max_attribute_values uint64 = " << options.max_attribute_values << "\n\n";
        group(out, root, "", options.include_unlimited_dimensions, schemas);
        return out.str();
    }
} // namespace snt::dip::pattern
