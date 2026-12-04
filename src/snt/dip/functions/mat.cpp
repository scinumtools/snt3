#include "functions.h"

#include <snt/dip/exceptions.h>
#include <snt/dip/nodes/node_float.h>
#include <snt/dip/nodes/node_string.h>
#include <snt/mat/element.h>
#include <snt/mat/material.h>
#include <snt/mat/substance.h>
#include <snt/val/values.h>
#include <type_traits>
#include <vector>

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

        template <typename Matter> ValueNodeData expression_data(const Matter& value) {
            return result_data(value.get_expression());
        }
        template <typename Matter> ValueNodeData component_mass_data(const Matter& value) {
            return result_data(value.get_component_mass());
        }
        template <typename Matter> ValueNodeData composite_mass_data(const Matter& value) {
            return result_data(value.get_composite_mass());
        }
        template <typename Matter> ValueNodeData protons_data(const Matter& value) {
            return result_data(value.protons());
        }
        template <typename Matter> ValueNodeData neutrons_data(const Matter& value) {
            return result_data(value.neutrons());
        }
        template <typename Matter> ValueNodeData electrons_data(const Matter& value) {
            return result_data(value.electrons());
        }

        template <typename Matter> struct MatterProperty {
            const char* name;
            NodeDtype dtype;
            ValueNodeData (*getter)(const Matter&);
        };

        // Keep one property list for scalar callbacks and node exports. Named
        // function pointers avoid an MSVC ICE in nested generic lambda visitors.
        template <typename Matter> std::vector<MatterProperty<Matter>> properties() {
            std::vector<MatterProperty<Matter>> result{
                {"expression", NodeDtype::String, expression_data<Matter>}
            };
            if constexpr (!std::is_same_v<Matter, mat::Material>)
                result.push_back({"component_mass", NodeDtype::Float, component_mass_data<Matter>});
            if constexpr (!std::is_same_v<Matter, mat::Element>)
                result.push_back({"composite_mass", NodeDtype::Float, composite_mass_data<Matter>});
            result.push_back({"protons", NodeDtype::Float, protons_data<Matter>});
            result.push_back({"neutrons", NodeDtype::Float, neutrons_data<Matter>});
            result.push_back({"electrons", NodeDtype::Float, electrons_data<Matter>});
            return result;
        }

        template <typename Matter> void register_matter(FunctionList& functions, const std::string& name) {
            const auto fields = properties<Matter>();
            for (const auto& property : fields) {
                const std::string function_name = name + "_" + property.name;
                functions.append_value(
                    function_name,
                    [function_name, getter = property.getter](const Environment&, const FunctionArguments& args) -> ValueNodeData {
                        return getter(make_matter<Matter>(args, function_name));
                    },
                    "SNT_MAT"
                );
            }
            functions.append_nodes(
                name,
                [name, fields](const Environment&, const FunctionArguments& args) -> ValueNode::ListType {
                    const auto matter = make_matter<Matter>(args, name);
                    ValueNode::ListType nodes;
                    for (const auto& property : fields) {
                        auto data = property.getter(matter);
                        if (property.dtype == NodeDtype::String)
                            nodes.push_back(std::make_shared<StringNode>(Path(property.name), std::move(data.value)));
                        else
                            nodes.push_back(std::make_shared<FloatNode>(
                                Path(property.name), std::move(data.value), std::move(data.units)
                            ));
                    }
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
