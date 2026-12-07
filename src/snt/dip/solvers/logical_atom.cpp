#include "function_operator.h"

#include <cmath>
#include <snt/dip/exceptions.h>
#include <snt/dip/solvers/logical_atom.h>
#include <snt/dip/solvers/logical_operators.h>

namespace {
    template <typename T> bool classify_number(T number, snt::dip::NumericPredicate predicate) {
        using snt::dip::NumericPredicate;
        switch (predicate) {
        case NumericPredicate::Nan:
            return std::isnan(number);
        case NumericPredicate::Inf:
            return std::isinf(number);
        case NumericPredicate::PosInf:
            return std::isinf(number) && number > 0;
        case NumericPredicate::NegInf:
            return std::isinf(number) && number < 0;
        case NumericPredicate::Positive:
            return number > 0;
        case NumericPredicate::Negative:
            return number < 0;
        case NumericPredicate::Zero:
            return number == 0;
        case NumericPredicate::AllFinite:
            return std::isfinite(number);
        }
        return false;
    }

    template <typename T>
    bool classify_values(const snt::val::ArrayValue<T>& values, snt::dip::NumericPredicate predicate) {
        if (predicate == snt::dip::NumericPredicate::AllFinite) {
            for (size_t i = 0; i < values.get_size(); ++i)
                if (!classify_number(values.get_value(i), predicate))
                    return false;
            return true;
        }
        for (size_t i = 0; i < values.get_size(); ++i)
            if (classify_number(values.get_value(i), predicate))
                return true;
        return false;
    }
} // namespace

namespace snt::dip {
    namespace {
        [[noreturn]] void throw_dimension_mismatch(
            const char* operation, const ValueNodeData& left, const ValueNodeData& right
        ) {
            if (left.units) {
                throw dip::UnitException(
                    "Dimension mismatch",
                    "The `" + std::string(operation) + "` operator cannot compare a quantity with dimensions `" +
                        left.units->to_string() + "` with a nondimensional quantity.",
                    "Give both operands compatible units.",
                    __FILE__,
                    __LINE__
                );
            }
            throw dip::UnitException(
                "Dimension mismatch",
                "The `" + std::string(operation) +
                    "` operator cannot compare a nondimensional quantity with a quantity having dimensions `" +
                    right.units->to_string() + "`.",
                "Give both operands compatible units.",
                __FILE__,
                __LINE__
            );
        }
    } // namespace

    LogicalAtom& LogicalAtom::operator=(const LogicalAtom& a) {
        if (this != &a) {
            value.value = a.value.value ? a.value.value->clone() : nullptr;
            value.units = a.value.units;
        }
        return *this;
    }

    ValueNodeData LogicalAtom::from_string(const std::string& text, exs::BaseSettings* settings) {
        const auto& context = *static_cast<LogicalSettings*>(settings);
        return detail::read_expression_operand(text, *context.env, context.current);
    }

    std::string LogicalAtom::to_string() {
        return value.value->to_string();
    }

    // Comparison operations
    void LogicalAtom::comparison_equal(LogicalAtom* other) {
        if (!value.value || !other->value.value) {
            throw dip::SolverException(
                "Undefined logical atom value",
                "One or both operands in `==` do not have a defined value.",
                "Define both operands before performing the comparison.",
                __FILE__,
                __LINE__
            );
        } else if (value.units && other->value.units) {
            puq::Quantity quantity = std::move(other->value.value) * (*other->value.units);
            quantity = quantity.convert(*value.units);
            val::BaseValue::PointerType new_value = std::move(quantity.measurement.result.estimate);
            value.value = value.value->compare_equal(new_value.get());
        } else if (value.units || other->value.units) {
            throw_dimension_mismatch("==", value, other->value);
        } else {
            value.value = value.value->compare_equal(other->value.value.get());
        }
        value.units = std::nullopt;
    }

    void LogicalAtom::comparison_not_equal(LogicalAtom* other) {
        if (!value.value || !other->value.value) {
            throw dip::SolverException(
                "Undefined logical atom value",
                "One or both operands in `!=` do not have a defined value.",
                "Define both operands before performing the comparison.",
                __FILE__,
                __LINE__
            );
        } else if (value.units && other->value.units) {
            puq::Quantity quantity = std::move(other->value.value) * (*other->value.units);
            quantity = quantity.convert(*value.units);
            val::BaseValue::PointerType new_value = std::move(quantity.measurement.result.estimate);
            value.value = value.value->compare_not_equal(new_value.get());
        } else if (value.units || other->value.units) {
            throw_dimension_mismatch("!=", value, other->value);
        } else {
            value.value = value.value->compare_not_equal(other->value.value.get());
        }
        value.units = std::nullopt;
    }

    void LogicalAtom::comparison_less_equal(LogicalAtom* other) {
        if (!value.value || !other->value.value) {
            throw dip::SolverException(
                "Undefined logical atom value",
                "One or both operands in `<=` do not have a defined value.",
                "Define both operands before performing the comparison.",
                __FILE__,
                __LINE__
            );
        } else if (value.units && other->value.units) {
            puq::Quantity quantity = std::move(other->value.value) * (*other->value.units);
            quantity = quantity.convert(*value.units);
            val::BaseValue::PointerType new_value = std::move(quantity.measurement.result.estimate);
            value.value = value.value->compare_less_equal(new_value.get());
        } else if (value.units || other->value.units) {
            throw_dimension_mismatch("<=", value, other->value);
        } else {
            value.value = value.value->compare_less_equal(other->value.value.get());
        }
        value.units = std::nullopt;
    }

    void LogicalAtom::comparison_greater_equal(LogicalAtom* other) {
        if (!value.value || !other->value.value) {
            throw dip::SolverException(
                "Undefined logical atom value",
                "One or both operands in `>=` do not have a defined value.",
                "Define both operands before performing the comparison.",
                __FILE__,
                __LINE__
            );
        } else if (value.units && other->value.units) {
            puq::Quantity quantity = std::move(other->value.value) * (*other->value.units);
            quantity = quantity.convert(*value.units);
            val::BaseValue::PointerType new_value = std::move(quantity.measurement.result.estimate);
            value.value = value.value->compare_greater_equal(new_value.get());
        } else if (value.units || other->value.units) {
            throw_dimension_mismatch(">=", value, other->value);
        } else {
            value.value = value.value->compare_greater_equal(other->value.value.get());
        }
        value.units = std::nullopt;
    }

    void LogicalAtom::comparison_less(LogicalAtom* other) {
        if (!value.value || !other->value.value) {
            throw dip::SolverException(
                "Undefined logical atom value",
                "One or both operands in `<` do not have a defined value.",
                "Define both operands before performing the comparison.",
                __FILE__,
                __LINE__
            );
        } else if (value.units && other->value.units) {
            puq::Quantity quantity = std::move(other->value.value) * (*other->value.units);
            quantity = quantity.convert(*value.units);
            val::BaseValue::PointerType new_value = std::move(quantity.measurement.result.estimate);
            value.value = value.value->compare_less(new_value.get());
        } else if (value.units || other->value.units) {
            throw_dimension_mismatch("<", value, other->value);
        } else {
            value.value = value.value->compare_less(other->value.value.get());
        }
        value.units = std::nullopt;
    }

    void LogicalAtom::comparison_greater(LogicalAtom* other) {
        if (!value.value || !other->value.value) {
            throw dip::SolverException(
                "Undefined logical atom value",
                "One or both operands in `>` do not have a defined value.",
                "Define both operands before performing the comparison.",
                __FILE__,
                __LINE__
            );
        } else if (value.units && other->value.units) {
            puq::Quantity quantity = std::move(other->value.value) * (*other->value.units);
            quantity = quantity.convert(*value.units);
            val::BaseValue::PointerType new_value = std::move(quantity.measurement.result.estimate);
            value.value = value.value->compare_greater(new_value.get());
        } else if (value.units || other->value.units) {
            throw_dimension_mismatch(">", value, other->value);
        } else {
            value.value = value.value->compare_greater(other->value.value.get());
        }
        value.units = std::nullopt;
    }

    // Logical operations
    void LogicalAtom::logical_not() {
        if (!value.value) {
            throw dip::SolverException(
                "Undefined logical atom value",
                "The operand in `~` does not have a defined value.",
                "Define the logical atom before applying the logical NOT operation.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->logical_not();
        }
    }
    void LogicalAtom::logical_and(LogicalAtom* other) {
        if (!value.value) {
            throw dip::SolverException(
                "Undefined logical atom value",
                "The operand in `&&` does not have a defined value.",
                "Define the logical atom before applying the logical AND operation.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->logical_and(other->value.value.get());
        }
    }
    void LogicalAtom::logical_or(LogicalAtom* other) {
        if (!value.value) {
            throw dip::SolverException(
                "Undefined logical atom value",
                "The operand in `||` does not have a defined value.",
                "Define the logical atom before applying the logical OR operation.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->logical_or(other->value.value.get());
        }
    }

    // Definition operators
    void LogicalAtom::custom_defined() {
        value.value = std::make_unique<val::ArrayValueBool>(value.value != nullptr);
    }
    void LogicalAtom::custom_not_defined() {
        value.value = std::make_unique<val::ArrayValueBool>(value.value == nullptr);
    }

    void LogicalAtom::apply_numeric_predicate(NumericPredicate predicate) {
        if (!value.value || !core::any(value.value->get_dtype() & (core::DataType::Integer | core::DataType::Float)))
            throw dip::SolverException(
                "Numerical value required",
                "A numerical predicate requires a defined integer or floating-point value.",
                "Pass a numerical literal or a reference to a numerical node.",
                __FILE__,
                __LINE__
            );

        bool result;
        if (const auto* numbers = dynamic_cast<const val::ArrayValue<double>*>(value.value.get()))
            result = classify_values(*numbers, predicate);
        else if (const auto* numbers = dynamic_cast<const val::ArrayValue<long double>*>(value.value.get()))
            result = classify_values(*numbers, predicate);
        else if (const auto* numbers = dynamic_cast<const val::ArrayValue<int64_t>*>(value.value.get()))
            result = classify_values(*numbers, predicate);
        else if (const auto* numbers = dynamic_cast<const val::ArrayValue<uint64_t>*>(value.value.get()))
            result = classify_values(*numbers, predicate);
        else
            throw dip::SolverException(
                "Unsupported numerical value",
                "The numerical predicate cannot inspect this numerical storage type.",
                "Use a supported integer or floating-point value.",
                __FILE__,
                __LINE__
            );

        value.value = std::make_unique<val::ArrayValueBool>(result);
        value.units = std::nullopt;
    }

} // namespace snt::dip
