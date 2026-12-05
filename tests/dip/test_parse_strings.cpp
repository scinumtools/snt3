#include "pch_tests.h"

#include <iostream>
#include <limits>
#include <snt/dip/cursor.h>
#include <snt/dip/dip.h>
#include <string>
#include <vector>

using namespace snt;

TEST(ParseStrings, BlockQuotes) {

    dip::DIP d;
    d.add_string("foo str = \"\"\"");
    d.add_string("bar1");
    d.add_string("bar2");
    d.add_string("\"\"\"");
    d.add_string("bar str = \"\"\" \"\"\"");
    dip::Environment env = d.parse();
    EXPECT_EQ(env.nodes.size(), 2);

    dip::BaseNode::PointerType node = env.nodes.at(0);
    EXPECT_EQ(node->path.name, "foo");
    EXPECT_EQ(node->value_raw.at(0), "\nbar1\nbar2\n");
    node = env.nodes.at(1);
    EXPECT_EQ(node->path.name, "bar");
    EXPECT_EQ(node->value_raw.at(0), " ");
}

TEST(ParseStrings, EscapeSymbols) {

    dip::DIP d;
    d.add_string("foo str = \"\"\"foo \\\" foo ' foo \\n foo\"\"\"");
    d.add_string("bar str = \"bar \\\" bar ' bar \\n bar\"");
    dip::Environment env = d.parse();
    EXPECT_EQ(env.nodes.size(), 2);

    dip::BaseNode::PointerType node = env.nodes.at(0);
    EXPECT_EQ(node->path.name, "foo");
    EXPECT_EQ(node->value_raw.at(0), "foo \" foo ' foo \n foo");
    node = env.nodes.at(1);
    EXPECT_EQ(node->path.name, "bar");
    EXPECT_EQ(node->value_raw.at(0), "bar \" bar ' bar \n bar");
}

TEST(ParseStrings, CommentSymbol) {

    dip::DIP d;
    d.add_string("foo str = \"bar#baz\" # comment");
    d.add_string("baz str[:] = [\"foo#\",\"bar\"] # comment");
    dip::Environment env = d.parse();
    EXPECT_EQ(env.nodes.size(), 2);

    dip::BaseNode::PointerType node = env.nodes.at(0);
    EXPECT_EQ(node->path.name, "foo");
    EXPECT_EQ(node->value_raw.at(0), "bar#baz");
    node = env.nodes.at(1);
    EXPECT_EQ(node->path.name, "baz");
    EXPECT_EQ(node->value_raw, val::Array::StringType({"foo#", "bar"}));
}

TEST(ParseStrings, ArrayValuesEndingInBackslash) {
    dip::DIP parser;
    parser.add_string(R"dipl(values str[3] = ["quote\"", "slash\\", "line\n"]
)dipl");
    const auto env = parser.parse();
    EXPECT_EQ(env["values"].as<std::vector<std::string>>(), (std::vector<std::string>{"quote\"", "slash\\", "line\n"}));
}

TEST(ParseStrings, EscapesPreserveControlsUnicodeAndLiteralMarkers) {
    dip::DIP parser;
    parser.add_string(R"dipl(values str[6] = ["\t", "\r", "\u0001", "\u03b1", "\ud83d\ude00", "Z@0;"]
)dipl");
    const auto env = parser.parse();
    EXPECT_EQ(
        env["values"].as<std::vector<std::string>>(), (std::vector<std::string>{"\t", "\r", "\x01", "α", "😀", "Z@0;"})
    );
}

TEST(ParseStrings, AdjacentQuotedSegments) {
    dip::DIP d;
    d.add_string(
        "message str = (\n"
        "  \"string 1\\n\"\n"
        "  \"string 2\\n\"\n"
        "  \"string 3\"\n"
        ")\n"
        "literal str = (\"{{?message}}\" \" stays literal\")\n"
        "punctuation str = (\"(inside)\" \" and \\\"quoted\\\"\")\n"
    );
    const auto env = d.parse();
    EXPECT_EQ(env["message"].as<std::string>(), "string 1\nstring 2\nstring 3");
    EXPECT_EQ(env["literal"].as<std::string>(), "{{?message}} stays literal");
    EXPECT_EQ(env["punctuation"].as<std::string>(), "(inside) and \"quoted\"");
}

TEST(ParseStrings, AdjacentQuotedSegmentsRejectInvalidContent) {
    for (const auto& expression : {"()", "(\"ok\" + \"no\")", "(\"ok\" missing)"}) {
        dip::DIP d;
        d.add_string(std::string("message str = ") + expression);
        EXPECT_ANY_THROW(d.parse());
    }
}
