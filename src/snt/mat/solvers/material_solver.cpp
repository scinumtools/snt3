#include <cctype>
#include <cstdint>
#include <cmath>
#include <regex>
#include <snt/exs/operators/control.h>
#include <snt/mat/exceptions.h>
#include <snt/mat/settings.h>
#include <snt/mat/solvers/material_solver.h>
#include <sstream>
#include <vector>

namespace snt::mat {

    exs::Solver<MaterialAtom> MaterialSolver::solver = [] {
        exs::OperatorList operators;
        operators.append(
            exs::PARENTHESES_OPERATOR,
            std::make_shared<exs::OperatorParentheses>(exs::OperatorGroupSybols{"", "<", ">", ","})
        );
        operators.append(
            exs::MULTIPLY_OPERATOR, std::make_shared<exs::OperatorMultiply>(std::string(MAT_SYMBOL_MULTIPLY))
        );
        operators.append(exs::ADD_OPERATOR, std::make_shared<exs::OperatorAdd>(std::string(MAT_SYMBOL_PLUS)));

        exs::StepList steps;
        steps.append(exs::GROUP_OPERATION, {exs::PARENTHESES_OPERATOR});
        steps.append(exs::BINARY_OPERATION, {exs::MULTIPLY_OPERATOR});
        steps.append(exs::BINARY_OPERATION, {exs::ADD_OPERATOR});

        return exs::Solver<MaterialAtom>(operators, steps);
    }();

    std::string MaterialSolver::preprocess(const std::string& expr) {
        if constexpr (Config::debug_material_solver)
            std::cout << "MATERIAL INPUT: " << expr << '\n';

        const auto syntax_error = [&expr]() {
            return mat::SyntaxException(
                "Invalid material expression",
                "The material expression contains invalid syntax: `" + expr + "`.",
                "Use amounts and `<substance>` groups, optionally joined by explicit `+` and `*` operators.",
                __FILE__,
                __LINE__
            );
        };

        enum class Kind : std::uint8_t { NUMBER, GROUP, ADD, MULTIPLY };
        struct Token {
            Kind kind;
            std::string text;
        };

        std::vector<Token> tokens;
        std::regex number(R"(^(?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?)");
        for (std::size_t i = 0; i < expr.size();) {
            const char c = expr[i];
            if (std::isspace(static_cast<unsigned char>(c))) {
                ++i;
            } else if (c == '<') {
                const std::size_t close = expr.find('>', i + 1);
                if (close == std::string::npos || close == i + 1 || expr.find('<', i + 1) < close)
                    throw syntax_error();
                tokens.push_back({Kind::GROUP, expr.substr(i, close - i + 1)});
                i = close + 1;
            } else if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') {
                std::smatch match;
                const std::string rest = expr.substr(i);
                if (!std::regex_search(rest, match, number))
                    throw syntax_error();
                const std::string value = match.str(0);
                tokens.push_back({Kind::NUMBER, value});
                i += value.size();
            } else if (c == '+') {
                tokens.push_back({Kind::ADD, "+"});
                ++i;
            } else if (c == '*') {
                tokens.push_back({Kind::MULTIPLY, "*"});
                ++i;
            } else {
                throw syntax_error();
            }
        }

        if (tokens.empty())
            throw syntax_error();

        const auto is_operand = [](const Kind kind) {
            return kind == Kind::NUMBER || kind == Kind::GROUP;
        };
        const auto is_operator = [](const Kind kind) {
            return kind == Kind::ADD || kind == Kind::MULTIPLY;
        };
        if (!is_operand(tokens.front().kind) || !is_operand(tokens.back().kind))
            throw syntax_error();
        for (std::size_t i = 1; i < tokens.size(); ++i) {
            if (is_operator(tokens[i - 1].kind) && is_operator(tokens[i].kind))
                throw syntax_error();
            if (is_operand(tokens[i - 1].kind) && tokens[i - 1].kind == Kind::NUMBER && tokens[i].kind == Kind::NUMBER)
                throw syntax_error();
        }

        std::stringstream ss;
        for (std::size_t i = 0; i < tokens.size(); ++i) {
            if (i > 0) {
                const Kind previous = tokens[i - 1].kind;
                const Kind current = tokens[i].kind;
                if (is_operand(previous) && is_operand(current)) {
                    if (previous == Kind::NUMBER && current == Kind::GROUP)
                        ss << MAT_SYMBOL_MULTIPLY;
                    else
                        ss << MAT_SYMBOL_PLUS;
                }
            }
            if (is_operator(tokens[i].kind))
                ss << ' ';
            ss << tokens[i].text;
            if (i + 1 < tokens.size() && is_operator(tokens[i].kind))
                ss << ' ';
        }

        const std::string result = exs::trim(ss.str());
        if constexpr (Config::debug_material_solver)
            std::cout << "MATERIAL OUTPUT: " << result << '\n';
        return result;
    }

    SubstanceMap MaterialSolver::eval(const std::string& expr) {
        const std::string pexpr = preprocess(expr);
        MaterialAtom atom = solver.eval(pexpr);
        if (atom.value.size() == 1 && atom.value.begin()->first.empty())
            throw mat::SyntaxException(
                "Material expression has no substances",
                "The material expression evaluates only to a scalar amount.",
                "Wrap each substance in `<...>` and supply at least one substance.",
                __FILE__,
                __LINE__
            );
        SubstanceMap result;
        for (const auto& [name, amount] : atom.value) {
            if (name.empty() || !std::isfinite(amount) || amount < 0)
                throw mat::SyntaxException(
                    "Invalid material composition",
                    "The material expression produced an invalid substance amount.",
                    "Use non-negative amounts and valid `<substance>` groups.",
                    __FILE__,
                    __LINE__
                );
            if (amount != 0)
                result[name] += amount;
        }
        if (result.empty())
            throw mat::SyntaxException(
                "Empty material composition",
                "The material expression does not contain a positive amount of any substance: `" + expr + "`.",
                "Use positive substance amounts and at least one `<substance>` group.",
                __FILE__,
                __LINE__
            );
        return result;
    }

} // namespace snt::mat
