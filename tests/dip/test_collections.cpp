#include "pch_tests.h"

#include <limits>
#include <snt/dip/cursor.h>
#include <snt/dip/dip.h>
#include <string>
#include <utility>
#include <vector>

using namespace snt;

TEST(Collections, MapItems) {

    dip::DIP d;
    d.add_string("foo.fee[bar]");
    d.add_string("  baz int = 3");
    d.add_string("  jerk.snap[crackle]");
    d.add_string("    pop int = 4");
    d.add_string("  jerk.snap[jolt]");
    d.add_string("    surge int = 5");
    dip::Environment env = d.parse();

    // test nodes
    EXPECT_EQ(env.nodes.size(), 3);
    dip::BaseNode::PointerType node = env.nodes.at(0);
    EXPECT_EQ(node->path.name, "foo.fee[bar].baz");
    node = env.nodes.at(1);
    EXPECT_EQ(node->path.name, "foo.fee[bar].jerk.snap[crackle].pop");
    node = env.nodes.at(2);
    EXPECT_EQ(node->path.name, "foo.fee[bar].jerk.snap[jolt].surge");

    // test collections
    std::unordered_map<std::string, dip::Collection> collections = env.hierarchy.get_collections();
    EXPECT_EQ(collections.size(), 8);
    {
        auto cl = collections.find("foo.fee");
        EXPECT_NE(cl, collections.end());
        EXPECT_EQ(cl->second.kind, dip::Path::Kind::Map);
        EXPECT_EQ(cl->second.items, std::vector<std::string>({"bar"}));
    }
    {
        auto cl = collections.find("foo.fee[bar].jerk.snap");
        EXPECT_TRUE(cl != collections.end());
        EXPECT_EQ(cl->second.kind, dip::Path::Kind::Map);
        EXPECT_EQ(cl->second.items, std::vector<std::string>({"crackle", "jolt"}));
    }
}

TEST(Collections, ListItems) {

    dip::DIP d;
    d.add_string("foo.fee[]");
    d.add_string("  baz int = 3");
    d.add_string("  jerk.snap[]");
    d.add_string("    pop int = 4");
    d.add_string("  jerk.snap[]");
    d.add_string("    surge int = 5");
    dip::Environment env = d.parse();

    // test nodes
    EXPECT_EQ(env.nodes.size(), 3);
    dip::BaseNode::PointerType node = env.nodes.at(0);
    EXPECT_EQ(node->path.name, "foo.fee[0].baz");
    node = env.nodes.at(1);
    EXPECT_EQ(node->path.name, "foo.fee[0].jerk.snap[0].pop");
    node = env.nodes.at(2);
    EXPECT_EQ(node->path.name, "foo.fee[0].jerk.snap[1].surge");

    // test collections
    std::unordered_map<std::string, dip::Collection> collections = env.hierarchy.get_collections();
    EXPECT_EQ(collections.size(), 8);
    {
        auto cl = collections.find("foo.fee");
        EXPECT_NE(cl, collections.end());
        EXPECT_EQ(cl->second.kind, dip::Path::Kind::List);
        EXPECT_EQ(cl->second.items, std::vector<std::string>({"0"}));
    }
    {
        auto cl = collections.find("foo.fee[0].jerk.snap");
        EXPECT_TRUE(cl != collections.end());
        EXPECT_EQ(cl->second.kind, dip::Path::Kind::List);
        EXPECT_EQ(cl->second.items, std::vector<std::string>({"0", "1"}));
    }
}

TEST(Collections, RejectValueCollectionItems) {
    dip::DIP map;
    map.add_string("items[key] int = 1");
    EXPECT_THROW(map.parse(), dip::SyntaxException);

    dip::DIP list;
    list.add_string("items[] bool = true");
    EXPECT_THROW(list.parse(), dip::SyntaxException);
}

TEST(Collections, IndexedListItemModification) {
    dip::DIP parser;
    parser.add_string(
        "softenings list\n"
        "softenings[]\n"
        "  length float = 1 cm\n"
        "softenings[]\n"
        "  length float = 2 cm\n"
        "softenings[1]\n"
        "  length = 3 cm\n"
        "table[2026]\n"
        "  value int = 1\n"
    );
    const dip::Environment env = parser.parse();
    EXPECT_DOUBLE_EQ(env["softenings[1].length"].as<double>(), 3.0);
    EXPECT_EQ(env.hierarchy.get_collection("table").kind, dip::Path::Kind::Map);
    EXPECT_EQ(env["table[2026].value"].as<int64_t>(), 1);

    dip::DIP out_of_range;
    out_of_range.add_string(
        "softenings[]\n"
        "  length float = 1 cm\n"
        "softenings[2]\n"
        "  length = 3 cm\n"
    );
    EXPECT_THROW(out_of_range.parse(), dip::EnvironmentException);
}

TEST(Collections, IndexedListItemSchemaModification) {
    dip::DIP parser;
    parser.add_string(
        "$schema softening\n"
        "  length float = 0 cm\n"
        "softenings list : softening\n"
        "softenings[]\n"
        "  length = 1 cm\n"
        "softenings[]\n"
        "  length = 2 cm\n"
        "softenings[1]\n"
        "  length = 3 cm\n"
    );
    const dip::Environment env = parser.parse();
    EXPECT_DOUBLE_EQ(env["softenings[1].length"].as<double>(), 3.0);
}

TEST(Collections, Declarations) {

    // declare only
    dip::DIP d;
    d.add_string(
        "foo\n"
        "  bar.baz map\n"
        "snap\n"
        "  crackle.pop list"
    );
    dip::Environment env = d.parse();
    EXPECT_EQ(env.nodes.size(), 0);
    EXPECT_EQ(env.hierarchy.num_collections(), 4);

    dip::Collection col = env.hierarchy.get_collection("foo.bar.baz");
    EXPECT_EQ(col.kind, dip::Path::Kind::Map);

    col = env.hierarchy.get_collection("snap.crackle.pop");
    EXPECT_EQ(col.kind, dip::Path::Kind::List);

    // declare and added items
    d = dip::DIP();
    d.add_string(
        "foo\n"
        "  bar map\n"
        "  bar[baz]\n"
        "    mut int = 3\n"
        "snap\n"
        "  crackle list\n"
        "  crackle[]\n"
        "    pow float = 1.23\n"
    );
    env = d.parse();
    EXPECT_EQ(env.nodes.size(), 2);
    EXPECT_EQ(env.hierarchy.num_collections(), 8);

    col = env.hierarchy.get_collection("foo.bar");
    EXPECT_EQ(col.items.size(), 1);
    EXPECT_EQ(col.kind, dip::Path::Kind::Map);

    col = env.hierarchy.get_collection("snap.crackle");
    EXPECT_EQ(col.items.size(), 1);
    EXPECT_EQ(col.kind, dip::Path::Kind::List);
}

TEST(Collections, MapShapeConstrainsMemberCount) {
    dip::DIP valid;
    valid.add_string(
        "labels map[2]\n"
        "labels[alpha]\n"
        "  value int = 1\n"
        "labels[beta]\n"
        "  value int = 2\n"
    );
    const dip::Environment env = valid.parse();
    const dip::Collection& collection = env.hierarchy.get_collection("labels");
    EXPECT_EQ(collection.dimension, (val::Array::RangeType{{2, 2}}));
    EXPECT_EQ(collection.shape, (val::Array::ShapeType{2}));

    dip::DIP too_small;
    too_small.add_string(
        "labels map[2]\n"
        "labels[alpha]\n"
        "  value int = 1\n"
    );
    EXPECT_THROW(too_small.parse(), dip::EnvironmentException);

    dip::DIP too_large;
    too_large.add_string(
        "labels map[:1]\n"
        "labels[alpha]\n"
        "  value int = 1\n"
        "labels[beta]\n"
        "  value int = 2\n"
    );
    EXPECT_THROW(too_large.parse(), dip::EnvironmentException);

    dip::DIP wrong_rank;
    wrong_rank.add_string("labels map[2,2]\n");
    EXPECT_THROW(wrong_rank.parse(), dip::EnvironmentException);
}

TEST(Collections, ListsFinalizeDenseRowMajorCoordinates) {
    dip::DIP parser;
    parser.add_string("grid list[2,2]\n");
    for (const auto& [i, j] : std::vector<std::pair<int, int>>{{1, 1}, {0, 1}, {0, 0}, {1, 0}}) {
        parser.add_string(
            "grid[" + std::to_string(i) + "," + std::to_string(j) + "]\n" +
            "  value int = " + std::to_string(i * 2 + j) + "\n"
        );
    }
    parser.add_string("selected int = {?grid[1,0].value}\n");
    const dip::Environment env = parser.parse();
    const dip::Collection& collection = env.hierarchy.get_collection("grid");
    EXPECT_EQ(collection.dimension, (val::Array::RangeType{{2, 2}, {2, 2}}));
    EXPECT_EQ(collection.shape, (val::Array::ShapeType{2, 2}));
    EXPECT_EQ(collection.strides, (std::vector<size_t>{2, 1}));
    EXPECT_EQ(collection.items, (std::vector<std::string>{"0,0", "0,1", "1,0", "1,1"}));
    EXPECT_EQ(env["grid[1,0].value"].as<int64_t>(), 2);
    EXPECT_EQ(env["selected"].as<int64_t>(), 2);

    const auto entries = env["grid"].entries();
    ASSERT_EQ(entries.size(), 4);
    EXPECT_EQ(entries[0].indices, (std::vector<size_t>{0, 0}));
    EXPECT_EQ(entries[2].indices, (std::vector<size_t>{1, 0}));
    EXPECT_FALSE(entries[2].index.has_value());
    EXPECT_EQ(env["grid"].entry_names(), (std::vector<std::string>{"0,0", "0,1", "1,0", "1,1"}));
}

TEST(Collections, ListsRejectInvalidShapes) {
    dip::DIP missing;
    missing.add_string(
        "grid list[2,2]\n"
        "grid[0,0]\n"
        "  value int = 1\n"
    );
    EXPECT_THROW(missing.parse(), dip::EnvironmentException);

    dip::DIP out_of_range;
    out_of_range.add_string(
        "grid list[2,2]\n"
        "grid[2,0]\n"
        "  value int = 1\n"
    );
    EXPECT_THROW(out_of_range.parse(), dip::EnvironmentException);

    dip::DIP wrong_rank;
    wrong_rank.add_string(
        "grid list[2,2]\n"
        "grid[1]\n"
        "  value int = 1\n"
    );
    EXPECT_THROW(wrong_rank.parse(), dip::EnvironmentException);

    dip::DIP append_multidimensional;
    append_multidimensional.add_string(
        "grid list[2,2]\n"
        "grid[]\n"
        "  value int = 1\n"
    );
    EXPECT_THROW(append_multidimensional.parse(), dip::EnvironmentException);
}

TEST(Collections, ListShapeRangesAcceptInferredExtents) {
    dip::DIP parser;
    parser.add_string("grid list[2,:2]\n");
    for (const auto& [i, j] : std::vector<std::pair<int, int>>{{0, 0}, {0, 1}, {1, 0}, {1, 1}}) {
        parser.add_string(
            "grid[" + std::to_string(i) + "," + std::to_string(j) + "]\n" +
            "  value int = " + std::to_string(i * 2 + j) + "\n"
        );
    }
    const dip::Environment env = parser.parse();
    const dip::Collection& collection = env.hierarchy.get_collection("grid");
    EXPECT_EQ(collection.dimension, (val::Array::RangeType{{2, 2}, {0, 2}}));
    EXPECT_EQ(collection.shape, (val::Array::ShapeType{2, 2}));
}

TEST(Collections, UnshapedListDeclarationsAcceptExplicitCoordinates) {
    for (const std::string& declaration : {"items list", "items list[:]"}) {
        dip::DIP parser;
        parser.add_string(declaration + "\n");
        parser.add_string(
            "items[1]\n"
            "  value int = 2\n"
            "items[0]\n"
            "  value int = 1\n"
        );
        const dip::Environment env = parser.parse();
        const dip::Collection& collection = env.hierarchy.get_collection("items");
        EXPECT_EQ(collection.dimension, (val::Array::RangeType{{0, val::Array::max_range}}));
        EXPECT_EQ(collection.shape, (val::Array::ShapeType{2}));
        EXPECT_EQ(collection.items, (std::vector<std::string>{"0", "1"}));
        EXPECT_EQ(env["items[0].value"].as<int64_t>(), 1);
        EXPECT_EQ(env["items[1].value"].as<int64_t>(), 2);
    }
}

TEST(Collections, ListItemsBecomeDenseWhenCoordinatesAreAddedExplicitly) {
    dip::DIP sequential;
    sequential.add_string(
        "items list\n"
        "items[]\n"
        "  value int = 1\n"
        "items[1]\n"
        "  value int = 2\n"
    );
    const dip::Environment env = sequential.parse();
    EXPECT_EQ(env.hierarchy.get_collection("items").shape, (val::Array::ShapeType{2}));

    dip::DIP gap;
    gap.add_string(
        "items list\n"
        "items[0]\n"
        "  value int = 1\n"
        "items[2]\n"
        "  value int = 2\n"
    );
    EXPECT_THROW(gap.parse(), dip::EnvironmentException);

    dip::DIP implicit;
    implicit.add_string(
        "items[]\n"
        "  value int = 1\n"
        "items[1]\n"
        "  value int = 2\n"
    );
    EXPECT_THROW(implicit.parse(), dip::EnvironmentException);
}

TEST(Collections, ImplicitCollectionsHaveOpenOneDimensionalShapes) {
    dip::DIP parser;
    parser.add_string("labels[00]\n  value int = 1\nitems[]\n  value int = 2\n");
    const auto env = parser.parse();
    for (const auto& name : {"labels", "items"}) {
        const auto& collection = env.hierarchy.get_collection(name);
        EXPECT_TRUE(collection.dimension.empty());
        EXPECT_EQ(collection.shape, (val::Array::ShapeType{1}));
        EXPECT_EQ(collection.strides, (std::vector<size_t>{1}));
    }
    EXPECT_EQ(env["labels[00].value"].as<int64_t>(), 1);
    EXPECT_THROW(env["labels[0].value"], dip::EnvironmentException);
    EXPECT_EQ(env["items[00].value"].as<int64_t>(), 2);
}

TEST(Collections, CoordinateAliasesWorkAcrossDeclarationsReferencesAndCursors) {
    dip::DIP parser;
    parser.add_string(
        "grid list[1,1]\n"
        "grid[00,0]\n  value int = 1\n"
        "grid[0,00].value = 2\n"
        "grid[00,00].children list[1]\n"
        "grid[0,00].children[00]\n  value int = 3\n"
        "selected int = {?grid[00,00].value}\n"
        "alias link = {?grid[00,00]}\n"
    );
    const auto env = parser.parse(true);
    EXPECT_EQ(env["selected"].as<int64_t>(), 2);
    EXPECT_EQ(env["grid[00,00].value"].as<int64_t>(), 2);
    EXPECT_EQ(env["grid[00,00].children[00].value"].as<int64_t>(), 3);
    EXPECT_EQ(env["alias.value"].as<int64_t>(), 2);
    EXPECT_EQ(env["grid[00,0]"].entry_names(), (std::vector<std::string>{"value", "children"}));
    EXPECT_EQ(env.request_group("?grid[00,00].", dip::RequestType::Reference).size(), 2);
    EXPECT_EQ(env.hierarchy.get_collection("grid").items, (std::vector<std::string>{"0,0"}));
}

TEST(Collections, AppendsFillHolesAndRemainSequential) {
    dip::DIP parser;
    parser.add_string(
        "items list[4]\nitems[2]\n  value int = 2\n"
        "items[]\n  value int = 0\nitems[]\n  value int = 1\nitems[]\n  value int = 3\n"
    );
    const auto env = parser.parse();
    EXPECT_EQ(env.hierarchy.get_collection("items").items, (std::vector<std::string>{"0", "1", "2", "3"}));
    for (int i = 0; i < 4; ++i)
        EXPECT_EQ(env["items[" + std::to_string(i) + "].value"].as<int64_t>(), i);

    dip::DIP large;
    std::string source = "items list\n";
    for (int i = 0; i < 4096; ++i)
        source += "items[]\n  value int = " + std::to_string(i) + "\n";
    large.add_string(source);
    const auto result = large.parse();
    EXPECT_EQ(result["items"].entries().size(), 4096);
    EXPECT_EQ(result["items[4095].value"].as<int64_t>(), 4095);
}

TEST(Collections, EmptyGridsRetainExactAxes) {
    for (const auto& shape : std::vector<val::Array::ShapeType>{{2, 0}, {0, 2}, {0, 0}, {2, 0, 3}}) {
        std::string declaration = "grid list[";
        for (size_t axis = 0; axis < shape.size(); ++axis)
            declaration += (axis ? "," : "") + std::to_string(shape[axis]);
        dip::DIP parser;
        parser.add_string(declaration + "]\n");
        const auto env = parser.parse();
        EXPECT_EQ(env.hierarchy.get_collection("grid").shape, shape);
        EXPECT_TRUE(env["grid"].entries().empty());
    }
    dip::DIP missing;
    missing.add_string("grid list[2,3]\n");
    EXPECT_THROW(missing.parse(), dip::EnvironmentException);
}

TEST(Collections, CoordinateParsingChecksRankBoundsAndOverflow) {
    using Status = dip::Collection::CoordinateStatus;
    std::vector<size_t> coordinates;
    for (const auto& invalid : {"", "-1", "+1", "1,", ",1", "1,,2", "1,a", "1, 2"})
        EXPECT_EQ(dip::Collection::parse_coordinates(invalid, coordinates), Status::InvalidSyntax);
    const std::string maximum = std::to_string((std::numeric_limits<size_t>::max)());
    EXPECT_EQ(dip::Collection::parse_coordinates(maximum, coordinates), Status::Overflow);
    EXPECT_EQ(dip::Collection::parse_coordinates(maximum + "0", coordinates), Status::Overflow);
    EXPECT_EQ(dip::Collection::parse_coordinates("00,01", coordinates), Status::Ok);
    EXPECT_EQ(dip::Collection::coordinate_token(coordinates), "0,1");
    dip::Collection grid;
    grid.dimension = {{2, 2}, {0, 3}};
    EXPECT_EQ(grid.resolve_coordinates("0", coordinates), Status::WrongRank);
    EXPECT_EQ(grid.resolve_coordinates("2,0", coordinates), Status::OutOfRange);
    EXPECT_EQ(grid.resolve_coordinates("0,3", coordinates), Status::OutOfRange);
    EXPECT_EQ(grid.resolve_coordinates("0,2", coordinates), Status::Ok);
}

TEST(Collections, CoordinateAliasesAddressOverridesWithoutChangingMapKeys) {
    dip::DIP parser;
    parser.add_string(
        "grid list[1,1]\ngrid[0,0]\n  value int = 1\n"
        "labels[00]\n  value int = 2\n"
        "selected int = {?grid[00,00].value}\n"
    );
    parser.add_override_string("grid[00,0].value = 7\nlabels[00].value = 9\n");
    const auto env = parser.parse();
    EXPECT_EQ(env["selected"].as<int64_t>(), 7);
    EXPECT_EQ(env["labels[00].value"].as<int64_t>(), 9);

    dip::DIP duplicate;
    duplicate.add_string("grid list[1,1]\ngrid[0,0]\n  value int = 1\n");
    duplicate.add_override_string("grid[0,0].value = 2\ngrid[00,0].value = 3\n");
    EXPECT_THROW(duplicate.parse(), dip::SyntaxException);
}

TEST(Collections, ShapeRangesConstrainFinalExtentsRatherThanCoordinateOrigins) {
    dip::DIP valid;
    valid.add_string(
        "labels map[2:]\nlabels[a]\nlabels[b]\nlabels[c]\n"
        "grid list[2:,1:3]\n"
        "grid[0,0]\ngrid[0,1]\ngrid[1,0]\ngrid[1,1]\n"
    );
    const auto env = valid.parse();
    EXPECT_EQ(env.hierarchy.get_collection("labels").shape, (val::Array::ShapeType{3}));
    EXPECT_EQ(env.hierarchy.get_collection("grid").shape, (val::Array::ShapeType{2, 2}));
    dip::DIP too_small;
    too_small.add_string("grid list[2:,1:3]\ngrid[0,0]\n");
    EXPECT_THROW(too_small.parse(), dip::EnvironmentException);
    dip::DIP too_large;
    too_large.add_string("grid list[2:,1:3]\ngrid[0,3]\n");
    EXPECT_THROW(too_large.parse(), dip::EnvironmentException);
}

TEST(Collections, RestoredCoordinatesMustBeCanonicalAndFitSizeT) {
    for (const auto& token : {"00", "0,", "18446744073709551616"}) {
        dip::HierarchyList hierarchy;
        hierarchy.set_collection("items", dip::Path::Kind::List, {}, std::vector<std::string>{token});
        EXPECT_THROW(hierarchy.finalize_collections(), dip::EnvironmentException);
    }
    dip::HierarchyList hierarchy;
    hierarchy.set_collection("items", dip::Path::Kind::List, {}, std::vector<std::string>{"0"});
    EXPECT_NO_THROW(hierarchy.finalize_collections());
    EXPECT_TRUE(hierarchy.get_collection("items").dimension.empty());
    EXPECT_EQ(hierarchy.get_collection("items").shape, (val::Array::ShapeType{1}));
}

TEST(Collections, OverrideAppendsUseTheSameFreeIndexAsSourceAppends) {
    dip::DIP parser;
    parser.add_string(
        "$schema item\n  value int = 0\n"
        "items list[3] : item\nitems[2]\n  value = 2\n"
    );
    parser.add_override_string("items[]\n  value = 7\nitems[]\n  value = 8\n");
    const auto env = parser.parse();
    EXPECT_EQ(env["items[0].value"].as<int64_t>(), 7);
    EXPECT_EQ(env["items[1].value"].as<int64_t>(), 8);
    EXPECT_EQ(env["items[2].value"].as<int64_t>(), 2);
}
