#include <cctype>
#include <regex>
#include <snt/mat/exceptions.h>
#include <snt/mat/settings.h>
#include <snt/mat/solvers/material_atom.h>
#include <sstream>

namespace snt::mat {

    bool MaterialAtom::is_scalar(const SubstanceMap& value) {
        return value.size() == 1 && value.begin()->first.empty();
    }

    SubstanceMap MaterialAtom::from_string(const std::string& s, exs::BaseSettings* set) {
        const std::string value = exs::trim(s);
        if (value.empty())
            throw mat::SyntaxException(
                "Empty material operand",
                "An empty string cannot identify a substance amount or formula.",
                "Provide a number, a `<substance>` group, or a valid expression.",
                __FILE__,
                __LINE__
            );

        std::smatch match;
        std::regex number(R"(^((?:[0-9]+(?:\.[0-9]*)?|\.[0-9]+)(?:[eE][+-]?[0-9]+)?)$)");
        if (std::regex_match(value, match, number)) {
            const double amount = std::stod(value);
            if (amount < 0)
                throw mat::SyntaxException(
                    "Negative material amount",
                    "The material amount `" + value + "` is negative.",
                    "Use zero or a positive material amount.",
                    __FILE__,
                    __LINE__
                );
            return {{"", amount}};
        }
        return {{value, 1.0}};
    }

    std::string MaterialAtom::to_string() {
        std::stringstream ss;
        ss << "Material(";
        bool first = true;
        for (const auto& [name, amount] : value) {
            if (!first)
                ss << "; ";
            first = false;
            if (name.empty())
                ss << amount;
            else
                ss << amount << " " << name;
        }
        ss << ")";
        return ss.str();
    }

    void MaterialAtom::math_add(MaterialAtom* other) {
        if (other == nullptr || is_scalar(value) || is_scalar(other->value))
            throw mat::ParserException(
                "Invalid material addition",
                "Material addition requires two substance compositions.",
                "Add `<substance>` groups rather than bare numbers.",
                __FILE__,
                __LINE__
            );
        for (const auto& [name, amount] : other->value)
            value[name] += amount;
    }

    void MaterialAtom::math_multiply(MaterialAtom* other) {
        if (other == nullptr)
            throw mat::ParserException(
                "Missing material operand",
                "The material multiplication operand is empty.",
                "Provide a substance amount or composition.",
                __FILE__,
                __LINE__
            );

        const bool left_scalar = is_scalar(value);
        const bool right_scalar = is_scalar(other->value);
        if (left_scalar && right_scalar) {
            value.begin()->second *= other->value.begin()->second;
            return;
        }
        if (left_scalar) {
            const double factor = value.begin()->second;
            value = other->value;
            for (auto& [name, amount] : value)
                amount *= factor;
            return;
        }
        if (right_scalar) {
            const double factor = other->value.begin()->second;
            for (auto& [name, amount] : value)
                amount *= factor;
            return;
        }
        throw mat::ParserException(
            "Invalid material multiplication",
            "Two substance compositions cannot be multiplied.",
            "Multiply a substance group by a scalar amount.",
            __FILE__,
            __LINE__
        );
    }

} // namespace snt::mat
