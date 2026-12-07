#include "function_operator.h"

#include <snt/dip/exceptions.h>
#include <snt/dip/solvers/logical_atom.h>
#include <snt/dip/solvers/logical_operators.h>
#include <snt/dip/solvers/logical_solver.h>

namespace snt::dip {

    exs::Solver<LogicalAtom, LogicalSettings> LogicalSolver::solver = [] {
        exs::OperatorList operators;
        operators.append(
            exs::PARENTHESES_OPERATOR,
            std::make_shared<exs::OperatorParentheses>(exs::OperatorGroupSybols{"", "( ", " )", ", "})
        );
        operators.append(dip::DEFINED_OPERATOR, std::make_shared<dip::OperatorDefined>());
        operators.append(dip::NOT_DEFINED_OPERATOR, std::make_shared<dip::OperatorNotDefined>());
        const auto add_predicate =
            [&operators](dip::CustomOperatorType type, const char* name, dip::NumericPredicate predicate) {
                operators.append(type, std::make_shared<dip::OperatorNumericPredicate>(name, predicate, type));
            };
        add_predicate(dip::HAS_NAN_OPERATOR, "has_nan", dip::NumericPredicate::Nan);
        add_predicate(dip::HAS_INF_OPERATOR, "has_inf", dip::NumericPredicate::Inf);
        add_predicate(dip::HAS_POS_INF_OPERATOR, "has_pos_inf", dip::NumericPredicate::PosInf);
        add_predicate(dip::HAS_NEG_INF_OPERATOR, "has_neg_inf", dip::NumericPredicate::NegInf);
        add_predicate(dip::HAS_POSITIVE_OPERATOR, "has_positive", dip::NumericPredicate::Positive);
        add_predicate(dip::HAS_NEGATIVE_OPERATOR, "has_negative", dip::NumericPredicate::Negative);
        add_predicate(dip::HAS_ZERO_OPERATOR, "has_zero", dip::NumericPredicate::Zero);
        add_predicate(dip::ALL_FINITE_OPERATOR, "all_finite", dip::NumericPredicate::AllFinite);
        operators.append(exs::EQUAL_OPERATOR, std::make_shared<exs::OperatorEqual>(" == "));
        operators.append(exs::NOT_EQUAL_OPERATOR, std::make_shared<exs::OperatorNotEqual>(" != "));
        operators.append(
            exs::NOT_OPERATOR,
            std::make_shared<exs::OperatorNot>("~")
        ); // needs to be after
           // NOT_EQUAL
        operators.append(exs::LESS_EQUAL_OPERATOR, std::make_shared<exs::OperatorLessEqual>(" <= "));
        operators.append(exs::GREATER_EQUAL_OPERATOR, std::make_shared<exs::OperatorGreaterEqual>(" >= "));
        operators.append(exs::LESS_OPERATOR, std::make_shared<exs::OperatorLess>(" < "));
        operators.append(exs::GREATER_OPERATOR, std::make_shared<exs::OperatorGreater>(" > "));
        operators.append(exs::AND_OPERATOR, std::make_shared<exs::OperatorAnd>(" && "));
        operators.append(exs::OR_OPERATOR, std::make_shared<exs::OperatorOr>(" || "));

        exs::StepList steps;
        steps.append(
            exs::GROUP_OPERATION,
            {dip::DEFINED_OPERATOR,
             dip::NOT_DEFINED_OPERATOR,
             dip::HAS_NAN_OPERATOR,
             dip::HAS_INF_OPERATOR,
             dip::HAS_POS_INF_OPERATOR,
             dip::HAS_NEG_INF_OPERATOR,
             dip::HAS_POSITIVE_OPERATOR,
             dip::HAS_NEGATIVE_OPERATOR,
             dip::HAS_ZERO_OPERATOR,
             dip::ALL_FINITE_OPERATOR}
        );
        steps.append(exs::GROUP_OPERATION, {exs::PARENTHESES_OPERATOR});
        steps.append(
            exs::BINARY_OPERATION,
            {exs::LESS_EQUAL_OPERATOR, exs::GREATER_EQUAL_OPERATOR, exs::LESS_OPERATOR, exs::GREATER_OPERATOR}
        );
        steps.append(exs::BINARY_OPERATION, {exs::EQUAL_OPERATOR, exs::NOT_EQUAL_OPERATOR});
        steps.append(exs::UNARY_OPERATION, {exs::NOT_OPERATOR});
        steps.append(exs::BINARY_OPERATION, {exs::AND_OPERATOR});
        steps.append(exs::BINARY_OPERATION, {exs::OR_OPERATOR});

        detail::register_expression_functions<LogicalAtom, LogicalSettings>(operators, steps);

        return exs::Solver<LogicalAtom, LogicalSettings>(operators, steps);
    }();

    LogicalSolver::LogicalSolver(Environment& env, Path current) : env_(&env), current_(std::move(current)) {}

    ValueNodeData LogicalSolver::eval(const std::string& expression) {
        if (expression.empty())
            throw dip::SolverException(
                "Empty expression",
                "The logical expression is empty; at least one operand or operation is required.",
                "Provide a valid logical expression.",
                __FILE__,
                __LINE__
            );
        auto evaluation = solver;
        evaluation.set_settings({{}, env_, current_});
        LogicalAtom ua = evaluation.eval(expression, env_->active_composition(expression));
        return ValueNodeData({std::move(ua.value.value), std::move(ua.value.units)});
    }

} // namespace snt::dip
