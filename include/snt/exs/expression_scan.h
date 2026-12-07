#ifndef SNT_EXS_EXPRESSION_SCAN_H
#define SNT_EXS_EXPRESSION_SCAN_H

#include <snt/exs/expression.h>
#include <snt/exs/operator_list.h>
#include <string>
#include <utility>

namespace snt::exs::detail {

    /** Shared lexical scan for evaluated and structural expression paths. */
    template <bool STRUCTURAL = false, class Operand, class Group, class Operator>
    void scan_expression(
        const std::string& source,
        OperatorList& operators,
        Operand&& on_operand,
        Group&& on_group,
        Operator&& on_operator
    ) {
        // PUQ's apostrophes already have a day job as unit symbols.
        Expression expression(source, operators.quote_characters);
        while (!expression.right.empty()) {
            if (expression.quote_characters.find(expression.right.front()) != std::string::npos) {
                const char quote = expression.right.front();
                expression.shift();
                bool escaped = false;
                bool closed = false;
                while (!expression.right.empty()) {
                    const char character = expression.right.front();
                    expression.shift();
                    if (escaped)
                        escaped = false;
                    else if (character == '\\')
                        escaped = true;
                    else if (character == quote) {
                        closed = true;
                        break;
                    }
                }
                if (!closed)
                    throw ParserException(
                        "Unclosed quoted operand",
                        "A quoted operand has no closing quote.",
                        "Close the quoted operand.",
                        __FILE__,
                        __LINE__
                    );
                continue;
            }
            bool matched = false;
            for (const auto type : operators.order) {
                OperatorBase* op = operators.select(type);
                if (!op->check(expression))
                    continue;
                matched = true;
                std::string left = expression.pop_left();
                if (!left.empty())
                    on_operand(std::move(left));
                if constexpr (STRUCTURAL)
                    op->parse_for_composition(expression);
                else
                    op->parse(expression);
                const auto groups = op->groups;
                // Nested calls reuse the operator; keep this call's name before descending.
                const auto group_name = op->name;
                for (const auto& group : groups)
                    on_group(group);
                on_operator(type, groups.size(), group_name);
                // Start with the full operator list again after consuming a token.
                break;
            }
            if (!matched)
                expression.shift();
        }
        std::string left = expression.pop_left();
        if (!left.empty())
            on_operand(std::move(left));
    }

} // namespace snt::exs::detail

#endif // SNT_EXS_EXPRESSION_SCAN_H
