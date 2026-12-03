#include "pch_tests.h"

#include <iostream>
#include <limits>
#include <snt/dip/dip.h>
#include <snt/dip/exceptions.h>
#include <snt/dip/nodes/node_float.h>

using namespace snt;

TEST(ParseNone, Definition) {

    dip::DIP d;
    d.add_string("jerk bool = none");
    d.add_string("snap int = none");
    d.add_string("crackle float = none");
    d.add_string("pop str = none");
    dip::Environment env = d.parse();

    dip::ValueNode::PointerType vnode = env.nodes.at(0);
    EXPECT_EQ(vnode->value_raw.size(), 0);
    EXPECT_EQ(vnode->value, nullptr);
    EXPECT_EQ(vnode->to_string(), "none");
    EXPECT_EQ(env.get_value(0), nullptr);
    EXPECT_EQ(env.request_node_data("?jerk").value, nullptr);

    vnode = env.nodes.at(1);
    EXPECT_EQ(vnode->value_raw.size(), 0);
    EXPECT_EQ(vnode->value, nullptr);
    EXPECT_EQ(vnode->to_string(), "none");

    vnode = env.nodes.at(2);
    EXPECT_EQ(vnode->value_raw.size(), 0);
    EXPECT_EQ(vnode->value, nullptr);
    EXPECT_EQ(vnode->to_string(), "none");

    vnode = env.nodes.at(3);
    EXPECT_EQ(vnode->value_raw.size(), 0);
    EXPECT_EQ(vnode->value, nullptr);
    EXPECT_EQ(vnode->to_string(), "none");
}

TEST(ParseNone, Arrays) {

    // test definition of arbitrary long arrays
    {
        dip::DIP d;
        d.add_string("jerk bool[:] = none");
        d.add_string("snap int[:] = none");
        d.add_string("crackle float[:] = none");
        d.add_string("pop str[:] = none");
        dip::Environment env = d.parse();

        dip::ValueNode::PointerType vnode = env.nodes.at(0);
        EXPECT_EQ(vnode->value_raw.size(), 0);
        EXPECT_EQ(vnode->value, nullptr);
        EXPECT_EQ(vnode->to_string(), "none");

        vnode = env.nodes.at(1);
        EXPECT_EQ(vnode->value_raw.size(), 0);
        EXPECT_EQ(vnode->value, nullptr);
        EXPECT_EQ(vnode->to_string(), "none");

        vnode = env.nodes.at(2);
        EXPECT_EQ(vnode->value_raw.size(), 0);
        EXPECT_EQ(vnode->value, nullptr);
        EXPECT_EQ(vnode->to_string(), "none");

        vnode = env.nodes.at(3);
        EXPECT_EQ(vnode->value_raw.size(), 0);
        EXPECT_EQ(vnode->value, nullptr);
        EXPECT_EQ(vnode->to_string(), "none");
    }
}

TEST(ParseNone, ConstrainedArrays) {
    for (const std::string type : {"bool", "int", "uint8", "float32", "str"}) {
        for (const std::string shape : {"[3]", "[1,2]", "[3:]", "[2:4,3]"}) {
            SCOPED_TRACE(type + shape);
            dip::DIP parser;
            parser.add_string("value " + type + shape + " = none\n");
            const auto env = parser.parse();
            const auto node = env.get_node("value");
            EXPECT_EQ(node->value, nullptr);
            EXPECT_EQ(node->value_origin, dip::ValueOrigin::None);
            EXPECT_TRUE(node->value_raw.empty());
            EXPECT_TRUE(node->value_shape.empty());
            EXPECT_FALSE(node->dimension.empty());
            EXPECT_EQ(node->to_string(), "none");
        }
    }
}

TEST(ParseNone, ShapeConstraintsApplyWhenAssigningAnArray) {
    dip::DIP valid;
    valid.add_string("value int[2,3] = none\nvalue = [[1,2,3],[4,5,6]]\n");
    const auto env = valid.parse();
    EXPECT_EQ(env.get_node("value")->value->to_string(), "[[1, 2, 3], [4, 5, 6]]");
    EXPECT_EQ(env.get_node("value")->dimension, val::Array::RangeType({{2, 2}, {3, 3}}));

    for (const std::string value : {"[]", "[1,2,3]", "[[1,2,3]]", "[[1,2],[3,4]]"}) {
        SCOPED_TRACE(value);
        dip::DIP invalid;
        invalid.add_string("value int[2,3] = none\nvalue = " + value + "\n");
        EXPECT_THROW(invalid.parse(), dip::SyntaxException);
    }
}

TEST(ParseNone, EmptyArrayStillHasToSatisfyShapeConstraints) {
    for (const std::string type : {"bool", "int", "float", "str"}) {
        SCOPED_TRACE(type);
        dip::DIP parser;
        parser.add_string("value " + type + "[1,2] = []\n");
        EXPECT_THROW(parser.parse(), dip::SyntaxException);
    }
}

TEST(ParseNone, ConstrainedArrayOverride) {
    dip::DIP parser;
    parser.add_string("$override\n  value = none\nvalue float[2,3] = [[1,2,3],[4,5,6]] m\n");
    const auto env = parser.parse();
    const auto node = env.get_node("value");
    EXPECT_EQ(node->value, nullptr);
    EXPECT_TRUE(node->override);
    EXPECT_EQ(node->dimension, val::Array::RangeType({{2, 2}, {3, 3}}));
    ASSERT_TRUE(node->units);
    EXPECT_EQ(node->units->to_string(), "m");
}

TEST(ParseNone, ConstrainedArraySchema) {
    dip::DIP parser;
    parser.add_schema_string("settings", "value int[2,3] = none\n");
    parser.add_string("record : settings\n");
    const auto env = parser.parse();
    const auto node = env.get_node("record.value");
    EXPECT_EQ(node->value, nullptr);
    EXPECT_EQ(node->dimension, val::Array::RangeType({{2, 2}, {3, 3}}));
}
