#include <algorithm>
#include <cctype>
#include <charconv>
#include <snt/mat/detail/count.h>
#include <snt/mat/exceptions.h>
#include <snt/mat/settings.h>
#include <snt/mat/solvers/substance_atom.h>
#include <sstream>
#include <string_view>
#include <system_error>

namespace snt::mat {

    ElementMap SubstanceAtom::from_string(const std::string& s, exs::BaseSettings* set) {
        // Element names are the common nonnumeric case. Classify them without
        // throwing, and parse numeric tokens only once. Preserve stoi's support
        // for leading whitespace and an optional positive sign.
        std::string_view token(s);
        while (!token.empty() && std::isspace(static_cast<unsigned char>(token.front())))
            token.remove_prefix(1);
        if (token.size() > 1 && token.front() == '+' && std::isdigit(static_cast<unsigned char>(token[1])))
            token.remove_prefix(1);
        int exponent = 0;
        const auto parsed = std::from_chars(token.data(), token.data() + token.size(), exponent);
        const bool integer = parsed.ec == std::errc{} && parsed.ptr == token.data() + token.size();
        if (!s.empty() && std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c); }))
            detail::require_count(integer);
        if (integer) {
            if (exponent < 0)
                throw mat::SyntaxException(
                    "Invalid stoichiometric exponent",
                    "The stoichiometric exponent `" + s + "` is negative.",
                    "Use a positive integer stoichiometric exponent.",
                    __FILE__,
                    __LINE__
                );
            return {{"", exponent}};
        } else {
            if (exs::trim(s).empty())
                throw mat::SyntaxException(
                    "Empty element expression",
                    "An empty string cannot identify an element.",
                    "Provide a valid element symbol or particle expression.",
                    __FILE__,
                    __LINE__
                );
            return {{s, 1}};
        }
    }

    std::string SubstanceAtom::to_string() {
        std::stringstream ss;
        for (const auto& [name, prop] : value) {
            ss << name << prop;
        }
        return ss.str();
    }

    void SubstanceAtom::math_add(SubstanceAtom* other) {
        if (other == nullptr)
            throw mat::ParserException(
                "Missing addition operand",
                "The addition operand is empty.",
                "Provide a valid element or scalar operand.",
                __FILE__,
                __LINE__
            );
        for (auto& [key, val] : other->value) {
            value[key] = detail::add_count(value[key], val);
        }
    }

    void SubstanceAtom::math_multiply(SubstanceAtom* other) {
        if (other == nullptr)
            throw mat::ParserException(
                "Missing multiplication operand",
                "The multiplication operand is empty.",
                "Provide a valid element or scalar operand.",
                __FILE__,
                __LINE__
            );
        if (other->value.size() == 1 && other->value.begin()->first.empty()) {
            const auto& exponent = other->value.begin()->second;
            if (exponent <= 0)
                throw mat::SyntaxException(
                    "Invalid stoichiometric exponent",
                    "The stoichiometric exponent must be positive.",
                    "Use a positive integer stoichiometric exponent.",
                    __FILE__,
                    __LINE__
                );
            for (auto& [key, val] : value) {
                val = detail::multiply_count(val, exponent);
            }
        } else if (value.size() == 1 && value.begin()->first.empty()) {
            const int exponent = value.begin()->second;
            if (exponent <= 0)
                throw mat::SyntaxException(
                    "Invalid stoichiometric exponent",
                    "The stoichiometric exponent must be positive.",
                    "Use a positive integer stoichiometric exponent.",
                    __FILE__,
                    __LINE__
                );
            value = other->value;
            for (auto& [key, val] : value)
                val = detail::multiply_count(val, exponent);
        } else {
            throw mat::ParserException(
                "Invalid multiplication exponent",
                "The multiplication exponent is not a scalar value.",
                "Use a single scalar value as the multiplication exponent.",
                __FILE__,
                __LINE__
            );
        }
    }

} // namespace snt::mat
