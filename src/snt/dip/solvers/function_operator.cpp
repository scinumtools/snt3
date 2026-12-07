#include "function_operator.h"

#include "../parsers.h"

#include <memory>
#include <snt/core/datatypes.h>
#include <snt/dip/exceptions.h>
#include <snt/dip/nodes/node_boolean.h>
#include <snt/dip/nodes/node_float.h>
#include <snt/dip/nodes/node_integer.h>
#include <snt/dip/nodes/node_string.h>
#include <string>
#include <utility>
#include <vector>

namespace snt::dip::detail {
    namespace {
        ValueNode::PointerType argument_snapshot(const ValueNodeData& data, const std::string& name) {
            if (!data.value)
                throw SolverException(
                    "Undefined function argument",
                    "Function `" + name + "` received an undefined expression value.",
                    "Pass a defined value to functions inside expressions.",
                    __FILE__,
                    __LINE__
                );
            const auto dtype = data.value->get_dtype();
            auto value = data.value->clone();
            ValueNode::PointerType node;
            if (dtype == core::DataType::Boolean)
                node = std::make_shared<BooleanNode>(Path(""), std::move(value));
            else if (dtype == core::DataType::String)
                node = std::make_shared<StringNode>(Path(""), std::move(value));
            else if ((dtype & core::DataType::Integer) != core::DataType::None)
                node = std::make_shared<IntegerNode>(Path(""), std::move(value), data.units);
            else if ((dtype & core::DataType::Float) != core::DataType::None)
                node = std::make_shared<FloatNode>(Path(""), std::move(value), data.units);
            else
                throw SolverException(
                    "Unsupported function argument",
                    "Function `" + name + "` received an unsupported value type.",
                    "Pass a boolean, string, integer, or floating-point expression value.",
                    __FILE__,
                    __LINE__
                );
            node->value_shape = data.value->get_shape();
            return node;
        }
    } // namespace

    ValueNodeData read_expression_operand(const std::string& text, Environment& env, const Path& current) {
        Parser parser({text, {"EXPRESSION_ATOM", 0}});
        if (parser.part_reference()) {
            std::string request = parser.value_raw.at(0);
            if (!request.empty() && request.front() == SIGN_SEPARATOR) {
                auto context = current;
                request = std::string(1, SIGN_QUERY) + context.resolve(request).name;
            }
            auto data = env.request_node_data(request, RequestType::Reference, text);
            if (data.value && !parser.value_slice.empty())
                data.value = data.value->slice(parser.value_slice);
            return data;
        }
        auto literal = parse_literal_node({text, {"EXPRESSION_ATOM", 0}});
        return {std::move(literal->value), std::move(literal->units)};
    }

    ValueNodeData call_expression_function(
        const std::string& name, const std::vector<const ValueNodeData*>& arguments, const Environment& env
    ) {
        // Resolve through the environment so future collections need no solver-specific registration.
        const auto function = env.functions.get_value_with_arguments(name);
        FunctionArguments snapshots;
        for (const auto* argument : arguments)
            snapshots.push_back(argument_snapshot(*argument, name));
        auto result = function(env, snapshots);
        if (!result.value)
            throw SolverException(
                "Undefined function result",
                "Function `" + name + "` returned no expression value.",
                "Return a defined value from functions used inside expressions.",
                __FILE__,
                __LINE__
            );
        return result;
    }
} // namespace snt::dip::detail
