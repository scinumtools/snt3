#include "fixtures.h"
#include "pch_tests.h"

#include <cstddef>
#include <exception>
#include <memory>
#include <optional>
#include <snt/dip/dip.h>
#include <snt/dip/exceptions.h>
#include <snt/dip/inspect/inspector.h>
#include <snt/dip/solvers/numerical_solver.h>
#include <snt/val/values.h>
#include <stdexcept>
#include <string>
#include <utility>

using namespace snt;

class Functions : public FixtureFunctions {};

namespace {
    void add_expression_functions(dip::DIP& parser) {
        parser.add_function_value(
            "echo", [](const dip::Environment&, const dip::FunctionArguments& args) -> dip::ValueNodeData {
                if (args.size() != 1)
                    throw std::invalid_argument("echo requires one argument");
                return {args.front()->value->clone(), args.front()->units};
            }
        );
        parser.add_function_value(
            "sum", [](const dip::Environment&, const dip::FunctionArguments& args) -> dip::ValueNodeData {
                double result = 0;
                for (const auto& arg : args) {
                    if (!arg->value || arg->units || arg->value->get_size() != 1 ||
                        (arg->value_dtype & (core::DataType::Integer | core::DataType::Float)) == core::DataType::None)
                        throw std::invalid_argument("sum requires scalar numbers without units");
                    result += val::ArrayValueFloat64(arg->value.get()).get_value(0);
                }
                return {std::make_unique<val::ArrayValueFloat64>(result), std::nullopt};
            }
        );
    }
} // namespace

TEST(ExpressionFunctions, NestedNumericalCallsUseTheEnvironmentRegistry) {
    dip::DIP parser;
    add_expression_functions(parser);
    parser.add_function_value("zero", [](const dip::Environment&) -> dip::ValueNodeData {
        return {std::make_unique<val::ArrayValueFloat64>(0), std::nullopt};
    });
    parser.add_string(
        "answer float = (2 * sum(3, sum(4,5), zero()) + sqrt( 9 ))\n"
        "negative float = (sum(-2,3))\n"
        "direct float = sum(3, 4)\n"
        "expression float = (sum(3, 4))\n"
    );
    const auto env = parser.parse(true);
    EXPECT_DOUBLE_EQ(env["answer"].as<double>(), 27);
    EXPECT_DOUBLE_EQ(env["negative"].as<double>(), 1);
    EXPECT_DOUBLE_EQ(env["direct"].as<double>(), env["expression"].as<double>());
    const auto* event = dip::Inspector(env).graph().latest("?answer", dip::DependencyEventKind::Value);
    ASSERT_NE(event, nullptr);
    ASSERT_TRUE(event->composition.has_value());
    std::size_t sum_calls = 0;
    for (const auto& node : event->composition->nodes)
        sum_calls += node.text == "sum";
    EXPECT_EQ(sum_calls, 2U);
}

TEST(ExpressionFunctions, LogicalCallsSupportStringsBooleansComparisonsAndPredicates) {
    dip::DIP parser;
    add_expression_functions(parser);
    parser.add_string(R"DIPL(
flag bool = (echo(true) && echo(3 cm) > echo(20 mm))
same bool = (echo(echo("comma, close ) and \" quote")) == "comma, close ) and \" quote")
reverse bool = ("comma, close ) and \" quote" == echo("comma, close ) and \" quote"))
grouped bool = (echo(( "x,y)" )) == "x,y)")
finite bool = (all_finite(echo(3 m)) && ~echo(false))
)DIPL");
    const auto env = parser.parse();
    for (const auto* path : {"flag", "same", "reverse", "grouped", "finite"})
        EXPECT_TRUE(env[path].as<bool>()) << path;
}

TEST(ExpressionFunctions, ArgumentsPreserveTypesShapesAndUnitsWithoutAliasing) {
    dip::DIP parser;
    add_expression_functions(parser);
    parser.add_function_value(
        "inspect", [](const dip::Environment&, const dip::FunctionArguments& args) -> dip::ValueNodeData {
            EXPECT_EQ(args.at(0)->dtype, dip::NodeDtype::String);
            EXPECT_EQ(args.at(0)->value->to_string(), "\"quoted ) and ,\"");
            EXPECT_EQ(args.at(1)->value_dtype, core::DataType::Integer64);
            EXPECT_EQ(args.at(1)->value->to_string(), "-9223372036854775808");
            EXPECT_EQ(args.at(2)->value_dtype, core::DataType::Float64);
            EXPECT_EQ(args.at(3)->dtype, dip::NodeDtype::Boolean);
            EXPECT_EQ(args.at(4)->value_shape, val::Array::ShapeType({2, 2}));
            EXPECT_EQ(args.at(4)->dimension, val::Array::RangeType({{2, 2}, {2, 2}}));
            EXPECT_EQ(args.at(4)->units->to_string(), "cm");
            EXPECT_TRUE(args.at(4)->path.name.empty());
            auto result = args.at(4)->value->clone();
            args.at(4)->value = std::make_unique<val::ArrayValueInt64>(99);
            return {std::move(result), args.at(4)->units};
        }
    );
    parser.add_string(R"DIPL(
matrix int[2,2] = [[1,2],[3,4]] cm
result float[2,2] = (inspect("quoted ) and ,", -9223372036854775808, 2.5e-2, true, echo({?matrix})) + 1 cm) mm
selected int = (echo({?matrix}[1,0])) cm
angle float = (echo(1 ')) deg
)DIPL");
    const auto env = parser.parse();
    EXPECT_EQ(env.get_node("matrix")->value->to_string(), "[[1, 2], [3, 4]]");
    EXPECT_EQ(env.get_node("result")->value->to_string(), "[[20, 30], [40, 50]]");
    EXPECT_EQ(env["selected"].as<int>(), 3);
    EXPECT_NEAR(env["angle"].as<double>(), 1.0 / 60, 1e-14);
}

TEST(ExpressionFunctions, RelativeArgumentsModificationsOverridesAndDependencies) {
    dip::DIP parser;
    add_expression_functions(parser);
    parser.add_string(
        "$override\n  group.overridden = (echo({.scale}) * 3) m\n"
        "group\n"
        "  scale float = 2 cm\n"
        "  initial float = (echo(echo({.scale})) * 2) m\n"
        "  modified float = 0 m\n"
        "  modified = (echo({.scale})) m\n"
        "  overridden float = 0 m\n"
    );
    const auto env = parser.parse(true);
    EXPECT_DOUBLE_EQ(env["group.initial"].as<double>(), .04);
    EXPECT_DOUBLE_EQ(env["group.modified"].as<double>(), .02);
    EXPECT_DOUBLE_EQ(env["group.overridden"].as<double>(), .06);
    for (const auto* name : {"?group.initial", "?group.modified", "?group.overridden"}) {
        const auto edges = dip::Inspector(env).graph().dependencies(name);
        ASSERT_FALSE(edges.empty());
        EXPECT_EQ(edges.front().target, "?group.scale");
    }
}

TEST(ExpressionFunctions, RejectsInvalidCallsAndUndefinedValues) {
    for (const auto* call :
         {"missing()",
          "echo()",
          "echo(1,2)",
          "echo(1,)",
          "echo(,1)",
          "sum(true)",
          "echo({?absent})",
          "echo({?missing})",
          "nodes()",
          "undefined()"}) {
        SCOPED_TRACE(call);
        dip::DIP parser;
        add_expression_functions(parser);
        parser.add_function_nodes("nodes", [](const dip::Environment&) -> dip::ValueNode::ListType { return {}; });
        parser.add_function_value("undefined", [](const dip::Environment&) -> dip::ValueNodeData { return {}; });
        parser.add_string(std::string("absent float = none\nresult float = (") + call + ")\n");
        EXPECT_THROW(parser.parse(), std::exception);
    }
    dip::DIP mismatch;
    add_expression_functions(mismatch);
    mismatch.add_string("result float = (sum(1,2)) m\n");
    EXPECT_THROW(mismatch.parse(), dip::UnitException);
}

TEST(ExpressionFunctions, CallbackEvaluationDoesNotReplaceOuterSolverContext) {
    dip::DIP parser;
    add_expression_functions(parser);
    parser.add_function_value("nested", [](const dip::Environment&) -> dip::ValueNodeData {
        dip::DIP inner;
        inner.add_string("scale float = 100\nresult float = ({?scale} + 1)\n");
        const auto env = inner.parse();
        return {env.get_node("result")->value->clone(), std::nullopt};
    });
    parser.add_string("scale float = 2\nresult float = (nested() + echo({?scale}))\n");
    const auto env = parser.parse();
    EXPECT_DOUBLE_EQ(env["result"].as<double>(), 103);
}

TEST_F(Functions, LiteralArgumentsAreValueNodes) {
    dip::DIP parser;
    parser.add_function_value(
        "inspect", [](const dip::Environment&, const dip::FunctionArguments& args) -> dip::ValueNodeData {
            EXPECT_EQ(args.size(), 7);
            EXPECT_EQ(args.at(0)->dtype, dip::NodeDtype::String);
            EXPECT_EQ(args.at(0)->value_raw.front(), "comma, close ) and quote \"");
            EXPECT_EQ(args.at(1)->value->to_string(), "-9223372036854775808");
            EXPECT_EQ(args.at(2)->value->to_string(), "0.025");
            EXPECT_EQ(args.at(3)->value->to_string(), "true");
            EXPECT_EQ(args.at(4)->value->to_string(), "false");
            EXPECT_EQ(args.at(5)->value->to_string(), "\"\"");
            EXPECT_EQ(args.at(6)->units->to_string(), "cm");
            EXPECT_TRUE(args.at(0)->path.name.empty());
            return {args.at(6)->value->clone(), args.at(6)->units};
        }
    );
    parser.add_string(
        "value float = inspect(\"comma, close ) and quote \\\"\", -9223372036854775808, 2.5e-2, true, false, \"\", 3 "
        "cm) m\n"
    );
    EXPECT_EQ(parser.parse().get_node("value")->value->to_string(), "0.03");
}

TEST_F(Functions, ReferenceArgumentsRetainNodeDataAndAreIndependent) {
    dip::DIP parser;
    parser.add_function_value(
        "inspect", [](const dip::Environment&, const dip::FunctionArguments& args) -> dip::ValueNodeData {
            EXPECT_EQ(args.at(0)->path.name, "matrix");
            EXPECT_EQ(args.at(0)->dimension, val::Array::RangeType({{2, 2}, {2, 2}}));
            EXPECT_EQ(args.at(0)->metadata.description, "original matrix");
            EXPECT_EQ(args.at(0)->units->to_string(), "cm");
            EXPECT_EQ(args.at(1)->value, nullptr);
            args.at(0)->metadata.description = "changed snapshot";
            args.at(0)->value = std::make_unique<val::ArrayValueInt64>(9);
            return {std::make_unique<val::ArrayValueInt64>(1), std::nullopt};
        }
    );
    parser.add_string(
        "matrix int[2,2] = [[1,2],[3,4]] cm\n"
        "  ?descr \"original matrix\"\n"
        "absent str[2] = none\n"
        "result int = inspect({?matrix}, {?absent})\n"
    );
    const auto env = parser.parse(true);
    EXPECT_EQ(env.get_node("matrix")->value->to_string(), "[[1, 2], [3, 4]]");
    EXPECT_EQ(env.get_node("matrix")->metadata.description, "original matrix");
    bool recorded = false;
    for (const auto& event : dip::Inspector(env).graph().events)
        for (const auto& input : event.reads)
            recorded |= input.target == "?matrix";
    EXPECT_TRUE(recorded);
}

TEST_F(Functions, RelativeArgumentsInDefinitionsModificationsAndOverrides) {
    dip::DIP parser;
    parser.add_function_value(
        "echo", [](const dip::Environment&, const dip::FunctionArguments& args) -> dip::ValueNodeData {
            return {args.at(0)->value->clone(), args.at(0)->units};
        }
    );
    parser.add_string(
        "$override\n  group.overridden = echo({.scale})\n"
        "group\n"
        "  scale float = 2 cm\n"
        "  initial float = echo({.scale}) m\n"
        "  modified float = 0 m\n"
        "  modified = echo({.scale}) m\n"
        "  overridden float = 0 m\n"
    );
    const auto env = parser.parse();
    for (const auto name : {"initial", "modified", "overridden"})
        EXPECT_EQ(env.get_node(std::string("group.") + name)->value->to_string(), "0.02");
}

TEST_F(Functions, NodeImportsAndTablesAcceptArguments) {
    dip::DIP parser;
    parser.add_function_nodes("make_nodes", [](const dip::Environment&, const dip::FunctionArguments& args) {
        auto node = std::dynamic_pointer_cast<dip::ValueNode>(args.at(0)->clone(dip::Path("value")));
        return dip::ValueNode::ListType{node};
    });
    parser.add_string(
        "source int = 7\nimported make_nodes({?source})\ntabulated table = make_nodes(9)\n", "function_calls.dip"
    );
    const auto env = parser.parse();
    EXPECT_EQ(env.get_node("imported.value")->value->to_string(), "7");
    EXPECT_EQ(env.get_node("tabulated.value")->value->to_string(), "9");
    EXPECT_EQ(env.get_node("imported.value")->line.source.name, "function_calls.dip");
    EXPECT_EQ(env.get_node("tabulated.value")->line.source.name, "function_calls.dip");
    EXPECT_EQ(env.get_node("imported.value")->line.source.line_number, 2U);
    EXPECT_EQ(env.get_node("tabulated.value")->line.source.line_number, 3U);
}

TEST_F(Functions, InvalidArgumentsFailBeforeCallbackExecution) {
    for (const auto* argument :
         {",",
          "1,",
          "1,,2",
          "\"a\" \"b\"",
          "word",
          "1 + 2",
          "1 cm extra",
          "[1,2]",
          "nested()",
          "{?missing}",
          "{?group.}",
          "{?}",
          "{source}"}) {
        SCOPED_TRACE(argument);
        int calls = 0;
        dip::DIP parser;
        parser.add_function_value(
            "check", [&](const dip::Environment&, const dip::FunctionArguments&) -> dip::ValueNodeData {
                ++calls;
                return {std::make_unique<val::ArrayValueInt64>(1), std::nullopt};
            }
        );
        parser.add_string(std::string("value int = check(") + argument + ")\n");
        EXPECT_THROW(parser.parse(), dip::Exception);
        EXPECT_EQ(calls, 0);
    }
}

TEST_F(Functions, LegacyCallbacksRejectExplicitArguments) {
    dip::DIP parser;
    parser.add_function_value("legacy", FixtureFunctions::get_scalar_integer);
    parser.add_string("value int = legacy(1)\n");
    EXPECT_THROW(parser.parse(), dip::EnvironmentException);
}

TEST_F(Functions, TraceIdentifiers) {
    dip::FunctionList functions;
    functions.append_value("scalar_value", FixtureFunctions::get_scalar_boolean, "DIP0");
    functions.append_nodes("scalar_nodes", FixtureFunctions::get_scalar_nodes, "DIP0");

    const dip::EnvFunction& value = functions.get_value_info("scalar_value");
    EXPECT_EQ(value.name, "scalar_value");
    EXPECT_EQ(value.kind, dip::FunctionKind::Value);
    EXPECT_EQ(value.id, "DIP0_FUNCTION0");

    const dip::EnvFunction& nodes = functions.get_nodes_info("scalar_nodes");
    EXPECT_EQ(nodes.name, "scalar_nodes");
    EXPECT_EQ(nodes.kind, dip::FunctionKind::Nodes);
    EXPECT_EQ(nodes.id, "DIP0_FUNCTION1");
}

TEST_F(Functions, BooleanValues) {

    // define scalar
    dip::DIP d;
    d.add_function_value("scalar_value", FixtureFunctions::get_scalar_boolean);
    d.add_function_value("array_value", FixtureFunctions::get_array_boolean);
    d.add_string("foo bool = scalar_value()");
    d.add_string("bar bool[3] = array_value()");
    dip::Environment env = d.parse();
    EXPECT_EQ(env.nodes.size(), 2);

    dip::ValueNode::PointerType vnode = env.nodes.at(0);
    EXPECT_EQ(vnode->path.name, "foo");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "true");

    vnode = env.nodes.at(1);
    EXPECT_EQ(vnode->path.name, "bar");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "[false, true, false]");
}

TEST_F(Functions, IntegerValues) {

    // define scalar
    dip::DIP d;
    d.add_function_value("scalar_value", FixtureFunctions::get_scalar_integer);
    d.add_function_value("array_value", FixtureFunctions::get_array_integer);
    d.add_string("foo int = scalar_value()");
    d.add_string("bar int[2,2] = array_value()");
    dip::Environment env = d.parse();
    EXPECT_EQ(env.nodes.size(), 2);

    dip::ValueNode::PointerType vnode = env.nodes.at(0);
    EXPECT_EQ(vnode->path.name, "foo");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "2");

    vnode = env.nodes.at(1);
    EXPECT_EQ(vnode->path.name, "bar");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "[[2, 3], [4, 5]]");
}

TEST_F(Functions, FloatValues) {

    // define scalar
    dip::DIP d;
    d.add_function_value("scalar_value", FixtureFunctions::get_scalar_double);
    d.add_function_value("array_value", FixtureFunctions::get_array_double);
    d.add_string("foo float = scalar_value()");
    d.add_string("bar float[3] = array_value()");
    dip::Environment env = d.parse();
    EXPECT_EQ(env.nodes.size(), 2);

    dip::ValueNode::PointerType vnode = env.nodes.at(0);
    EXPECT_EQ(vnode->path.name, "foo");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "2.34e5");

    vnode = env.nodes.at(1);
    EXPECT_EQ(vnode->path.name, "bar");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "[2.34e5, 3.45e6, 4.56e7]");
}

TEST_F(Functions, StringValues) {

    // define scalar
    dip::DIP d;
    d.add_function_value("scalar_value", FixtureFunctions::get_scalar_string);
    d.add_function_value("array_value", FixtureFunctions::get_array_string);
    d.add_string("foo str = scalar_value()");
    d.add_string("bar str[3] = array_value()");
    dip::Environment env = d.parse();
    EXPECT_EQ(env.nodes.size(), 2);

    dip::ValueNode::PointerType vnode = env.nodes.at(0);
    EXPECT_EQ(vnode->path.name, "foo");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "\"string\"");

    vnode = env.nodes.at(1);
    EXPECT_EQ(vnode->path.name, "bar");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "[\"foo\", \"bar\", \"baz\"]");
}

TEST_F(Functions, DataTypeConversion) {

    // returning incompatible value
    dip::DIP d;
    d.add_function_value("foo", FixtureFunctions::get_scalar_boolean);
    d.add_string("bar str = foo()");
    dip::Environment env = d.parse();
    EXPECT_EQ(env.nodes.size(), 1);

    dip::ValueNode::PointerType vnode = env.nodes.at(0);
    EXPECT_EQ(vnode->path.name, "bar");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "\"true\"");
}

TEST_F(Functions, ExceptionDimension) {

    // returning incompatible value
    dip::DIP d;
    d.add_function_value("foo", FixtureFunctions::get_array_string);
    d.add_string("bar str = foo()");
    try {
        d.parse();
        FAIL() << "Expected dip::SyntaxException";
    } catch (const dip::SyntaxException& e) {
        EXPECT_EQ(e.info().message, "Array assigned to scalar");
        EXPECT_EQ(
            e.info().details, "The resulting value contains multiple elements but the node is defined as a scalar."
        );
        EXPECT_EQ(
            e.info().suggestion,
            "Assign a single-element value to the scalar node, or define the node with a dimension to accept an array."
        );
    } catch (...) {
        FAIL() << "Expected dip::SyntaxException";
    }
}

TEST_F(Functions, TableNodes) {

    dip::DIP d;
    d.add_function_nodes("scalar_nodes", FixtureFunctions::get_scalar_nodes);
    d.add_function_nodes("array_nodes", FixtureFunctions::get_array_nodes);
    d.add_string("foo table = scalar_nodes()");
    d.add_string("bar table = array_nodes()");
    dip::Environment env = d.parse();
    EXPECT_EQ(env.nodes.size(), 8);

    dip::ValueNode::PointerType vnode = env.nodes.at(0);
    EXPECT_EQ(vnode->path.name, "foo.scalar_bool");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "false");

    vnode = env.nodes.at(1);
    EXPECT_EQ(vnode->path.name, "foo.scalar_int");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "1");

    vnode = env.nodes.at(2);
    EXPECT_EQ(vnode->path.name, "foo.scalar_double");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "2.34e5");

    vnode = env.nodes.at(3);
    EXPECT_EQ(vnode->path.name, "foo.scalar_str");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "\"baz_value\"");

    vnode = env.nodes.at(4);
    EXPECT_EQ(vnode->path.name, "bar.array_bool");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "[false, true, false]");

    vnode = env.nodes.at(5);
    EXPECT_EQ(vnode->path.name, "bar.array_int");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "[[1, 2], [3, 4]]");

    vnode = env.nodes.at(6);
    EXPECT_EQ(vnode->path.name, "bar.array_double");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "[2.34e5, 3.45e6, 4.56e7]");

    vnode = env.nodes.at(7);
    EXPECT_EQ(vnode->path.name, "bar.array_str");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "[\"foo\", \"bar\", \"baz\"]");
}

TEST_F(Functions, ImportNodes) {

    dip::DIP d;
    d.add_function_nodes("scalar_nodes", FixtureFunctions::get_scalar_nodes);
    d.add_function_nodes("array_nodes", FixtureFunctions::get_array_nodes);
    d.add_string("foo");
    d.add_string("  scalar_nodes()");
    d.add_string("bar array_nodes()");
    dip::Environment env = d.parse();
    EXPECT_EQ(env.nodes.size(), 8);

    dip::ValueNode::PointerType vnode = env.nodes.at(0);
    EXPECT_EQ(vnode->path.name, "foo.scalar_bool");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "false");

    vnode = env.nodes.at(1);
    EXPECT_EQ(vnode->path.name, "foo.scalar_int");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "1");

    vnode = env.nodes.at(2);
    EXPECT_EQ(vnode->path.name, "foo.scalar_double");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "2.34e5");

    vnode = env.nodes.at(3);
    EXPECT_EQ(vnode->path.name, "foo.scalar_str");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "\"baz_value\"");

    vnode = env.nodes.at(4);
    EXPECT_EQ(vnode->path.name, "bar.array_bool");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "[false, true, false]");

    vnode = env.nodes.at(5);
    EXPECT_EQ(vnode->path.name, "bar.array_int");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "[[1, 2], [3, 4]]");

    vnode = env.nodes.at(6);
    EXPECT_EQ(vnode->path.name, "bar.array_double");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "[2.34e5, 3.45e6, 4.56e7]");

    vnode = env.nodes.at(7);
    EXPECT_EQ(vnode->path.name, "bar.array_str");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->value->to_string(), "[\"foo\", \"bar\", \"baz\"]");
}

TEST_F(Functions, Quantities) {

    dip::DIP d;
    d.add_function_nodes("quantity_nodes", FixtureFunctions::get_quantity_nodes);
    d.add_string("foo quantity_nodes()");
    dip::Environment env = d.parse();
    EXPECT_EQ(env.nodes.size(), 2);

    dip::ValueNode::PointerType vnode = env.nodes.at(0);
    EXPECT_EQ(vnode->path.name, "foo.quantity_int");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->to_string(), "1 cm");
    EXPECT_TRUE(vnode->value);
    EXPECT_EQ(vnode->value->to_string(), "1");
    EXPECT_TRUE(vnode->units);
    EXPECT_EQ(vnode->units->to_string(), "cm");

    vnode = env.nodes.at(1);
    EXPECT_EQ(vnode->path.name, "foo.quantity_double");
    EXPECT_TRUE(vnode);
    EXPECT_EQ(vnode->to_string(), "2.34e5 kg");
    EXPECT_TRUE(vnode->value);
    EXPECT_EQ(vnode->value->to_string(), "2.34e5");
    EXPECT_TRUE(vnode->units);
    EXPECT_EQ(vnode->units->to_string(), "kg");
}
