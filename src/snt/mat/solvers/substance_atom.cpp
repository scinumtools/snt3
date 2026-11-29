#include <algorithm>
#include <cctype>
#include <snt/mat/detail/count.h>
#include <snt/mat/exceptions.h>
#include <snt/mat/settings.h>
#include <snt/mat/solvers/substance_atom.h>
#include <sstream>

namespace snt::mat {

    /**
     *  Test if a string is an integer
     *
     * @param str String that should be tested
     * @return Returns true if input string is an integer
     */
    inline bool is_integer(const std::string& str) {
        try {
            size_t pos;
            (void)std::stoi(str, &pos); // Convert string to int
            return pos == str.size();   // Ensure entire string was used
        } catch (std::invalid_argument&) {
            return false; // Not a number
        } catch (std::out_of_range&) {
            return false; // Number too big for int
        }
    }

    ElementMap SubstanceAtom::from_string(const std::string& s, exs::BaseSettings* set) {
        if (!s.empty() && std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c); }))
            detail::require_count(is_integer(s));
        if (is_integer(s)) {
            const int exponent = std::stoi(s);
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
