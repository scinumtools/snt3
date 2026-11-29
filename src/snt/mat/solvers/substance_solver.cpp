#include <cctype>
#include <snt/mat/detail/count.h>
#include <snt/mat/exceptions.h>
#include <snt/mat/settings.h>
#include <snt/mat/solvers/substance_solver.h>
#include <snt/mat/substance.h>
#include <sstream>

namespace snt::mat {

    exs::Solver<SubstanceAtom> SubstanceSolver::solver = [] {
        exs::OperatorList operators;
        operators.append(exs::PARENTHESES_OPERATOR, std::make_shared<exs::OperatorParentheses>());
        operators.append(
            exs::MULTIPLY_OPERATOR, std::make_shared<exs::OperatorMultiply>(std::string(MAT_SYMBOL_MULTIPLY))
        );
        operators.append(exs::ADD_OPERATOR, std::make_shared<exs::OperatorAdd>(std::string(MAT_SYMBOL_PLUS)));

        exs::StepList steps;
        steps.append(exs::GROUP_OPERATION, {exs::PARENTHESES_OPERATOR});
        steps.append(exs::BINARY_OPERATION, {exs::MULTIPLY_OPERATOR});
        steps.append(exs::BINARY_OPERATION, {exs::ADD_OPERATOR});

        return exs::Solver<SubstanceAtom>(operators, steps);
    }();

    std::string SubstanceSolver::preprocess(const std::string& expr) {
        if constexpr (Config::debug_substance_solver)
            std::cout << "SUBSTANCE INPUT: " << expr << '\n';

        const auto syntax_error = [&expr]() {
            return mat::SyntaxException(
                "Invalid substance expression",
                "The chemical substance expression contains invalid syntax: `" + expr + "`.",
                "Use valid element symbols, optional isotope or charge states in `{}`, numbers, `+` and `*` "
                "operators, particles `[p]`, `[n]`, `[e]`, and balanced parentheses.",
                __FILE__,
                __LINE__
            );
        };

        if (exs::trim(expr).empty())
            throw syntax_error();

        std::stringstream ss;
        ParserState state = ParserState::START;
        int parentheses = 0;
        std::size_t group_chars = 0;
        std::size_t particle_chars = 0;

        for (const char c : expr) {
            switch (state) {
            case ParserState::START:
                if (std::isspace(static_cast<unsigned char>(c))) {
                    continue;
                } else if (c == '(') {
                    ++parentheses;
                    ss << c;
                } else if (std::isupper(static_cast<unsigned char>(c))) {
                    state = ParserState::ELEMENT;
                    ss << c;
                } else if (c == '[') {
                    state = ParserState::PARTICLE;
                    particle_chars = 0;
                    ss << c;
                } else {
                    state = ParserState::ERROR;
                }
                break;
            case ParserState::ELEMENT:
                if (std::islower(static_cast<unsigned char>(c))) {
                    ss << c;
                } else if (std::isupper(static_cast<unsigned char>(c))) {
                    ss << " + " << c;
                } else if (c == '{') {
                    state = ParserState::STATE;
                    group_chars = 0;
                    ss << c;
                } else if (std::isdigit(static_cast<unsigned char>(c))) {
                    state = ParserState::COUNT;
                    ss << " * " << c;
                } else if (std::isspace(static_cast<unsigned char>(c))) {
                    state = ParserState::END;
                } else if (c == '(') {
                    ++parentheses;
                    state = ParserState::START;
                    ss << " + " << c;
                } else if (c == ')') {
                    if (parentheses == 0) {
                        state = ParserState::ERROR;
                        break;
                    }
                    --parentheses;
                    state = ParserState::END;
                    ss << c;
                } else if (c == '+' || c == '*') {
                    state = ParserState::OPERATION;
                    ss << ' ' << c << ' ';
                } else if (c == '[') {
                    state = ParserState::PARTICLE;
                    particle_chars = 0;
                    ss << " + [";
                } else {
                    state = ParserState::ERROR;
                }
                break;
            case ParserState::STATE:
                if (std::isdigit(static_cast<unsigned char>(c)) || c == '-' || c == '+') {
                    ++group_chars;
                    ss << c;
                } else if (c == '}' && group_chars > 0) {
                    state = ParserState::END;
                    group_chars = 0;
                    ss << c;
                } else {
                    state = ParserState::ERROR;
                }
                break;
            case ParserState::PARTICLE:
                if ((c == 'p' || c == 'n' || c == 'e') && particle_chars == 0) {
                    ++particle_chars;
                    ss << c;
                } else if (c == ']' && particle_chars == 1) {
                    state = ParserState::END;
                    ss << c;
                } else {
                    state = ParserState::ERROR;
                }
                break;
            case ParserState::COUNT:
            case ParserState::END:
                if (std::isdigit(static_cast<unsigned char>(c))) {
                    if (state == ParserState::END)
                        ss << " * ";
                    state = ParserState::COUNT;
                    ss << c;
                } else if (c == ')') {
                    if (parentheses == 0) {
                        state = ParserState::ERROR;
                        break;
                    }
                    --parentheses;
                    state = ParserState::END;
                    ss << c;
                } else if (std::isupper(static_cast<unsigned char>(c))) {
                    state = ParserState::ELEMENT;
                    ss << " + " << c;
                } else if (c == '(') {
                    ++parentheses;
                    state = ParserState::START;
                    ss << " + " << c;
                } else if (c == '[') {
                    state = ParserState::PARTICLE;
                    particle_chars = 0;
                    ss << " + [";
                } else if (c == '+' || c == '*') {
                    state = ParserState::OPERATION;
                    ss << ' ' << c << ' ';
                } else if (!std::isspace(static_cast<unsigned char>(c))) {
                    state = ParserState::ERROR;
                }
                break;
            case ParserState::OPERATION:
                if (std::isspace(static_cast<unsigned char>(c))) {
                    continue;
                } else if (std::isupper(static_cast<unsigned char>(c))) {
                    state = ParserState::ELEMENT;
                    ss << c;
                } else if (std::isdigit(static_cast<unsigned char>(c))) {
                    state = ParserState::COUNT;
                    ss << c;
                } else if (c == '(') {
                    ++parentheses;
                    state = ParserState::START;
                    ss << c;
                } else if (c == '[') {
                    state = ParserState::PARTICLE;
                    particle_chars = 0;
                    ss << c;
                } else {
                    state = ParserState::ERROR;
                }
                break;
            case ParserState::ERROR:
                throw syntax_error();
            }
            if (state == ParserState::ERROR)
                throw syntax_error();
        }

        if (parentheses != 0 ||
            (state != ParserState::ELEMENT && state != ParserState::COUNT && state != ParserState::END))
            throw syntax_error();

        const std::string result = exs::trim(ss.str());
        if constexpr (Config::debug_substance_solver)
            std::cout << "SUBSTANCE OUTPUT: " << result << '\n';
        return result;
    }

    ElementMap SubstanceSolver::eval(const std::string& expr) {
        const std::string pexpr = preprocess(expr);
        SubstanceAtom atom = solver.eval(pexpr);
        ElementMap result;
        for (const auto& [name, count] : atom.value) {
            if (name.empty())
                throw mat::SyntaxException(
                    "Invalid substance expression",
                    "A bare scalar is not a valid chemical formula: `" + expr + "`.",
                    "Use element symbols and optional stoichiometric counts.",
                    __FILE__,
                    __LINE__
                );
            if (count != 0)
                result[name] = detail::add_count(result[name], count);
        }
        if (result.empty())
            throw mat::SyntaxException(
                "Empty substance composition",
                "The substance expression does not contain a positive amount of any element: `" + expr + "`.",
                "Use positive stoichiometric counts and at least one element.",
                __FILE__,
                __LINE__
            );
        return result;
    }

} // namespace snt::mat
