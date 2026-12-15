#include "../input/utf8.h"
#include "../nodes/node_property.h"
#include "../parsers.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <queue>
#include <set>
#include <snt/dip/lists/list_hierarchy.h>
#include <snt/dip/pattern/pattern.h>
#include <snt/val/values.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace snt::dip::pattern {
    namespace {
        struct Node {
            BaseNode::PointerType declaration;
            std::map<std::string, Node> children;
            std::vector<std::string> tags;
            bool tags_given = false;
            std::vector<std::string> schemas;
        };
        struct Document {
            Node root;
            std::map<std::string, Node> schemas;
            std::uint64_t version = 1;
            std::size_t type_nodes = 0;
        };

        std::vector<std::string> split(const std::string& path) {
            std::vector<std::string> result;
            std::istringstream input(path);
            std::string part;
            while (std::getline(input, part, '.')) {
                if (part.empty())
                    throw std::invalid_argument("Pattern paths must use named dotted components");
                result.push_back(part);
                if (result.size() > 256)
                    throw std::invalid_argument("Pattern path exceeds 256 components");
            }
            if (result.empty())
                throw std::invalid_argument("Empty pattern path");
            return result;
        }

        std::string decode(const std::string& name) {
            if (name.rfind("__enc_", 0) != 0)
                return name;
            const auto hex = name.substr(6);
            if (hex.empty() || hex.size() % 2 || hex.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
                throw std::invalid_argument("Invalid encoded pattern name: " + name);
            std::string result;
            for (std::size_t i = 0; i < hex.size(); i += 2)
                result += static_cast<char>(std::stoul(hex.substr(i, 2), nullptr, 16));
            if (!valid_utf8(result))
                throw std::invalid_argument("Encoded pattern name is not UTF-8");
            return result;
        }

        Document tree(const std::string& source) {
            std::queue<Line> lines;
            parse_lines(lines, source, "data pattern");
            const auto parsed = parse_code_nodes(lines);
            Document document;
            std::vector<std::pair<std::size_t, Node*>> parents;
            for (const auto& declaration : parsed) {
                while (!parents.empty() && parents.back().first >= declaration->indent)
                    parents.pop_back();
                Node* parent = parents.empty() ? &document.root : parents.back().second;
                if (declaration->dtype == NodeDtype::Empty)
                    continue;
                if (declaration->dtype == NodeDtype::Schema) {
                    if (declaration->indent != 0 || declaration->value_raw.size() != 1)
                        throw std::invalid_argument("Pattern schemas must be named top-level definitions");
                    const auto inserted = document.schemas.emplace(declaration->value_raw.front(), Node{});
                    if (!inserted.second)
                        throw std::invalid_argument("Duplicate pattern schema: " + declaration->value_raw.front());
                    inserted.first->second.declaration = declaration;
                    parents.emplace_back(0, &inserted.first->second);
                    continue;
                }
                if (const auto property = std::dynamic_pointer_cast<PropertyNode>(declaration)) {
                    if (property->ptype == PropertyType::Tags) {
                        if (property->value_origin != ValueOrigin::Array || property->value_shape.size() != 1)
                            throw std::invalid_argument("Pattern !tags must be a one-dimensional string list");
                        if (parent->tags_given)
                            throw std::invalid_argument("Duplicate !tags directive in data pattern");
                        parent->tags = property->value_raw;
                        parent->tags_given = true;
                    } else {
                        const auto first = declaration->line.code.find_first_not_of(' ');
                        if (first == std::string::npos || declaration->line.code[first] != '?')
                            throw std::invalid_argument("Patterns support !tags matching directives only");
                    }
                    continue;
                }
                if (declaration->indent % 2 ||
                    (parents.empty() ? declaration->indent != 0 : declaration->indent != parents.back().first + 2))
                    throw std::invalid_argument("Pattern indentation must use two-space steps");
                if (parents.size() >= 256)
                    throw std::invalid_argument("Pattern nesting exceeds 256 levels");
                if (declaration->dtype != NodeDtype::Group && !std::dynamic_pointer_cast<ValueNode>(declaration))
                    throw std::invalid_argument("Patterns accept typed literals, groups, links and tags only");
                for (const auto& name : split(declaration->path.name))
                    parent = &parent->children[name];
                if (parent->declaration &&
                    (parent->declaration->dtype != NodeDtype::Group || declaration->dtype != NodeDtype::Group))
                    throw std::invalid_argument("Duplicate pattern declaration: " + declaration->path.name);
                parent->declaration = declaration;
                if (declaration->dtype == NodeDtype::Group && !declaration->value_raw.empty()) {
                    const bool collection =
                        declaration->dtype_raw[1] == KEYWORD_LIST || declaration->dtype_raw[1] == KEYWORD_MAP;
                    if (split(declaration->path.name).back() != "__members" && !collection)
                        throw std::invalid_argument("Pattern schemas apply to __members and payload collections only");
                    for (const auto& schema : declaration->value_raw)
                        if (!document.schemas.count(schema))
                            throw std::invalid_argument("Pattern schema must be declared before use: " + schema);
                    if (!parent->schemas.empty())
                        throw std::invalid_argument("Duplicate schema application in data pattern");
                    parent->schemas = declaration->value_raw;
                }
                parents.emplace_back(declaration->indent, parent);
            }
            return document;
        }

        template <class T> void copy_values(const val::BaseValue& value, std::vector<Value>& result) {
            const auto& array = dynamic_cast<const val::ArrayValue<T>&>(value);
            for (const auto item : array.get_values())
                result.emplace_back(item);
        }

        Field field(const Node& parsed, const std::string& name, bool include_values) {
            const auto node = std::dynamic_pointer_cast<ValueNode>(parsed.declaration);
            if (!node || node->dtype == NodeDtype::Link || !node->units_raw.empty())
                throw std::invalid_argument("Pattern fields require a primitive type and literal value: " + name);
            if (node->value_origin != ValueOrigin::None && node->value_origin != ValueOrigin::Number &&
                node->value_origin != ValueOrigin::Boolean && node->value_origin != ValueOrigin::String &&
                node->value_origin != ValueOrigin::Array &&
                !(node->value_origin == ValueOrigin::Keyword && node->dtype == NodeDtype::Boolean))
                throw std::invalid_argument("Pattern fields require explicit literal values or none: " + name);
            if ((node->dtype == NodeDtype::Integer || node->dtype == NodeDtype::Float) && node->dtype_raw[2].empty())
                throw std::invalid_argument("Pattern numerical types require an explicit width: " + name);
            Field result;
            result.name = decode(name);
            result.dtype = core::DataTypeNames.at(node->value_dtype);
            static const std::set<std::string> types = {
                "bool",
                "str",
                "int8",
                "uint8",
                "int16",
                "uint16",
                "int32",
                "uint32",
                "int64",
                "uint64",
                "float32",
                "float64"
            };
            if (!types.count(result.dtype))
                throw std::invalid_argument("Unsupported pattern datatype: " + result.dtype);
            for (const auto& dimension : node->dimension) {
                if (dimension.dmin != dimension.dmax)
                    throw std::invalid_argument("Pattern shapes require exact extents: " + name);
                result.shape.push_back(dimension.dmin);
            }
            node->set_value();
            node->validate_definition();
            if (!node->value)
                return result;
            if (!include_values)
                throw std::invalid_argument("Pattern value category is disabled in its header: " + name);
            if (node->value->get_size() == 0)
                return result;
            const auto actual_shape = node->value->get_shape();
            if (result.shape.empty()) {
                if (node->value_origin == ValueOrigin::Array || node->value->get_size() != 1)
                    throw std::invalid_argument("Scalar pattern field has an array payload: " + name);
            } else if (
                node->value_origin != ValueOrigin::Array ||
                result.shape != std::vector<std::uint64_t>(actual_shape.begin(), actual_shape.end())
            )
                throw std::invalid_argument("Pattern payload shape differs from its declaration: " + name);
            result.values.emplace();
            auto& values = *result.values;
            const auto& value = *node->value;
            if (result.dtype == "bool") {
                for (auto item : dynamic_cast<const val::ArrayValue<std::uint8_t>&>(value).get_values())
                    values.emplace_back(item != 0);
            } else if (result.dtype == "str")
                copy_values<std::string>(value, values);
            else if (result.dtype == "float32") {
                for (auto item : dynamic_cast<const val::ArrayValue<double>&>(value).get_values())
                    values.emplace_back(static_cast<float>(item));
            } else if (result.dtype == "float64")
                copy_values<double>(value, values);
            else if (result.dtype.rfind("uint", 0) == 0)
                copy_values<std::uint64_t>(value, values);
            else if (result.dtype.rfind("int", 0) == 0 && result.dtype != "intx")
                copy_values<std::int64_t>(value, values);
            else
                throw std::invalid_argument("Unsupported pattern datatype: " + result.dtype);
            return result;
        }

        template <class T> T scalar(const Node& node, const std::string& name, const std::string& dtype) {
            const auto value = field(node, name, true);
            if (value.dtype != dtype || !value.shape.empty() || !value.values || value.values->size() != 1 ||
                !node.children.empty())
                throw std::invalid_argument(name + " must be a defined " + dtype + " scalar");
            return std::get<T>(value.values->front());
        }

        std::vector<std::uint64_t> extents(const Node& node, const std::string& key, bool scalar_allowed) {
            const auto value = field(node, key, true);
            if (value.dtype != "uint64" || value.shape.size() != 1 || value.shape[0] > 32 || !node.children.empty() ||
                node.tags_given)
                throw std::invalid_argument(key + " must be a uint64 vector of at most 32 extents");
            std::vector<std::uint64_t> result;
            if (value.values)
                for (const auto& item : *value.values)
                    result.push_back(std::get<std::uint64_t>(item));
            if (result.size() != value.shape[0] || (!scalar_allowed && result.empty()))
                throw std::invalid_argument(key + " requires defined extents");
            return result;
        }

        std::size_t shape_elements(const std::vector<std::uint64_t>& shape) {
            if (std::find(shape.begin(), shape.end(), 0) != shape.end())
                return 0;
            std::size_t result = 1;
            for (const auto extent : shape) {
                if (extent > (std::numeric_limits<std::size_t>::max)() / result)
                    throw std::invalid_argument("Pattern payload shape exceeds this platform's size limit");
                result *= static_cast<std::size_t>(extent);
            }
            return result;
        }

        std::vector<std::uint64_t> declared_shape(const Node& node) {
            if (!node.declaration || node.declaration->dtype != NodeDtype::Group ||
                node.declaration->dtype_raw[1] != KEYWORD_LIST)
                throw std::invalid_argument("Pattern payload values require an explicit list collection");
            std::vector<std::uint64_t> result;
            for (const auto& dimension : node.declaration->dimension) {
                if (dimension.dmin != dimension.dmax)
                    throw std::invalid_argument("Pattern payload list shapes require exact extents");
                result.push_back(dimension.dmin);
            }
            return result;
        }

        std::size_t coordinate_index(
            const std::string& selector, const std::vector<std::uint64_t>& shape, const std::string& key
        ) {
            std::vector<size_t> coordinates;
            const auto status = Collection::parse_coordinates(selector, coordinates);
            if (status != Collection::CoordinateStatus::Ok)
                throw std::invalid_argument("Invalid or overflowing pattern payload coordinate: " + key);
            if (coordinates.size() != shape.size())
                throw std::invalid_argument("Pattern payload coordinate rank differs from its list shape: " + key);
            std::size_t index = 0;
            for (std::size_t axis = 0; axis < shape.size(); ++axis) {
                if (coordinates[axis] >= shape[axis])
                    throw std::invalid_argument("Pattern payload coordinate is outside its list shape: " + key);
                index = index * static_cast<std::size_t>(shape[axis]) + static_cast<std::size_t>(coordinates[axis]);
            }
            return index;
        }

        ComplexValue parse_complex(const Node& node, const Datatype& type, std::size_t depth);
        ComplexValue parse_typed(const Node& parent, const std::string& key, const Datatype& type, std::size_t depth);

        ComplexValue primitive_value(const Node& node, const Datatype& type, const std::string& key) {
            const auto value = field(node, key, true);
            if (value.dtype != type.kind || !value.shape.empty() || !value.values || value.values->size() != 1)
                throw std::invalid_argument("Pattern payload does not match its " + type.kind + " member: " + key);
            return (*value.values)[0];
        }

        ComplexValue primitive_array(const Node& node, const Datatype& type, const std::string& key) {
            if (!type.element)
                throw std::invalid_argument("Fixed-array payload is missing its element type: " + key);
            const auto value = field(node, key, true);
            const auto count = shape_elements(type.shape);
            if (value.dtype != type.element->kind || value.shape != type.shape ||
                (count && (!value.values || value.values->size() != count)))
                throw std::invalid_argument("Pattern payload does not match its fixed-array member: " + key);
            ComplexValue::Sequence result;
            result.reserve(count);
            if (value.values)
                for (const auto& item : *value.values)
                    result.emplace_back(item);
            return result;
        }

        ComplexValue::Sequence parse_list(
            const Node& parent,
            const std::string& key,
            const Datatype& element,
            const std::vector<std::uint64_t>& shape,
            std::size_t depth
        ) {
            if (depth > 64)
                throw std::invalid_argument("Pattern payload nesting exceeds 64 levels");
            const auto declaration = parent.children.find(key);
            if (declaration == parent.children.end())
                throw std::invalid_argument("Pattern payload list is missing: " + key);
            if (declared_shape(declaration->second) != shape)
                throw std::invalid_argument("Pattern payload list shape differs from its field: " + key);
            const auto count = shape_elements(shape);
            if (!count)
                return {};
            const std::string prefix = key + '[';
            std::vector<const Node*> items(count, nullptr);
            for (const auto& child : parent.children) {
                if (child.first.rfind(prefix, 0) != 0)
                    continue;
                const auto open = child.first.find('[', key.size());
                const auto close = child.first.rfind(']');
                if (open != key.size() || close != child.first.size() - 1 ||
                    child.first.find('[', open + 1) != std::string::npos)
                    throw std::invalid_argument("Invalid pattern payload list item: " + child.first);
                const auto index = coordinate_index(child.first.substr(open + 1, close - open - 1), shape, child.first);
                if (items[index])
                    throw std::invalid_argument("Duplicate pattern payload list item: " + child.first);
                items[index] = &child.second;
            }
            ComplexValue::Sequence result;
            result.reserve(count);
            for (std::size_t index = 0; index < count; ++index) {
                if (!items[index])
                    throw std::invalid_argument("Pattern payload list is missing a coordinate: " + key);
                if (element.kind == "compound")
                    result.push_back(parse_complex(*items[index], element, depth + 1));
                else
                    result.push_back(parse_typed(*items[index], "__value", element, depth + 1));
            }
            return result;
        }

        ComplexValue parse_typed(const Node& parent, const std::string& key, const Datatype& type, std::size_t depth) {
            if (depth > 64)
                throw std::invalid_argument("Pattern payload nesting exceeds 64 levels");
            const auto found = parent.children.find(key);
            if (found == parent.children.end())
                throw std::invalid_argument("Pattern payload is missing member: " + key);
            const auto& node = found->second;
            if (type.kind == "compound")
                return parse_complex(node, type, depth + 1);
            if (type.kind == "array") {
                if (!type.element)
                    throw std::invalid_argument("Fixed-array payload is missing its element type: " + key);
                if (type.element->kind == "compound" || type.element->kind == "array" || type.element->kind == "vlen")
                    return parse_list(parent, key, *type.element, type.shape, depth + 1);
                return primitive_array(node, type, key);
            }
            if (type.kind == "vlen")
                throw std::invalid_argument("Variable-length payloads are not supported in pattern profile 3");
            return primitive_value(node, type, key);
        }

        ComplexValue parse_complex(const Node& node, const Datatype& type, std::size_t depth) {
            if (depth > 64)
                throw std::invalid_argument("Pattern payload nesting exceeds 64 levels");
            if (type.kind == "compound") {
                std::map<std::string, std::string> members;
                for (const auto& child : node.children)
                    if (!members.emplace(decode(child.first), child.first).second)
                        throw std::invalid_argument("Duplicate compound payload member: " + child.first);
                ComplexValue::Sequence result;
                result.reserve(type.members.size());
                for (const auto& member : type.members) {
                    const auto found = members.find(member.name);
                    if (found == members.end())
                        throw std::invalid_argument("Pattern compound payload is missing member: " + member.name);
                    result.push_back(parse_typed(node, found->second, member, depth + 1));
                }
                return result;
            }
            if (type.kind == "vlen")
                throw std::invalid_argument("Variable-length payloads are not supported in pattern profile 3");
            if (type.kind == "array")
                throw std::invalid_argument("Fixed-array payloads require a named list member");
            return primitive_value(node, type, "__value");
        }

        Datatype datatype(const Node& node, Document& document, std::size_t depth, bool outer = false) {
            if (document.version < 2)
                throw std::invalid_argument("Compound/array descriptors require pattern schema_version 2");
            if (depth > 64 || ++document.type_nodes > 100000)
                throw std::invalid_argument("Pattern datatype exceeds nesting/object limits");
            if (std::dynamic_pointer_cast<ValueNode>(node.declaration)) {
                const auto value = field(node, "type prototype", false);
                if (!node.children.empty() || node.tags_given)
                    throw std::invalid_argument("Type prototypes cannot contain matching controls or attributes");
                Datatype result;
                result.kind = value.dtype;
                if (!value.shape.empty()) {
                    auto element = std::make_shared<Datatype>(result);
                    result.kind = "array";
                    result.element = std::move(element);
                    result.shape = value.shape;
                    if (std::find(result.shape.begin(), result.shape.end(), 0) != result.shape.end())
                        throw std::invalid_argument("Fixed-array datatype extents must be positive");
                }
                return result;
            }
            if (!node.schemas.empty() || node.tags_given)
                throw std::invalid_argument("Schemas apply to __members only; descriptor controls use __flags");
            const auto kind = node.children.find("__kind");
            if (kind == node.children.end())
                throw std::invalid_argument("Missing datatype descriptor __kind");
            Datatype result;
            result.kind = scalar<std::string>(kind->second, "__kind", "str");
            std::set<std::string> allowed{"__kind"};
            if (outer)
                allowed.insert({"__shape", "__attrs", "__dims", "__flags"});
            if (result.kind == "compound") {
                allowed.insert("__members");
                const auto found = node.children.find("__members");
                if (found == node.children.end() || std::dynamic_pointer_cast<ValueNode>(found->second.declaration) ||
                    found->second.tags_given)
                    throw std::invalid_argument("Compound descriptors require a __members schema instance");
                std::map<std::string, const Node*> members;
                for (const auto& member : found->second.children)
                    members.emplace(member.first, &member.second);
                std::set<std::string> applications;
                for (const auto& schema : found->second.schemas) {
                    if (!applications.insert(schema).second)
                        throw std::invalid_argument("Duplicate compound schema application: " + schema);
                    for (const auto& member : document.schemas.at(schema).children)
                        if (!members.emplace(member.first, &member.second).second)
                            throw std::invalid_argument("Duplicate compound member: " + member.first);
                }
                if (members.empty())
                    throw std::invalid_argument("Compound records require at least one member");
                std::set<std::string> names;
                for (const auto& member : members) {
                    auto child = datatype(*member.second, document, depth + 1);
                    child.name = decode(member.first);
                    if (!names.insert(child.name).second)
                        throw std::invalid_argument("Duplicate decoded compound member name");
                    result.members.push_back(std::move(child));
                }
            } else if (result.kind == "vlen" || result.kind == "array") {
                allowed.insert("__element");
                const auto element = node.children.find("__element");
                if (element == node.children.end())
                    throw std::invalid_argument("Array descriptors require __element");
                result.element = std::make_shared<Datatype>(datatype(element->second, document, depth + 1));
                if (result.kind == "array") {
                    allowed.insert("__array_shape");
                    const auto shape = node.children.find("__array_shape");
                    if (shape == node.children.end())
                        throw std::invalid_argument("Fixed-array types require __array_shape");
                    result.shape = extents(shape->second, "__array_shape", false);
                    if (std::find(result.shape.begin(), result.shape.end(), 0) != result.shape.end())
                        throw std::invalid_argument("Fixed-array datatype extents must be positive");
                }
            } else
                throw std::invalid_argument("Unknown descriptor kind: " + result.kind);
            for (const auto& child : node.children)
                if (!allowed.count(child.first) && !(outer && child.first.rfind("__values", 0) == 0))
                    throw std::invalid_argument("Unknown datatype descriptor child: " + child.first);
            return result;
        }

        Field data_field(const Node& node, const std::string& name, bool values, Document& document) {
            if (std::dynamic_pointer_cast<ValueNode>(node.declaration))
                return field(node, name, values);
            Field result;
            result.name = decode(name);
            result.layout = datatype(node, document, 0, true);
            result.dtype = result.layout->kind;
            const auto shape = node.children.find("__shape");
            if (shape == node.children.end())
                throw std::invalid_argument("Dataset/attribute descriptors require __shape");
            result.shape = extents(shape->second, "__shape", true);
            const auto payload = node.children.find("__values");
            const bool payload_items = std::any_of(node.children.begin(), node.children.end(), [](const auto& child) {
                return child.first.rfind("__values[", 0) == 0;
            });
            if (payload != node.children.end() || payload_items) {
                if (!values)
                    throw std::invalid_argument("Pattern value category is disabled in its header: " + name);
                if (payload == node.children.end())
                    throw std::invalid_argument(
                        "Pattern complex payload requires a __values list declaration: " + name
                    );
                const auto payload_shape = result.shape.empty() ? std::vector<std::uint64_t>{1} : result.shape;
                result.complex_values = parse_list(node, "__values", *result.layout, payload_shape, 0);
            }
            return result;
        }

        enum class Target { Root, Group, Dataset, Attribute };
        Flags flags(const Node& node, Target target, const Options& options, const std::string& format) {
            Flags result;
            std::set<std::string> seen;
            const auto set = [&](const std::string& name, bool strict) {
                bool* slot = nullptr;
                if (name == "optional")
                    slot = &result.optional;
                else if (name == "required")
                    slot = &result.required;
                else if (name == "allow-extra")
                    slot = &result.allow_extra;
                else if (name == "ignore-value")
                    slot = &result.ignore_value;
                else if (name == "ignore-attributes")
                    slot = &result.ignore_attributes;
                else if (name == "ignore-dimensions")
                    slot = &result.ignore_dimensions;
                else if (strict)
                    throw std::invalid_argument("Unknown pattern flag: " + name);
                else
                    return;
                if (!seen.insert(name).second)
                    throw std::invalid_argument("Duplicate pattern flag: " + name);
                *slot = true;
            };
            for (const auto& tag : node.tags)
                set(tag, false);
            const auto controls = node.children.find("__flags");
            if (controls != node.children.end()) {
                if (std::dynamic_pointer_cast<ValueNode>(node.declaration))
                    throw std::invalid_argument("__flags applies only to root/groups; use !tags for fields");
                if (std::dynamic_pointer_cast<ValueNode>(controls->second.declaration))
                    throw std::invalid_argument("__flags must be a group");
                for (const auto& item : controls->second.children) {
                    const auto value = scalar<bool>(item.second, item.first, "bool");
                    if (value)
                        set(item.first, true);
                    else if (
                        item.first != "optional" && item.first != "required" && item.first != "allow-extra" &&
                        item.first != "ignore-value" && item.first != "ignore-attributes" &&
                        item.first != "ignore-dimensions"
                    )
                        throw std::invalid_argument("Unknown pattern flag: " + item.first);
                }
            }
            const bool group = target == Target::Root || target == Target::Group;
            const bool attributes = group || target == Target::Dataset;
            if (result.optional && result.required)
                throw std::invalid_argument("optional and required conflict");
            if (target == Target::Root && (result.optional || result.required))
                throw std::invalid_argument("Root cannot be optional/required");
            if (result.allow_extra && !group)
                throw std::invalid_argument("allow-extra applies only to groups");
            if (result.ignore_value && (group || !(target == Target::Dataset ? options.include_dataset_values
                                                                             : options.include_attribute_values)))
                throw std::invalid_argument("ignore-value is inapplicable to this node/value category");
            if (result.ignore_attributes && (!attributes || !options.include_attributes))
                throw std::invalid_argument("ignore-attributes is inapplicable");
            if (result.ignore_dimensions && (!attributes || !options.include_dimensions || format != "netcdf4"))
                throw std::invalid_argument("ignore-dimensions applies to enabled NetCDF dimensions only");
            return result;
        }

        std::vector<Field> attributes(const Node& node, const Pattern& pattern, Document& document) {
            if (!pattern.options.include_attributes)
                throw std::invalid_argument("__attrs is disabled in the pattern header");
            if (std::dynamic_pointer_cast<ValueNode>(node.declaration))
                throw std::invalid_argument("__attrs must be a group");
            std::vector<Field> result;
            std::set<std::string> names;
            for (const auto& item : node.children) {
                auto value = data_field(item.second, item.first, pattern.options.include_attribute_values, document);
                if (!value.layout && !item.second.children.empty())
                    throw std::invalid_argument("Attributes may have tags only");
                if (value.layout && (item.second.children.count("__attrs") || item.second.children.count("__dims")))
                    throw std::invalid_argument("Attributes cannot contain __attrs or __dims");
                value.flags = flags(item.second, Target::Attribute, pattern.options, pattern.format);
                if (!names.insert(value.name).second)
                    throw std::invalid_argument("Duplicate decoded attribute name");
                result.push_back(std::move(value));
            }
            return result;
        }

        void require_dimensions(const Pattern& pattern) {
            if (!pattern.options.include_dimensions)
                throw std::invalid_argument("__dims is disabled in the pattern header");
            if (pattern.format != "netcdf4")
                throw std::invalid_argument("__dims applies to NetCDF-4 patterns only");
        }

        std::vector<Dimension> dimensions(const Node& node, const Pattern& pattern) {
            require_dimensions(pattern);
            if (std::dynamic_pointer_cast<ValueNode>(node.declaration))
                throw std::invalid_argument("__dims must be a group");
            std::vector<Dimension> result;
            for (const auto& item : node.children) {
                Node value = item.second;
                value.children.clear();
                Dimension dimension{decode(item.first), scalar<std::uint64_t>(value, item.first, "uint64"), false};
                for (const auto& child : item.second.children) {
                    if (child.first != "unlimited" || !pattern.options.include_unlimited_dimensions)
                        throw std::invalid_argument("Only enabled unlimited flags may be nested below dimensions");
                    dimension.unlimited = scalar<bool>(child.second, "unlimited", "bool");
                }
                result.push_back(std::move(dimension));
            }
            return result;
        }

        Dataset dataset(const Node& node, const std::string& name, const Pattern& pattern, Document& document) {
            Dataset result;
            static_cast<Field&>(result) = data_field(node, name, pattern.options.include_dataset_values, document);
            result.flags = flags(node, Target::Dataset, pattern.options, pattern.format);
            for (const auto& child : node.children) {
                if (child.first == "__attrs")
                    result.attributes = attributes(child.second, pattern, document);
                else if (child.first == "__dims") {
                    require_dimensions(pattern);
                    if (std::dynamic_pointer_cast<ValueNode>(child.second.declaration))
                        throw std::invalid_argument("__dims must be a group");
                    for (std::size_t i = 0; i < child.second.children.size(); ++i) {
                        const auto found = child.second.children.find(std::to_string(i));
                        if (found == child.second.children.end())
                            throw std::invalid_argument("Dimension axes must be contiguous from zero");
                        const auto link = std::dynamic_pointer_cast<ValueNode>(found->second.declaration);
                        if (!link || link->dtype != NodeDtype::Link || link->value_raw.size() != 1 ||
                            !found->second.children.empty())
                            throw std::invalid_argument("Dataset dimensions require absolute links");
                        const auto target = link->value_raw.front();
                        if (target.empty() || target[0] != '?')
                            throw std::invalid_argument("Dimension links must target this pattern");
                        auto parts = split(target.substr(1));
                        for (auto& part : parts)
                            if (part != "__dims")
                                part = decode(part);
                        result.dimensions.push_back(std::move(parts));
                    }
                } else if (
                    result.layout &&
                    (child.first == "__kind" || child.first == "__shape" || child.first == "__members" ||
                     child.first == "__array_shape" || child.first == "__element" || child.first == "__flags" ||
                     child.first == "__values" || child.first.rfind("__values[", 0) == 0)
                ) {
                    continue;
                } else
                    throw std::invalid_argument("Unsupported dataset child: " + child.first);
            }
            return result;
        }

        Group group(
            const Node& node, const std::string& name, const Pattern& pattern, std::size_t depth, Document& document
        ) {
            if (depth > 256)
                throw std::invalid_argument("Pattern nesting exceeds 256 levels");
            if (!node.schemas.empty())
                throw std::invalid_argument("Pattern schemas apply to __members only");
            Group result;
            result.name = decode(name);
            result.flags = flags(node, name.empty() ? Target::Root : Target::Group, pattern.options, pattern.format);
            std::set<std::string> names;
            for (const auto& child : node.children) {
                if (child.first == "__data_pattern" && name.empty())
                    continue;
                if (child.first == "__flags")
                    continue;
                if (child.first == "__attrs")
                    result.attributes = attributes(child.second, pattern, document);
                else if (child.first == "__dims") {
                    result.dimensions = dimensions(child.second, pattern);
                } else {
                    if (child.first.rfind("__", 0) == 0 && child.first.rfind("__enc_", 0) != 0)
                        throw std::invalid_argument("Unknown reserved pattern name: " + child.first);
                    if (!names.insert(decode(child.first)).second)
                        throw std::invalid_argument("Duplicate decoded object name");
                    if (std::dynamic_pointer_cast<ValueNode>(child.second.declaration) ||
                        child.second.children.count("__kind"))
                        result.datasets.push_back(dataset(child.second, child.first, pattern, document));
                    else
                        result.groups.push_back(group(child.second, child.first, pattern, depth + 1, document));
                }
            }
            return result;
        }
    } // namespace

    Pattern Pattern::from_dipl(const std::string& source) {
        auto document = tree(source);
        auto& parsed = document.root;
        const auto header = parsed.children.find("__data_pattern");
        if (header == parsed.children.end() || std::dynamic_pointer_cast<ValueNode>(header->second.declaration))
            throw std::invalid_argument("Missing __data_pattern group");
        auto fields = header->second.children;
        const auto take = [&](const std::string& name) {
            const auto found = fields.find(name);
            if (found == fields.end())
                throw std::invalid_argument("Missing __data_pattern field: " + name);
            auto result = found->second;
            fields.erase(found);
            return result;
        };
        document.version = scalar<std::uint64_t>(take("schema_version"), "schema_version", "uint64");
        if (document.version != 1 && document.version != 2 && document.version != 3)
            throw std::invalid_argument("Unsupported data pattern schema_version; expected 1, 2 or 3");
        if (document.version == 1 && !document.schemas.empty())
            throw std::invalid_argument("Record schemas require pattern schema_version 2");
        if (document.version == 2 &&
            scalar<std::string>(take("complex_values"), "complex_values", "str") != "metadata-only")
            throw std::invalid_argument("Pattern profile 2 supports metadata-only complex values");
        if (document.version == 3 && scalar<std::string>(take("complex_values"), "complex_values", "str") != "payload")
            throw std::invalid_argument("Pattern profile 3 requires inline complex payloads");
        Pattern result;
        result.format = scalar<std::string>(take("format"), "format", "str");
        if (result.format.empty())
            throw std::invalid_argument("Pattern format must not be empty");
        auto& options = result.options;
        options.include_dataset_values = scalar<bool>(take("include_dataset_values"), "include_dataset_values", "bool");
        options.include_attributes = scalar<bool>(take("include_attributes"), "include_attributes", "bool");
        options.include_attribute_values =
            scalar<bool>(take("include_attribute_values"), "include_attribute_values", "bool");
        options.include_dimensions = scalar<bool>(take("include_dimensions"), "include_dimensions", "bool");
        options.include_unlimited_dimensions =
            fields.count("include_unlimited_dimensions") &&
            scalar<bool>(take("include_unlimited_dimensions"), "include_unlimited_dimensions", "bool");
        const auto limit = [&](const std::string& name) {
            const auto value = scalar<std::uint64_t>(take(name), name, "uint64");
            if (!value || value > (std::numeric_limits<std::size_t>::max)())
                throw std::invalid_argument("Invalid pattern limit: " + name);
            return static_cast<std::size_t>(value);
        };
        options.max_dataset_values = limit("max_dataset_values");
        options.max_attribute_values = limit("max_attribute_values");
        if (!fields.empty())
            throw std::invalid_argument("Unknown __data_pattern field: " + fields.begin()->first);
        result.root = group(parsed, "", result, 0, document);
        return result;
    }
} // namespace snt::dip::pattern
