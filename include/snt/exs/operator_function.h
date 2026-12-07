#ifndef SNT_EXS_OPERATOR_FUNCTION_H
#define SNT_EXS_OPERATOR_FUNCTION_H

#include <cctype>
#include <cstddef>
#include <functional>
#include <memory>
#include <snt/exs/operator_group.h>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace snt::exs {

    /** A named call using ordinary group parsing and argument evaluation.
     * Register under an application-owned operator type and schedule GROUP_OPERATION.
     * The evaluator receives arguments in source order. Calls are evaluated eagerly.
     */
    template <class ATOM> class OperatorFunction : public OperatorGroup<0> {
      public:
        using Arguments = std::vector<const ATOM*>;
        using Evaluator = std::function<ATOM(const std::string&, const Arguments&, BaseSettings*)>;

        OperatorFunction(int type, Evaluator evaluator)
            : OperatorGroup<0>("function", {"", "(", ")", ","}, type), evaluator_(std::move(evaluator)) {
            if (!evaluator_)
                throw std::invalid_argument("A function evaluator is required");
        }

        bool check(Expression& expression) override {
            return trim(expression.left).empty() && prefix_size(expression.right) != 0;
        }

        void parse(Expression& expression) override {
            const auto prefix = prefix_size(expression.right);
            if (!prefix)
                throw std::invalid_argument("Expected a named function call");
            name = trim(expression.right.substr(0, prefix));
            expression.remove(expression.right.substr(0, prefix));
            OperatorGroup<0>::parse(expression);
            if (groups.size() == 1 && trim(groups.front()).empty())
                groups.clear();
            for (const auto& group : groups)
                if (trim(group).empty())
                    throw ParserException(
                        "Empty function argument",
                        "Function `" + name + "` contains an empty argument.",
                        "Remove the extra comma or provide an argument expression.",
                        __FILE__,
                        __LINE__
                    );
            num_groups = groups.size();
        }

        void operate_group(TokenListBase* tokens, BaseSettings* settings, const Token& invocation) override {
            Arguments arguments(invocation.group_count);
            // Arguments come off the stack backwards; restore their source order for the callback.
            for (std::size_t index = arguments.size(); index > 0; --index) {
                const auto argument = tokens->get_left();
                if (argument.type != ATOM_TOKEN || !argument.atom)
                    throw std::invalid_argument("Function argument is not an evaluated atom");
                arguments[index - 1] = static_cast<const ATOM*>(argument.atom);
            }
            auto result = std::make_unique<ATOM>(evaluator_(invocation.group_name, arguments, settings));
            tokens->put_left(tokens->make_atom(std::move(result)));
        }

      private:
        Evaluator evaluator_;

        static std::size_t prefix_size(const std::string& text) {
            if (text.empty() || !(std::isalpha(static_cast<unsigned char>(text.front())) || text.front() == '_'))
                return 0;
            std::size_t end = 1;
            while (end < text.size() && (std::isalnum(static_cast<unsigned char>(text[end])) || text[end] == '_'))
                ++end;
            end = text.find_first_not_of(" \t\r\n\f\v", end);
            return end != std::string::npos && text[end] == '(' ? end : 0;
        }
    };

} // namespace snt::exs

#endif
