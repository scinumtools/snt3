#ifndef SNT_DIP_FUNCTION_OPERATOR_H
#define SNT_DIP_FUNCTION_OPERATOR_H

#include <memory>
#include <snt/dip/environment.h>
#include <snt/dip/solvers/logical_operators.h>
#include <snt/exs/operator_function.h>
#include <snt/exs/operator_list.h>
#include <snt/exs/step_list.h>
#include <string>
#include <vector>

namespace snt::dip::detail {

    ValueNodeData read_expression_operand(const std::string& text, Environment& env, const Path& current);
    ValueNodeData call_expression_function(
        const std::string& name, const std::vector<const ValueNodeData*>& arguments, const Environment& env
    );

    template <class ATOM, class SETTINGS>
    void register_expression_functions(exs::OperatorList& operators, exs::StepList& steps) {
        using Function = exs::OperatorFunction<ATOM>;
        operators.quote_characters = "\"";
        operators.append(
            REGISTERED_FUNCTION_OPERATOR,
            std::make_shared<Function>(
                REGISTERED_FUNCTION_OPERATOR,
                [](const std::string& name,
                   const typename Function::Arguments& arguments,
                   exs::BaseSettings* settings) {
                    const auto& context = *static_cast<SETTINGS*>(settings);
                    std::vector<const ValueNodeData*> data;
                    data.reserve(arguments.size());
                    for (const auto* argument : arguments)
                        data.push_back(&argument->value);
                    return ATOM(call_expression_function(name, data, *context.env));
                }
            )
        );
        steps.steps.insert(steps.steps.begin(), {exs::GROUP_OPERATION, {REGISTERED_FUNCTION_OPERATOR}});
    }

} // namespace snt::dip::detail

#endif
