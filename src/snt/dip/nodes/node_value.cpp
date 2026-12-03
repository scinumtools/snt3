#include "metadata_fields.h"

#include <optional>
#include <cctype>
#include <snt/dip/environment.h>
#include <snt/dip/exceptions.h>
#include <snt/dip/nodes/node_float.h>
#include <snt/dip/nodes/node_integer.h>
#include <snt/dip/nodes/node_value.h>
#include <snt/dip/parsers.h>
#include <snt/dip/solvers/logical_solver.h>
#include <snt/dip/solvers/numerical_solver.h>
#include <snt/dip/solvers/template_solver.h>
#include <sstream>

namespace snt::dip {

    bool ValueMetadata::has_nonempty_value(PropertyType property) const {
        const auto nonempty = [](const std::string& value) {
            return std::any_of(value.begin(), value.end(), [](unsigned char character) {
                return !std::isspace(character);
            });
        };
        switch (property) {
#define SNT_METADATA_NONEMPTY_SCALAR(TYPE, FIELD, NAME) case PropertyType::TYPE: return nonempty(FIELD);
#define SNT_METADATA_NONEMPTY_LIST(TYPE, FIELD, NAME) \
    case PropertyType::TYPE: \
        return !FIELD.empty() && std::all_of(FIELD.begin(), FIELD.end(), nonempty);
            SNT_DIP_METADATA_SCALAR_FIELDS(SNT_METADATA_NONEMPTY_SCALAR)
            SNT_DIP_METADATA_LIST_FIELDS(SNT_METADATA_NONEMPTY_LIST)
#undef SNT_METADATA_NONEMPTY_SCALAR
#undef SNT_METADATA_NONEMPTY_LIST
        default: return false;
        }
    }

    std::optional<PropertyType> ValueMetadata::property_type(std::string_view name) {
#define SNT_METADATA_LOOKUP(TYPE, FIELD, NAME) if (name == NAME) return PropertyType::TYPE;
        SNT_DIP_METADATA_SCALAR_FIELDS(SNT_METADATA_LOOKUP)
        SNT_DIP_METADATA_LIST_FIELDS(SNT_METADATA_LOOKUP)
#undef SNT_METADATA_LOOKUP
        return std::nullopt;
    }

    std::string ValueMetadata::property_name(PropertyType property) {
        switch (property) {
#define SNT_METADATA_NAME(TYPE, FIELD, NAME) case PropertyType::TYPE: return NAME;
            SNT_DIP_METADATA_SCALAR_FIELDS(SNT_METADATA_NAME)
            SNT_DIP_METADATA_LIST_FIELDS(SNT_METADATA_NAME)
#undef SNT_METADATA_NAME
        default: return {};
        }
    }

    void ValueNode::validate_type_range(const val::BaseValue* candidate, const Line& source_line) const {
        if (dtype == NodeDtype::Integer)
            IntegerNode::validate_value(candidate, value_dtype, source_line);
        else if (dtype == NodeDtype::Float)
            FloatNode::validate_value(candidate, value_dtype, source_line);
    }

    bool ValueMetadata::set_property(PropertyType property, const val::Array::StringType& values) {
        switch (property) {
#define SNT_METADATA_SCALAR(TYPE, FIELD, NAME)                                                                         \
    case PropertyType::TYPE:                                                                                           \
        FIELD += values.at(0);                                                                                         \
        present.insert(PropertyType::TYPE);                                                                            \
        return true;
#define SNT_METADATA_LIST(TYPE, FIELD, NAME)                                                                           \
    case PropertyType::TYPE:                                                                                           \
        FIELD.insert(FIELD.end(), values.begin(), values.end());                                                       \
        present.insert(PropertyType::TYPE);                                                                            \
        return true;
            SNT_DIP_METADATA_SCALAR_FIELDS(SNT_METADATA_SCALAR)
            SNT_DIP_METADATA_LIST_FIELDS(SNT_METADATA_LIST)
#undef SNT_METADATA_SCALAR
#undef SNT_METADATA_LIST
        default:
            return false;
        }
    }

    void ValueMetadata::merge_explicit(const ValueMetadata& other) {
#define SNT_METADATA_MERGE(TYPE, FIELD, NAME)                                                                          \
    if (other.has_property(PropertyType::TYPE)) {                                                                      \
        FIELD = other.FIELD;                                                                                           \
        present.insert(PropertyType::TYPE);                                                                            \
    }
        SNT_DIP_METADATA_SCALAR_FIELDS(SNT_METADATA_MERGE)
        SNT_DIP_METADATA_LIST_FIELDS(SNT_METADATA_MERGE)
#undef SNT_METADATA_MERGE
    }

    std::vector<std::string> ValueMetadata::present_names() const {
        std::vector<std::string> names;
        for (const auto property : present) {
            switch (property) {
#define SNT_METADATA_NAME(TYPE, FIELD, NAME)                                                                           \
    case PropertyType::TYPE:                                                                                           \
        names.emplace_back(NAME);                                                                                      \
        break;
                SNT_DIP_METADATA_SCALAR_FIELDS(SNT_METADATA_NAME)
                SNT_DIP_METADATA_LIST_FIELDS(SNT_METADATA_NAME)
#undef SNT_METADATA_NAME
            default:
                break;
            }
        }
        return names;
    }

    ValueNode::ValueNode(const ValueNode& other)
        : units(other.units), tags(other.tags), constant(other.constant), override(other.override),
          override_line(other.override_line), modification_lines(other.modification_lines),
          table_path(other.table_path), copied_from(other.copied_from), link_source(other.link_source),
          link_target(other.link_target), table_column_index(other.table_column_index),
          condition(other.condition), option_labels(other.option_labels), setup(other.setup), format(other.format),
          value_dtype(other.value_dtype), BaseNode(other) {
        options.reserve(other.options.size());
        for (const auto& option : other.options) {
            options.push_back({option.value->clone(), option.value_raw, option.units_raw, option.label});
        }
        if (other.value)
            value = other.value->clone();
        if (other.units)
            units = other.units;
    }

    ValueNode::ValueNode(const Path& pth, const core::DataType vdt, const NodeDtype dt)
        : constant(false), value_dtype(vdt) {
        dtype = dt;
        path = pth;
    }

    ValueNode::ValueNode(
        const Path& pth, val::BaseValue::PointerType val, const NodeDtype dt, std::optional<puq::Quantity> unt
    )
        : constant(false), value_dtype(val->get_dtype()), units(unt), BaseNode(dt) {
        path = pth;
        val::Array::ShapeType dims = val->get_shape();
        if (val->get_size() > 1) {
            dimension.clear();
            dimension.reserve(dims.size());
            for (size_t dim : dims) {
                dimension.push_back({dim, dim});
            }
        }
        set_value(std::move(val));
        if (unt)
            set_units(unt);
    };

    ValueNode::ValueNode(const BaseNode::PointerType other, const NodeDtype dt, const core::DataType vdt)
        : constant(false), value_dtype(vdt) {
        dtype = dt;
        path = other->path;
        indent = other->indent;
        line = other->line;
        schema_id = other->schema_id;
    }

    ValueNode::ValueNode(const ValueNode::PointerType other, const NodeDtype dt)
        : constant(false), value_dtype(other->value_dtype) {
        dtype = dt;
        path = other->path;
        indent = other->indent;
        line = other->line;
        schema_id = other->schema_id;
    }

    val::BaseValue::PointerType ValueNode::parse_function(
        Environment& env, const std::string& name, std::optional<std::string_view> units, const Path* current_path
    ) const {
        const Path current = current_path ? *current_path : env.hierarchy.get_current_path(indent, path.name);
        return env.request_value(name, RequestType::Function, units, current);
    }

    val::BaseValue::PointerType ValueNode::parse_reference(
        Environment& env, std::string query, std::optional<std::string_view> units, ValueOrigin origin,
        const Path* current_path
    ) const {
        switch (origin) {
        case ValueOrigin::Reference:
        case ValueOrigin::ReferenceRel: {
            if (origin == ValueOrigin::ReferenceRel) {
                Path current = current_path ? *current_path : env.hierarchy.get_current_path(indent, path.name);
                query = std::string(1, SIGN_QUERY) + current.resolve(query).name;
            }
            val::BaseValue::PointerType val = env.request_value(query, RequestType::Reference, units);
            if (val)
                return std::move(val);
            else
                throw dip::SyntaxException(
                    "Undefined reference",
                    "The requested value reference `" + query + "` does not resolve to a value.",
                    "Ensure that the referenced node exists and has a defined value.",
                    __FILE__,
                    __LINE__,
                    line
                );
        }
        case ValueOrigin::ReferenceRaw: {
            std::string source_code = env.request_code(query);
            val::Array::StringType source_value_raw;
            val::Array::ShapeType source_value_shape;
            parse_value(source_code, source_value_raw, source_value_shape);
            return cast_value(source_value_raw, source_value_shape);
        }
        default:
            throw dip::SyntaxException(
                "Unknown value origin",
                "Node value origin is not a reference: `" + ValueOriginNames.at(origin) + "`.",
                "Ensure that the node value origin is either an absolute, relative, or raw reference.",
                __FILE__,
                __LINE__,
                line
            );
        }
    }

    val::BaseValue::PointerType ValueNode::parse_expression(
        Environment& env, const std::string& expression, std::optional<std::string_view> units, const NodeDtype ntype,
        const Path* current_path
    ) const {
        Path current = current_path ? *current_path : env.hierarchy.get_current_path(indent, path.name);
        switch (ntype) {
        case NodeDtype::Integer:
        case NodeDtype::Float: {
            NumericalSolver solver(env, current);
            ValueNodeData data = solver.eval(expression, std::string(units ? units.value() : ""));
            return std::move(data.value);
        }
        case NodeDtype::Boolean: {
            LogicalSolver solver(env, current);
            ValueNodeData data = solver.eval(expression);
            return std::move(data.value);
        }
        case NodeDtype::String: {
            TemplateSolver solver(env, current);
            ValueNodeData data = solver.eval(expression);
            return std::move(data.value);
        }
        default:
            throw dip::SyntaxException(
                "No expression solver available",
                "No expression solver is available for the current node type: `" + NodeDtypeNames.at(ntype) + "`.",
                "Expression solving is supported only for boolean, integer, float, and string nodes.",
                __FILE__,
                __LINE__,
                line
            );
        }
    }

    val::BaseValue::PointerType ValueNode::parse_concatenation(
        Environment& env, const Node& source, const Path* current_path
    ) const {
        if (source.value_raw.size() != source.string_parts_formatted.size())
            throw dip::SyntaxException(
                "Invalid string concatenation", "The string segments and format markers do not match.",
                "Parse the parenthesized string value again.", __FILE__, __LINE__, source.line
            );
        std::string result;
        for (size_t i = 0; i < source.value_raw.size(); ++i) {
            if (source.string_parts_formatted[i]) {
                val::BaseValue::PointerType part =
                    parse_expression(env, source.value_raw[i], std::nullopt, NodeDtype::String, current_path);
                result += val::ArrayValueStr(part.get()).get_value(0);
            } else {
                result += source.value_raw[i];
            }
        }
        return std::make_unique<val::ArrayValueStr>(result);
    }

    val::BaseValue::PointerType ValueNode::cast_value() const {
        return cast_value(value_raw, value_shape);
    }

    val::BaseValue::PointerType ValueNode::cast_value(
        const val::Array::StringType& value_input, const val::Array::ShapeType& shape
    ) const {
        if (!dimension.empty()) {
            return cast_array_value(value_input, shape);
        } else if (value_input.empty()) {
            throw dip::SyntaxException(
                "Missing value",
                "The value node does not contain any value.",
                "Provide a value for the node or define it as an array if no scalar value is intended.",
                __FILE__,
                __LINE__,
                line
            );
        } else if (value_input.size() > 1) {
            throw dip::SyntaxException(
                "Unexpected array value",
                "The value node is defined as a scalar but contains multiple values.",
                "Provide exactly one value for a scalar node, or define the node with a dimension to accept an array.",
                __FILE__,
                __LINE__,
                line
            );
        } else {
            return cast_scalar_value(value_input.at(0));
        }
    }

    void ValueNode::set_value(val::BaseValue::PointerType value_input) {
        value = nullptr;
        // Keep declarations unassigned until instance modifications or final validation.
        if (value_input == nullptr && value_origin == ValueOrigin::Empty && value_raw.empty())
            return;
        if (value_input == nullptr && !value_raw.empty() &&
            (!value_raw.at(0).empty() || value_origin == ValueOrigin::String)) {
            // Triple-quoted values are initially parsed as a single string. When
            // an array dimension is declared, parse an array literal contained
            // in that string before converting it to the node's value type.
            if (value_origin == ValueOrigin::String && !dimension.empty() && value_shape.empty()) {
                val::Array::StringType parsed_values;
                val::Array::ShapeType parsed_shape;
                parse_value(value_raw.at(0), parsed_values, parsed_shape);
                value = cast_value(parsed_values, parsed_shape);
            } else {
                value = cast_value();
            }
        } else if (value_input == nullptr && value_origin == ValueOrigin::Array) {
            value = cast_value();
        } else if (value_input != nullptr) {
            validate_type_range(value_input.get(), line);
            if (value_input->get_dtype() == value_dtype)
                value = std::move(value_input);
            else
                value = value_input->cast_as(value_dtype);
        }
        // `none` has no array shape. Keep the declaration's dimension ranges
        // for validation when an actual array value is assigned.
        if (value != nullptr) {
            validate_type_range(value.get(), line);
            if (!value_slice.empty()) {
                value = value->slice(value_slice);
            }
            if (dimension.empty()) {
                if (value->get_size() > 1)
                    throw dip::SyntaxException(
                        "Array assigned to scalar",
                        "The resulting value contains multiple elements but the node is defined as a scalar.",
                        "Assign a single-element value to the scalar node, or define the node with a dimension to "
                        "accept an array.",
                        __FILE__,
                        __LINE__,
                        line
                    );
            } else {
                validate_dimensions(); // check if value shape corresponds with dimension ranges
            }
        }
    }

    void ValueNode::set_units(const std::optional<puq::Quantity>& units_input) {
        // setting node units
        units = std::nullopt;
        if (!units_input && !units_raw.empty()) {
            units = puq::Quantity(units_raw);
        } else if (units_input) {
            units = units_input;
        }
        // converting option units if necessary
        for (auto& option : options) {
            std::string option_units = option.units_raw;
            if (!option_units.empty()) {
                if (!units)
                    throw dip::SyntaxException(
                        "Dimension mismatch",
                        "The option specifies units `" + option_units + "` but the node is nondimensional.",
                        "Specify units for the node that are compatible with the option units.",
                        __FILE__,
                        __LINE__,
                        line
                    );
                else {
                    puq::Quantity quantity(std::move(option.value), option_units);
                    quantity = quantity.convert(*units);
                    option.value = std::move(quantity.measurement.result.estimate);
                }
            }
        }
    }

    void ValueNode::validate_modification(const BaseNode::PointerType& node) const {
        if (dtype == NodeDtype::Link)
            throw dip::SyntaxException(
                "Read-only link",
                "The link node `" + path.name + "` cannot be modified.",
                "Modify the canonical target path instead.", __FILE__, __LINE__, node->line
            );
        // check if modification and target node have the same node type
        if (node->dtype != NodeDtype::Modification && node->dtype != dtype)
            throw dip::SyntaxException(
                "Type mismatch",
                "A node of type `" + NodeDtypeNames.at(dtype) + "` cannot modify a node of type `" +
                    NodeDtypeNames.at(node->dtype) + "`.",
                "Use a modification node or a node with a compatible type.",
                __FILE__,
                __LINE__,
                line
            );
    }

    void ValueNode::apply_override(const BaseNode::PointerType& node, Environment& env, const Path& target_path) {
        if (dtype == NodeDtype::Link)
            throw dip::SyntaxException(
                "Read-only link",
                "The link node `" + path.name + "` cannot be overridden.",
                "Override the canonical target path instead.", __FILE__, __LINE__, node->line
            );
        if ((dtype == NodeDtype::Boolean || dtype == NodeDtype::String) && !units_raw.empty())
            throw dip::UnitException(
                "Invalid units",
                "The declared value type does not support units.",
                "Remove units from the original declaration.",
                __FILE__,
                __LINE__,
                line
            );
        if (node->value_origin == ValueOrigin::None && !node->units_raw.empty())
            throw dip::UnitException(
                "Invalid null override units",
                "A null value cannot specify replacement units.",
                "Use `path = none` without units.",
                __FILE__,
                __LINE__,
                node->line
            );
        set_units();
        auto evaluated = std::dynamic_pointer_cast<ValueNode>(clone(target_path, 0));
        evaluated->value_dtype = value_dtype;
        evaluated->value.reset();
        evaluated->units.reset();
        evaluated->options.clear();
        evaluated->line = node->line;
        evaluated->value_origin = node->value_origin;
        evaluated->value_raw = node->value_raw;
        evaluated->string_parts_formatted = node->string_parts_formatted;
        evaluated->value_shape = node->value_shape;
        evaluated->value_slice = node->value_slice;
        if (!node->units_raw.empty())
            evaluated->units_raw = node->units_raw;
        evaluated->parse(env);
        if (evaluated->units) {
            if (!units)
                throw dip::UnitException(
                    "Dimension mismatch",
                    "An override cannot add units to a nondimensional node.",
                    "Use units compatible with the target declaration.",
                    __FILE__,
                    __LINE__,
                    node->line
                );
            if (evaluated->value) {
                puq::Quantity quantity(std::move(evaluated->value), evaluated->units->to_string());
                quantity = quantity.convert(*units);
                evaluated->value = std::move(quantity.measurement.result.estimate);
            }
        }
        validate_type_range(evaluated->value.get(), node->line);
        if (evaluated->value && evaluated->value->get_dtype() != value_dtype)
            evaluated->value = evaluated->value->cast_as(value_dtype);
        value = std::move(evaluated->value);
        metadata.merge_explicit(node->metadata);
        value_origin = node->value_origin;
        value_raw = node->value_raw;
        string_parts_formatted = node->string_parts_formatted;
        value_shape = node->value_shape;
        value_slice = node->value_slice;
        override = true;
        override_line = node->line;
    }

    void ValueNode::modify_value(const BaseNode::PointerType& node, Environment& env) {
        validate_modification(node);
        metadata.merge_explicit(node->metadata);
        // Nested schema expansion can repeat a declaration before its value is assigned.
        if (node->dtype != NodeDtype::Modification && node->value_origin == ValueOrigin::Empty &&
            node->value_raw.empty())
            return;
        // parse value from raw data
        std::optional<std::string_view> units;
        if (dtype == NodeDtype::Integer || dtype == NodeDtype::Float)
            units = node->units_raw;
        val::BaseValue::PointerType value;
        switch (node->value_origin) {
        case ValueOrigin::Function:
            value = parse_function(env, node->value_raw.at(0), units, &path);
            break;
        case ValueOrigin::Reference:
        case ValueOrigin::ReferenceRel:
        case ValueOrigin::ReferenceRaw:
            value = parse_reference(env, node->value_raw.at(0), units, node->value_origin, &path);
            break;
        case ValueOrigin::Expression: {
            value = parse_expression(env, node->value_raw.at(0), units, dtype, &path);
            break;
        }
        case ValueOrigin::Concatenation:
            if (dtype != NodeDtype::String)
                throw dip::SyntaxException(
                    "Invalid string concatenation", "A string concatenation cannot modify a non-string node.",
                    "Use a string node for parenthesized quoted segments.", __FILE__, __LINE__, node->line
                );
            value = parse_concatenation(env, *node, &path);
            break;
        default:
            value = cast_value(node->value_raw, node->value_shape);
            break;
        }
        // convert units if necessary
        if (!node->units_raw.empty()) {
            if (!this->units) {
                throw dip::UnitException(
                    "Dimension mismatch",
                    "The modification specifies units `" + node->units_raw + "` but the target node is nondimensional.",
                    "Specify units for the target node that are compatible with the modification units.",
                    __FILE__,
                    __LINE__,
                    line
                );
            } else {
                puq::Quantity quantity(std::move(value), node->units_raw);
                quantity = quantity.convert(*this->units);
                value = std::move(quantity.measurement.result.estimate);
            }
        }
        value_raw = node->value_raw;
        string_parts_formatted = node->string_parts_formatted;
        set_value(std::move(value));
        if (env.block_input_recording())
            env.erase_block_input(path.name);
        modification_lines.push_back(node->line);
    }

    bool ValueNode::set_property(PropertyType property, val::Array::StringType& values, std::string& units) {
        if (property == PropertyType::MetadataConstraint)
            return BaseNode::set_property(property, values, units);
        switch (property) {
            // directives
        case PropertyType::Options:
            for (const auto& value_option : values) {
                if (dtype == NodeDtype::Boolean)
                    throw dip::SyntaxException(
                        "Invalid property",
                        "The `Options` property is not supported for boolean nodes.",
                        "Use `Options` only with integer, float, or string nodes.",
                        __FILE__,
                        __LINE__,
                        line
                    );
                // TODO: account for multidimensional arrays as individual options
                val::BaseValue::PointerType ovalue = cast_scalar_value(value_option);
                const auto index = options.size();
                const std::string label =
                    option_labels && index < option_labels->size() ? option_labels->at(index) : "";
                options.push_back({std::move(ovalue), value_option, units, label});
            }
            return true;
        case PropertyType::Labels:
            if (dtype == NodeDtype::Boolean || option_labels || !units.empty())
                throw dip::SyntaxException(
                    "Invalid labels",
                    "The `!labels` directive requires an option-bearing node, occurs once, and cannot have units.",
                    "Provide one unitless `!labels` list for an integer, float, or string node.",
                    __FILE__,
                    __LINE__,
                    line
                );
            option_labels = values;
            for (size_t i = 0; i < options.size() && i < values.size(); ++i)
                options[i].label = values[i];
            return true;
        case PropertyType::Setup:
            if (!values.empty() || !units.empty())
                throw dip::SyntaxException(
                    "Invalid setup directive",
                    "The `!setup` directive does not take a value or units.",
                    "Write `!setup` on a value that should be prompted for during guided setup.",
                    __FILE__,
                    __LINE__,
                    line
                );
            setup = true;
            return true;
        case PropertyType::Constant:
            constant = true;
            return true;
        case PropertyType::Tags:
            tags = values;
            return true;
        case PropertyType::Condition:
            condition = values.at(0);
            return true;
            // metadata
        case PropertyType::Description:
        case PropertyType::Authors:
        case PropertyType::Title:
        case PropertyType::Journal:
        case PropertyType::Year:
        case PropertyType::Volume:
        case PropertyType::Issue:
        case PropertyType::Pages:
        case PropertyType::DOI:
        case PropertyType::URL:
        case PropertyType::Version:
        case PropertyType::Created:
        case PropertyType::Modified:
        case PropertyType::License:
        case PropertyType::Rationale:
        case PropertyType::Native:
        case PropertyType::Requires:
        case PropertyType::Conflicts:
        case PropertyType::Implies:
        case PropertyType::See:
        case PropertyType::Example:
        case PropertyType::RecommendedRange:
        case PropertyType::PerformanceImpact:
        case PropertyType::ScientificImpact:
        case PropertyType::Deprecated:
        case PropertyType::Replacement:
        case PropertyType::Since:
        case PropertyType::Category:
        case PropertyType::Visibility:
            return metadata.set_property(property, values);
        default:
            return false;
        }
    }

    /*
     * Validation of node properties and values
     */

    void ValueNode::validate_constant() const {
        // A constant declaration can receive its initial value after a schema
        // is instantiated. Once assigned, ordinary modifications are forbidden.
        if (constant && (value_origin != ValueOrigin::Empty || value != nullptr || !modification_lines.empty()))
            throw dip::SyntaxException(
                "Constant node",
                "The node `" + path.name + "` is constant and cannot be modified.",
                "Remove the `constant` property or modify a different node.",
                __FILE__,
                __LINE__,
                line
            );
    }

    void ValueNode::validate_definition() const {
        if (dtype != NodeDtype::Link && value == nullptr && value_origin != ValueOrigin::None)
            throw dip::SyntaxException(
                "Undefined value",
                "The node has a value origin but no value has been defined.",
                "Provide a valid value for the declared node.",
                __FILE__,
                __LINE__,
                line
            );
    }

    void ValueNode::validate_condition(Environment& env) const {
        bool passed = true;
        if (!condition.empty()) {
            if (condition == core::KEYWORD_FALSE) {
                passed = false;
            } else if (condition == core::KEYWORD_TRUE) {
                return;
            } else {
                LogicalSolver solver(env, path);
                ValueNodeData data = solver.eval(condition);
                if (!data.value->all_of())
                    passed = false;
            }
        }
        if (!passed)
            throw dip::SyntaxException(
                "Node does not satisfy its condition",
                "The condition `" + condition + "` does not pass.",
                "Check the condition values and references.",
                __FILE__,
                __LINE__,
                this->line
            );
    }

    void ValueNode::validate_options() const {
        if (option_labels && (options.empty() || option_labels->size() != options.size()))
            throw dip::SyntaxException(
                "Invalid labels",
                "The `!labels` directive has " + std::to_string(option_labels->size()) + " labels for " +
                    std::to_string(options.size()) + " options.",
                "Provide exactly one label for each option, in the order of all `!options` directives.",
                __FILE__,
                __LINE__,
                line
            );
        if (options.size() > 0) {
            bool match = false;
            for (const auto& option : options) {
                if (option.value && value->compare_equal(option.value.get())->all_of())
                    match = true;
            }
            if (!match) {
                std::ostringstream oss;
                for (int i = 0; i < options.size(); i++) {
                    if (i > 0)
                        oss << ", ";
                    oss << options[i].value->to_string();
                }
                throw dip::SyntaxException(
                    "Invalid option",
                    "The value `" + value->to_string() + "` does not match any of the defined options: `" + oss.str() +
                        "`.",
                    "Use one of the values defined by the node's `options` property.",
                    __FILE__,
                    __LINE__,
                    line
                );
            }
        }
    }

    void ValueNode::validate_format() const {
        if (format.size() > 0)
            throw dip::SyntaxException(
                "Invalid property",
                "The `format` property is only supported for string nodes.",
                "Use the `format` property only with a string node.",
                __FILE__,
                __LINE__,
                line
            );
    }

    void ValueNode::validate_dimensions() const {
        val::Array::ShapeType vdim;
        if (value == nullptr) {
            vdim.assign(dimension.size(), 0);
        } else {
            vdim = value->get_shape();
            if (vdim.size() == 1 && vdim[0] == 0) {
                vdim.assign(dimension.size(), 0);
            } else if (dimension.size() != vdim.size()) {
                throw dip::SyntaxException(
                    "Dimension mismatch",
                    "The value has " + std::to_string(vdim.size()) + " dimensions, but the node has " +
                        std::to_string(dimension.size()) + " dimensions.",
                    "Ensure that the value and node have the same number of dimensions.",
                    __FILE__,
                    __LINE__,
                    line
                );
            }
        }
        for (size_t i = 0; i < dimension.size(); i++) {
            size_t dmin = dimension[i].dmin;
            size_t dmax = dimension[i].dmax; // dimension ranges can be max(size_t)
            if (dmax == val::Array::max_range)
                dmax = vdim[i];
            if (vdim[i] < dmin || dmax < vdim[i]) {
                std::ostringstream nss, vss;
                for (size_t j = 0; j < dimension.size(); j++) {
                    if (j > 0) {
                        nss << ",";
                        vss << ",";
                    }
                    dmin = dimension[j].dmin;
                    dmax = dimension[j].dmax;
                    if (dmin == 0 && dmax == val::Array::max_range)
                        nss << SEPARATOR_SLICE;
                    else if (dmin == dmax)
                        nss << dmin;
                    else if (dmax == val::Array::max_range)
                        nss << dmin << SEPARATOR_SLICE;
                    else if (dmin == 0)
                        nss << SEPARATOR_SLICE << dmax;
                    else
                        nss << dmin << SEPARATOR_SLICE << dmax;
                    vss << vdim[j];
                }
                throw dip::SyntaxException(
                    "Dimension range mismatch",
                    "The value dimensions `[" + vss.str() + "]` do not correspond to the node dimension ranges `[" +
                        nss.str() + "]`.",
                    "Ensure that each value dimension falls within the corresponding dimension range of the node.",
                    __FILE__,
                    __LINE__,
                    line
                );
            }
        }
        // std::cout << "checking dimensions " << std::endl;
        // std::cout << dimension.size() << std::endl;
        // std::cout << value->dimension().size() << std::endl;
    }

} // namespace snt::dip
