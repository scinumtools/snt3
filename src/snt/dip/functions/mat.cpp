#include "functions.h"

#include <snt/dip/exceptions.h>
#include <snt/dip/nodes/node_float.h>
#include <snt/dip/nodes/node_string.h>
#include <snt/mat/element.h>
#include <snt/mat/material.h>
#include <snt/mat/substance.h>
#include <snt/val/values.h>
#include <type_traits>

namespace snt::dip {

    namespace {

        [[noreturn]] void invalid_arguments(const std::string& name, const std::string& detail) {
            throw EnvironmentException(
                "Invalid MAT function arguments", "Function `" + name + "`: " + detail,
                "Supply a scalar expression string and, optionally, the documented normalization and natural selection.",
                __FILE__, __LINE__
            );
        }

        template <typename T>
        T scalar_argument(const FunctionArguments& args, size_t index, const std::string& name) {
            const auto& node = args.at(index);
            const auto* value = dynamic_cast<const val::ArrayValue<T>*>(node->value.get());
            if (!value || node->units || !node->dimension.empty() || value->get_size() != 1)
                invalid_arguments(name, "argument " + std::to_string(index + 1) + " has an incompatible type or shape.");
            return value->get_value(0);
        }

        template <typename Matter>
        Matter make_matter(const FunctionArguments& args, const std::string& name) {
            constexpr bool material = std::is_same_v<Matter, mat::Material>;
            if (args.empty() || args.size() > (material ? 3 : 2))
                invalid_arguments(name, material ? "expected expression[, normalization[, natural]]."
                                                 : "expected expression[, natural].");
            const auto expression = scalar_argument<std::string>(args, 0, name);
            if constexpr (material) {
                const auto norm = args.size() > 1
                                      ? mat::norm_from_string(scalar_argument<std::string>(args, 1, name))
                                      : mat::Norm::NUMBER_FRACTION;
                const bool natural = args.size() > 2 ? scalar_argument<uint8_t>(args, 2, name) != 0 : true;
                return Matter(expression, norm, natural);
            } else {
                const bool natural = args.size() > 1 ? scalar_argument<uint8_t>(args, 1, name) != 0 : true;
                return Matter(expression, 1, natural);
            }
        }

        ValueNodeData result_data(double value) {
            return {std::make_unique<val::ArrayValueFloat64>(value), std::nullopt};
        }

        ValueNodeData result_data(const std::string& value) {
            return {std::make_unique<val::ArrayValueStr>(value), std::nullopt};
        }

        ValueNodeData result_data(puq::Quantity quantity) {
            puq::Quantity units(puq::Measurement(1.0, quantity.measurement.baseunits), quantity.stype);
            return {std::move(quantity.measurement.result.estimate), std::move(units)};
        }

        // The same native getters define both scalar functions and exported nodes.
        template <typename Matter, typename Visitor> void properties(Visitor visit) {
            visit("expression", [](const Matter& value) { return value.get_expression(); });
            if constexpr (!std::is_same_v<Matter, mat::Material>)
                visit("component_mass", [](const Matter& value) { return value.get_component_mass(); });
            if constexpr (!std::is_same_v<Matter, mat::Element>)
                visit("composite_mass", [](const Matter& value) { return value.get_composite_mass(); });
            visit("protons", [](const Matter& value) { return value.protons(); });
            visit("neutrons", [](const Matter& value) { return value.neutrons(); });
            visit("electrons", [](const Matter& value) { return value.electrons(); });
        }

        template <typename Matter> void register_matter(FunctionList& functions, const std::string& name) {
            properties<Matter>([&](const std::string& property, auto getter) {
                const std::string function_name = name + "_" + property;
                functions.append_value(
                    function_name,
                    [function_name, getter](const Environment&, const FunctionArguments& args) {
                        return result_data(getter(make_matter<Matter>(args, function_name)));
                    },
                    "SNT_MAT"
                );
            });
            functions.append_nodes(
                name,
                [name](const Environment&, const FunctionArguments& args) {
                    const auto matter = make_matter<Matter>(args, name);
                    ValueNode::ListType nodes;
                    properties<Matter>([&](const std::string& property, auto getter) {
                        auto data = result_data(getter(matter));
                        if constexpr (std::is_same_v<decltype(getter(matter)), std::string>)
                            nodes.push_back(std::make_shared<StringNode>(Path(property), std::move(data.value)));
                        else
                            nodes.push_back(std::make_shared<FloatNode>(
                                Path(property), std::move(data.value), std::move(data.units)
                            ));
                    });
                    return nodes;
                },
                "SNT_MAT"
            );
        }

    } // namespace

    void register_mat_functions(FunctionList& functions) {
        register_matter<mat::Element>(functions, "mat_element");
        register_matter<mat::Substance>(functions, "mat_substance");
        register_matter<mat::Material>(functions, "mat_material");
    }

} // namespace snt::dip
