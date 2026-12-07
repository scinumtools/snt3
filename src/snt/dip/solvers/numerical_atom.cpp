#include "function_operator.h"

#include <snt/dip/exceptions.h>
#include <snt/dip/solvers/numerical_atom.h>

namespace snt::dip {

    NumericalAtom& NumericalAtom::operator=(const NumericalAtom& a) {
        if (this != &a) {
            value.value = a.value.value ? a.value.value->clone() : nullptr;
            value.units = a.value.units;
        }
        return *this;
    }

    NumericalAtom::NumericalAtom(const NumericalAtom& a)
        : AtomBase({(a.value.value) ? a.value.value->clone() : nullptr, a.value.units}) {};

    ValueNodeData NumericalAtom::from_string(const std::string& text, exs::BaseSettings* settings) {
        const auto& context = *static_cast<NumericalSettings*>(settings);
        return detail::read_expression_operand(text, *context.env, context.current);
    }

    std::string NumericalAtom::to_string() {
        if (value.units)
            return value.value->to_string() + " " + value.units->to_string();
        else
            return value.value->to_string();
    }

    // Mathematical operations
    void NumericalAtom::math_sinus() {
        if (!value.value) {
            throw dip::SolverException(
                "Undefined numerical atom value",
                "The numerical atom does not have a defined value.",
                "Define the numerical atom before applying the sine operation.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->math_sin();
        }
    }
    void NumericalAtom::math_cosinus() {
        if (!value.value) {
            throw dip::SolverException(
                "Undefined numerical atom value",
                "The numerical atom does not have a defined value.",
                "Define the numerical atom before applying the cosine operation.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->math_cos();
        }
    }
    void NumericalAtom::math_tangens() {
        if (!value.value) {
            throw dip::SolverException(
                "Undefined numerical atom value",
                "The numerical atom does not have a defined value.",
                "Define the numerical atom before applying the tangens operation.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->math_tan();
        }
    }
    void NumericalAtom::math_cubic_root() {
        if (!value.value) {
            throw dip::SolverException(
                "Undefined numerical atom value",
                "The numerical atom does not have a defined value.",
                "Define the numerical atom before applying the cubic root operation.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->math_cbrt();
        }
    }
    void NumericalAtom::math_square_root() {
        if (!value.value) {
            throw dip::SolverException(
                "Undefined numerical atom value",
                "The numerical atom does not have a defined value.",
                "Define the numerical atom before applying the square root operation.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->math_sqrt();
        }
    }
    // void NumericalAtom::math_power_base(NumericalAtom* other) {
    //   value.value = value.value->math_powb(other->value.get());
    // }
    // void NumericalAtom::math_logarithm_base(NumericalAtom* other) {
    //   value.value = value.value->math_logb(other->value.get());
    // }
    void NumericalAtom::math_logarithm_10() {
        if (!value.value) {
            throw dip::SolverException(
                "Undefined numerical atom value",
                "The numerical atom does not have a defined value.",
                "Define the numerical atom before applying the decadic logarithm operation.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->math_log10();
        }
    }
    void NumericalAtom::math_logarithm() {
        if (!value.value) {
            throw dip::SolverException(
                "Undefined numerical atom value",
                "The numerical atom does not have a defined value.",
                "Define the numerical atom before applying the natural logarithm operation.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->math_log();
        }
    }
    void NumericalAtom::math_exponent() {
        if (!value.value) {
            throw dip::SolverException(
                "Undefined numerical atom value",
                "The numerical atom does not have a defined value.",
                "Define the numerical atom before applying the exponent operation.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->math_exp();
        }
    }
    void NumericalAtom::math_power(NumericalAtom* other) {
        if (!value.value || !other->value.value) {
            throw dip::SolverException(
                "Undefined numerical atom value",
                "The numerical atom does not have a defined value.",
                "Define the numerical atom before applying the power operation.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->math_pow(other->value.value.get());
        }
    }
    void NumericalAtom::math_multiply(NumericalAtom* other) {
        if (!value.value || !other->value.value) {
            throw dip::SolverException(
                "Undefined numerical atom value",
                "The numerical atom does not have a defined value.",
                "Define the numerical atom before applying the multiplication operation.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->math_mul(other->value.value.get());
        }
        if (value.units && other->value.units) {
            value.units = (*value.units) * (*other->value.units);
        } else if (other->value.units) {
            value.units = other->value.units;
        }
    }
    void NumericalAtom::math_divide(NumericalAtom* other) {
        if (!value.value || !other->value.value) {
            throw dip::SolverException(
                "Undefined numerical atom value",
                "The numerical atom does not have a defined value.",
                "Define the numerical atom before applying the division operation.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->math_div(other->value.value.get());
        }
        if (value.units && other->value.units) {
            value.units = (*value.units) / (*other->value.units);
        } else if (other->value.units) {
            value.units = 1. / (*other->value.units);
        }
    }
    void NumericalAtom::math_add(NumericalAtom* other) {
        if (!value.value || !other->value.value) {
            throw dip::SolverException(
                "Undefined numerical atom value",
                "The numerical atom does not have a defined value.",
                "Define the numerical atom before applying the addition operation.",
                __FILE__,
                __LINE__
            );
        } else if (value.units && other->value.units) {
            puq::Quantity quantity = std::move(other->value.value) * (*other->value.units);
            quantity = quantity.convert(*value.units);
            val::BaseValue::PointerType new_value = std::move(quantity.measurement.result.estimate);
            value.value = value.value->math_add(new_value.get());
        } else if (value.units) {
            throw dip::UnitException(
                "Dimension mismatch",
                "A nondimensional quantity cannot be added to a quantity with dimensions `" + value.units->to_string() +
                    "`.",
                "Check whether the input units are correct.",
                __FILE__,
                __LINE__
            );
        } else if (other->value.units) {
            throw dip::UnitException(
                "Dimension mismatch",
                "A quantity with dimensions `" + other->value.units->to_string() +
                    "` cannot be added to a nondimensional quantity.",
                "Check whether the input units are correct.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->math_add(other->value.value.get());
        }
    }
    void NumericalAtom::math_subtract(NumericalAtom* other) {
        if (!value.value || !other->value.value) {
            throw dip::SolverException(
                "Undefined numerical atom value",
                "The numerical atom does not have a defined value.",
                "Define the numerical atom before applying the subtraction operation.",
                __FILE__,
                __LINE__
            );
        } else if (value.units && other->value.units) {
            puq::Quantity quantity = std::move(other->value.value) * (*other->value.units);
            quantity = quantity.convert(*value.units);
            val::BaseValue::PointerType new_value = std::move(quantity.measurement.result.estimate);
            value.value = value.value->math_sub(new_value.get());
        } else if (value.units) {
            throw dip::UnitException(
                "Dimension mismatch",
                "A nondimensional quantity cannot be subtracted from a quantity with dimensions `" +
                    value.units->to_string() + "`.",
                "Check whether the input units are correct.",
                __FILE__,
                __LINE__
            );
        } else if (other->value.units) {
            throw dip::UnitException(
                "Dimension mismatch",
                "A quantity with dimensions `" + other->value.units->to_string() +
                    "` cannot be subtracted from a nondimensional quantity.",
                "Check whether the input units are correct.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->math_sub(other->value.value.get());
        }
    }
    void NumericalAtom::math_negate() {
        if (!value.value) {
            throw dip::SolverException(
                "Undefined numerical atom value",
                "The numerical atom does not have a defined value.",
                "Define the numerical atom before applying the negation operation.",
                __FILE__,
                __LINE__
            );
        } else {
            value.value = value.value->math_neg();
        }
    }

} // namespace snt::dip
