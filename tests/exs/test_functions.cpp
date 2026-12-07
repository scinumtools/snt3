#include <cstddef>
#include <gtest/gtest.h>
#include <memory>
#include <snt/exs/operator_function.h>
#include <snt/exs/solver.h>
#include <stdexcept>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace {
    using namespace snt::exs;
    using Function = OperatorFunction<Atom>;
    constexpr int function_operator = NUM_OPERATOR_TYPES;

    struct TextAtom : AtomBase<TextAtom, std::string> {
        TextAtom(std::string text) : AtomBase(std::move(text)) {}
        static std::string from_string(const std::string& text, BaseSettings*) { return text; }
        std::string to_string() override { return value; }
    };

    Atom dispatch(const std::string& name, const Function::Arguments& arguments, BaseSettings*) {
        if (name == "zero") {
            if (!arguments.empty())
                throw std::invalid_argument("zero takes no arguments");
            return Atom(0.0);
        }
        if (name != "sum" && name != "subtract" && name != "positive")
            throw std::invalid_argument("Unknown function: " + name);
        if ((name == "subtract" && arguments.size() != 2) || (name == "positive" && arguments.size() != 1))
            throw std::invalid_argument("Wrong argument count for " + name);
        if (name == "positive")
            return Atom(std::get<double>(arguments.front()->value) > 0);
        double result = 0;
        for (std::size_t index = 0; index < arguments.size(); ++index) {
            const double value = std::get<double>(arguments[index]->value);
            result += name == "subtract" && index ? -value : value;
        }
        return Atom(result);
    }

    void configure(Solver<Atom>& solver) {
        solver.operators.append(function_operator, std::make_shared<Function>(function_operator, dispatch));
        solver.steps.steps.insert(solver.steps.steps.begin(), {GROUP_OPERATION, {function_operator}});
    }

    void compare(const CompositionGraph& left, std::size_t lhs, const CompositionGraph& right, std::size_t rhs) {
        const auto& a = left.nodes.at(lhs);
        const auto& b = right.nodes.at(rhs);
        EXPECT_EQ(a.kind, b.kind);
        EXPECT_EQ(a.text, b.text);
        EXPECT_EQ(a.operator_type, b.operator_type);
        EXPECT_EQ(a.operation, b.operation);
        ASSERT_EQ(a.children.size(), b.children.size());
        for (std::size_t index = 0; index < a.children.size(); ++index)
            compare(left, a.children[index], right, b.children[index]);
    }
} // namespace

TEST(NamedFunctions, NestedNamesAndArgumentCountsArePerInvocation) {
    Solver<Atom> solver;
    configure(solver);
    for (const auto& expression : {"sum(1, subtract(9, 3), sum(2, 4, zero()))", "sum(1, subtract(9, 3), sum(2, 4))"}) {
        EXPECT_EQ(solver.eval(expression).to_string(), "13");
        CompositionGraph graph;
        EXPECT_EQ(solver.eval(expression, &graph).to_string(), "13");
        const auto& root = graph.nodes.at(graph.root);
        EXPECT_EQ(root.text, "sum");
        ASSERT_EQ(root.children.size(), 3U);
        EXPECT_EQ(graph.nodes.at(root.children[1]).text, "subtract");
        const auto structural = build_composition_graph(expression, solver.operators, solver.steps);
        compare(graph, graph.root, structural, structural.root);
    }
}

TEST(NamedFunctions, ZeroArgumentsArithmeticAndBooleanResults) {
    Solver<Atom> solver;
    configure(solver);
    for (const auto& expression : {"zero()", "sum()", "zero ( )"}) {
        CompositionGraph graph;
        EXPECT_EQ(solver.eval(expression).to_string(), "0");
        EXPECT_EQ(solver.eval(expression, &graph).to_string(), "0");
        EXPECT_TRUE(graph.nodes.at(graph.root).children.empty());
        const auto structural = build_composition_graph(expression, solver.operators, solver.steps);
        compare(graph, graph.root, structural, structural.root);
    }
    EXPECT_EQ(solver.eval("2 * sum(3, 4 + 1) - zero()").to_string(), "16");
    EXPECT_EQ(solver.eval("subtract(10, 4)").to_string(), "6");
    EXPECT_EQ(solver.eval("positive(subtract(1, 2)) || positive(3)").to_string(), "true");
    EXPECT_EQ(solver.eval("sum( sqrt(9), 2 )").to_string(), "5");
    EXPECT_EQ(solver.eval("sum(1, 2) + sqrt(9)").to_string(), "6");
    EXPECT_EQ(solver.eval("sum(1, (2+3), -4)").to_string(), "2");
    EXPECT_EQ(solver.eval("sin(sin(0))").to_string(), "0");
}

TEST(NamedFunctions, FunctionNamesAcceptAllAsciiWhitespaceBeforeParentheses) {
    Solver<Atom> solver;
    configure(solver);
    for (const auto* whitespace : {" ", "\t", "\r", "\n", "\r\n", "\f", "\v", " \t\r\n\f\v"}) {
        const auto expression = std::string("sum") + whitespace + "(1, zero" + whitespace + "())";
        EXPECT_EQ(solver.eval(expression).to_string(), "1");
        CompositionGraph graph;
        EXPECT_EQ(solver.eval(expression, &graph).to_string(), "1");
        EXPECT_EQ(graph.nodes.at(graph.root).text, "sum");
        const auto structural = build_composition_graph(expression, solver.operators, solver.steps);
        compare(graph, graph.root, structural, structural.root);
    }
    EXPECT_EQ(solver.eval("\r\nsum\r\n(1)").to_string(), "1");
    EXPECT_EQ(solver.eval("zero(\r\n)").to_string(), "0");
    EXPECT_THROW(solver.eval("sum(1,\r\n)"), ParserException);
}

TEST(NamedFunctions, InvalidCallsAndCallbackErrorsDoNotPoisonLaterEvaluations) {
    Solver<Atom> solver;
    configure(solver);
    for (const auto& expression : {"sum(,1)", "sum(1,)", "sum(1,,2)", "sum(1", "sum(zero(),)"}) {
        EXPECT_THROW(solver.eval(expression), ParserException) << expression;
        EXPECT_THROW(build_composition_graph(expression, solver.operators, solver.steps), ParserException)
            << expression;
    }
    EXPECT_THROW(solver.eval("missing(1)"), std::invalid_argument);
    EXPECT_THROW(solver.eval("subtract(1)"), std::invalid_argument);
    EXPECT_THROW(solver.eval("sum(true)"), std::bad_variant_access);
    EXPECT_EQ(solver.eval("subtract(9, sum(2, 3))").to_string(), "4");
}

TEST(NamedFunctions, StructuralInspectionDoesNotInvokeCallbacks) {
    Solver<Atom> solver;
    bool called = false;
    solver.operators.append(
        function_operator,
        std::make_shared<Function>(
            function_operator, [&called](const std::string&, const Function::Arguments&, BaseSettings*) {
                called = true;
                return Atom(1.0);
            }
        )
    );
    solver.steps.steps.insert(solver.steps.steps.begin(), {GROUP_OPERATION, {function_operator}});
    const auto graph = build_composition_graph("outer(inner(x), zero())", solver.operators, solver.steps);
    EXPECT_FALSE(called);
    const auto& root = graph.nodes.at(graph.root);
    EXPECT_EQ(root.text, "outer");
    ASSERT_EQ(root.children.size(), 2U);
    EXPECT_EQ(graph.nodes.at(root.children[0]).text, "inner");
    EXPECT_EQ(graph.nodes.at(root.children[1]).text, "zero");
}

TEST(NamedFunctions, QuotedDelimitersAndBracketedOperandsAreNotArgumentSeparators) {
    Function operation(function_operator, dispatch);
    Expression expression(R"(outer("comma, close ) and \" quote", other(1,2), {?items[1,2]}))", "\"'");
    ASSERT_TRUE(operation.check(expression));
    operation.parse(expression);
    EXPECT_EQ(operation.name, "outer");
    ASSERT_EQ(operation.groups.size(), 3U);
    // Keep escaped raw strings outside assertion macros for MSVC's traditional preprocessor.
    const std::string quoted_operand = R"("comma, close ) and \" quote")";
    EXPECT_EQ(operation.groups[0], quoted_operand);
    EXPECT_EQ(operation.groups[1], "other(1,2)");
    EXPECT_EQ(operation.groups[2], "{?items[1,2]}");
    EXPECT_TRUE(expression.right.empty());

    Solver<Atom> solver;
    configure(solver);
    solver.operators.quote_characters = "\"'";
    const auto graph =
        build_composition_graph(R"EXS(outer("a,+()", "escaped\"quote"))EXS", solver.operators, solver.steps);
    ASSERT_EQ(graph.nodes.at(graph.root).children.size(), 2U);
}

TEST(NamedFunctions, CustomAtomsKeepQuotedOperandsAndCallbackOrder) {
    using TextFunction = OperatorFunction<TextAtom>;
    std::vector<std::string> called;
    Solver<TextAtom> solver;
    solver.operators.quote_characters = "\"'";
    solver.operators.append(
        function_operator,
        std::make_shared<TextFunction>(
            function_operator,
            [&called](const std::string& name, const TextFunction::Arguments& arguments, BaseSettings*) {
                called.push_back(name);
                if (name == "inner") {
                    EXPECT_EQ(arguments.size(), 2U);
                    const std::string escaped_quote = R"EXS("escaped\"quote")EXS";
                    EXPECT_EQ(arguments.at(0)->value, escaped_quote);
                    EXPECT_EQ(arguments.at(1)->value, R"EXS("comma,b")EXS");
                } else {
                    EXPECT_EQ(arguments.at(0)->value, R"EXS("a,+()")EXS");
                    EXPECT_EQ(arguments.at(1)->value, "inner:2");
                }
                return TextAtom(name + ":" + std::to_string(arguments.size()));
            }
        )
    );
    solver.steps.steps.insert(solver.steps.steps.begin(), {GROUP_OPERATION, {function_operator}});
    const std::string expression = R"EXS(outer("a,+()", inner("escaped\"quote", "comma,b")))EXS";
    CompositionGraph graph;
    EXPECT_EQ(solver.eval(expression, &graph).value, "outer:2");
    EXPECT_EQ(called, (std::vector<std::string>{"inner", "outer"}));
    const auto structural = build_composition_graph(expression, solver.operators, solver.steps);
    compare(graph, graph.root, structural, structural.root);
}

TEST(NamedFunctions, QuotePolicyIsSharedByNestedOrdinaryGroups) {
    using TextFunction = OperatorFunction<TextAtom>;
    Solver<TextAtom> solver;
    solver.operators.quote_characters = "\"'";
    solver.operators.append(
        function_operator,
        std::make_shared<TextFunction>(
            function_operator, [](const std::string& name, const TextFunction::Arguments& arguments, BaseSettings*) {
                EXPECT_EQ(name, "outer");
                EXPECT_EQ(arguments.size(), 2U);
                return TextAtom(arguments.at(0)->value + "|" + arguments.at(1)->value);
            }
        )
    );
    solver.steps.steps.insert(solver.steps.steps.begin(), {GROUP_OPERATION, {function_operator}});
    for (const auto& test : std::vector<std::pair<std::string, std::string>>{
             {R"EXS(outer((')'), "b"))EXS", R"EXS(')'|"b")EXS"},
             {R"EXS(outer(("x,y"), "b"))EXS", R"EXS("x,y"|"b")EXS"},
             {R"EXS(outer((("x,)")), ('b')))EXS", R"EXS("x,)"|'b')EXS"}
         }) {
        EXPECT_EQ(solver.eval(test.first).value, test.second);
        CompositionGraph graph;
        EXPECT_EQ(solver.eval(test.first, &graph).value, test.second);
        const auto structural = build_composition_graph(test.first, solver.operators, solver.steps);
        compare(graph, graph.root, structural, structural.root);
    }
    EXPECT_THROW(solver.eval("outer(('unterminated), b)"), ParserException);
    EXPECT_THROW(build_composition_graph("outer(('unterminated), b)", solver.operators, solver.steps), ParserException);
}

TEST(NamedFunctions, QuoteParsingIsOptInForOperandDomains) {
    Solver<TextAtom> solver;
    using TextFunction = OperatorFunction<TextAtom>;
    solver.operators.append(
        function_operator,
        std::make_shared<TextFunction>(
            function_operator,
            [](const std::string&, const TextFunction::Arguments& arguments, BaseSettings*) { return *arguments.at(0); }
        )
    );
    solver.steps.steps.insert(solver.steps.steps.begin(), {GROUP_OPERATION, {function_operator}});
    for (const auto* expression : {"'", "''", "\""}) {
        EXPECT_EQ(solver.eval(expression).value, expression);
        CompositionGraph graph;
        EXPECT_EQ(solver.eval(expression, &graph).value, expression);
        EXPECT_EQ(graph.nodes.at(graph.root).text, expression);
        const auto structural = build_composition_graph(expression, solver.operators, solver.steps);
        compare(graph, graph.root, structural, structural.root);
    }
    EXPECT_EQ(solver.eval("(')").value, "'");
    EXPECT_EQ(solver.eval("('')").value, "''");
    EXPECT_EQ(solver.eval("(\")").value, "\"");
    EXPECT_EQ(solver.eval("identity(('))").value, "'");
    EXPECT_EQ(solver.eval("identity((''))").value, "''");
    EXPECT_EQ(solver.eval("identity((\"))").value, "\"");
    solver.operators.quote_characters = "\"";
    EXPECT_EQ(solver.eval("identity(('))").value, "'");
    EXPECT_EQ(solver.eval(R"(identity(("x,y")))").value, R"("x,y")");
}
