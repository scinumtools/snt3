#include <algorithm>
#include <filesystem>
#include <gtest/gtest.h>
#include <snt/dip/dip.h>
#include <snt/dip/inspect/inspector.h>
#include <snt/dip/preview.h>
#include <snt/val/values.h>

namespace {
    const std::filesystem::path fixture =
        std::filesystem::path(PROJECT_SOURCE_ROOT_DIR) / "tests/dip/fixtures/generated_parameters.dip";
    const std::filesystem::path rich_fixture =
        std::filesystem::path(PROJECT_SOURCE_ROOT_DIR) / "examples/dip/SemanticDescription/parameters.dip";
    const std::filesystem::path schema_fixture =
        std::filesystem::path(PROJECT_SOURCE_ROOT_DIR) / "tests/dip/fixtures/schema_hierarchy.dip";
} // namespace

TEST(DIPSemantic, SchemaHierarchySeparatesDefinitionsApplicationsAndValues) {
    snt::dip::DIP parser;
    parser.add_file(schema_fixture);
    parser.add_override_string("people[alice].age = 33");
    const auto env = parser.parse();
    const auto result = snt::dip::Inspector{env}.schema_hierarchy();
    EXPECT_TRUE(result.definitions_available);
    EXPECT_TRUE(result.applications_complete);
    ASSERT_EQ(result.definitions.size(), 4);
    const auto& person = result.definitions[1];
    EXPECT_EQ(person.id, "person");
    ASSERT_EQ(person.members.size(), 3);
    EXPECT_EQ(person.members[1].relative_path, "residence");
    EXPECT_EQ(person.members[1].schema_refs, std::vector<std::string>{"address"});
    EXPECT_TRUE(person.members[1].members.empty());
    const auto& unused = result.definitions[3];
    ASSERT_EQ(unused.members.size(), 3);
    EXPECT_EQ(unused.members[0].members[0].relative_path, "tuning.step");
    EXPECT_EQ(unused.members[2].kind, "list_item");
    EXPECT_EQ(unused.members[2].members[0].relative_path, "choices[].code");
    ASSERT_EQ(result.applications.size(), 6);
    EXPECT_EQ(result.applications[0].path, "people");
    EXPECT_EQ(result.applications[1].path, "people[alice]");
    EXPECT_EQ(result.applications[1].inherited_from_collection, true);
    EXPECT_EQ(result.applications[2].schema_ids, std::vector<std::string>{"role"});
    EXPECT_EQ(result.applications[2].inherited_from_collection, false);
    const auto value = std::find_if(result.values.begin(), result.values.end(), [](const auto& item) {
        return item.path == "people[alice].age";
    });
    ASSERT_NE(value, result.values.end());
    EXPECT_EQ(value->applied_schema_ids, (std::vector<std::string>{"person", "role"}));
    EXPECT_EQ(value->contributing_schema_id, "person");
    EXPECT_EQ(env["people[alice].age"].as<int>(), 33);
}

TEST(DIPSemantic, SchemaApplicationsResolveListIndices) {
    snt::dip::DIP parser;
    parser.add_string("$schema item\n  mass int = 1\nitems list : item\nitems[]\nitems[]\n");
    const auto env = parser.parse();
    const auto result = snt::dip::Inspector{env}.schema_hierarchy();
    ASSERT_EQ(result.applications.size(), 3);
    EXPECT_EQ(result.applications[1].path, "items[0]");
    EXPECT_EQ(result.applications[2].path, "items[1]");
}

TEST(DIPSemantic, RecordsQueryUsesMapItemsAndEvaluatedStrings) {
    snt::dip::DIP parser;
    parser.add_string(
        "findings[first]\n"
        "  category str = \"warning\"\n"
        "  quote str = \"first quote\"\n"
        "findings[second]\n"
        "  category str = \"numerical\"\n"
        "  quote str = \"second quote\"\n"
        "findings[third]\n"
        "  category str = \"warning\"\n"
    );
    const auto env = parser.parse();
    const snt::dip::Inspector inspector{env};
    snt::dip::RecordQuery query;
    query.collection = "findings";
    query.filters.push_back({"category", "warning"});
    query.fields = {"quote", "missing"};
    query.limit = 1;
    const auto result = inspector.records(query);
    ASSERT_EQ(result.total, 2);
    ASSERT_EQ(result.items.size(), 1);
    EXPECT_EQ(result.items[0].id, "first");
    EXPECT_EQ(result.items[0].fields[0].description.value_text, "\"first quote\"");
    EXPECT_FALSE(result.items[0].fields[1].present);
    query.offset = 1;
    const auto next = inspector.records(query);
    ASSERT_EQ(next.items.size(), 1);
    EXPECT_EQ(next.items[0].id, "third");
    EXPECT_FALSE(next.items[0].fields[0].present);
    query.filters.push_back({"missing", "anything"});
    const auto missing = inspector.records(query);
    EXPECT_EQ(missing.total, 0);
}

TEST(DIPSemantic, RecordListFormatsPreserveFieldOrderAndEmptyCells) {
    snt::dip::DIP parser;
    const std::string text = "space tab\tline\nslash\\end\r";
    parser.add_function_value("text", [text](const snt::dip::Environment&) -> snt::dip::ValueNodeData {
        return {std::make_unique<snt::val::ArrayValueStr>(text), std::nullopt};
    });
    parser.add_string(
        "rows[]\n  text str = text()\n  count int = 3\n  unset str = none\n"
        "rows[]\n  text str = \"\"\n  count int = 4\n"
    );
    const auto env = parser.parse();
    const snt::dip::Inspector inspector(env);
    snt::dip::RecordQuery query;
    query.collection = "rows";
    query.fields = {"text", "count", "unset", "absent"};
    query.limit = std::nullopt;
    const auto result = inspector.records(query);
    ASSERT_EQ(result.items.size(), 2);
    EXPECT_EQ(result.items[0].id, "0");
    EXPECT_EQ(result.items[1].id, "1");
    const std::string tsv = "space tab\\tline\\nslash\\\\end\\r\t3\t\t\n\t4\t\t\n";
    EXPECT_EQ(inspector.records_text(query, snt::dip::RecordFormat::Tsv), tsv);
    EXPECT_EQ(inspector.records_text(query, snt::dip::RecordFormat::Tsv, true), "text\tcount\tunset\tabsent\n" + tsv);
    std::string nul;
    for (const auto& cell : {text, std::string("3"), std::string(), std::string(),
                            std::string(), std::string("4"), std::string(), std::string()}) {
        nul += cell;
        nul += '\0';
    }
    EXPECT_EQ(inspector.records_text(query, snt::dip::RecordFormat::Nul), nul);
    query.filters.push_back({"text", text});
    EXPECT_EQ(inspector.records(query).total, 1);
    query.filters.clear();
    query.offset = 1;
    EXPECT_EQ(inspector.records_text(query, snt::dip::RecordFormat::Tsv), "\t4\t\t\n");
    query.limit = 0;
    EXPECT_TRUE(inspector.records_text(query, snt::dip::RecordFormat::Nul).empty());
}

TEST(DIPSemantic, RecordExportsDoNotUseTruncatedPreviewsAndValidateBinaryCells) {
    snt::dip::DIP parser;
    const std::string long_text(6000, 'x');
    const std::string binary("before\0after", 12);
    parser.add_function_value("long_text", [long_text](const snt::dip::Environment&) -> snt::dip::ValueNodeData {
        return {std::make_unique<snt::val::ArrayValueStr>(long_text), std::nullopt};
    });
    parser.add_function_value("binary", [binary](const snt::dip::Environment&) -> snt::dip::ValueNodeData {
        return {std::make_unique<snt::val::ArrayValueStr>(binary), std::nullopt};
    });
    parser.add_string("rows[first]\n  text str = long_text()\n  binary str = binary()\n  array int[1] = [1]\n");
    const auto env = parser.parse();
    const snt::dip::Inspector inspector(env);
    snt::dip::RecordQuery query;
    query.collection = "rows";
    query.fields = {"text"};
    EXPECT_EQ(inspector.records_text(query, snt::dip::RecordFormat::Nul), long_text + '\0');
    query.fields = {"binary"};
    EXPECT_THROW(inspector.records_text(query, snt::dip::RecordFormat::Nul), std::invalid_argument);
    EXPECT_EQ(inspector.records_text(query, snt::dip::RecordFormat::Tsv), "before\\0after\n");
    query.fields = {"array"};
    EXPECT_THROW(inspector.records_text(query, snt::dip::RecordFormat::Tsv), std::invalid_argument);
    EXPECT_THROW(inspector.records_text(query, snt::dip::RecordFormat::Nul), std::invalid_argument);
    query.fields = {};
    EXPECT_THROW(inspector.records_text(query, snt::dip::RecordFormat::Tsv), std::invalid_argument);
    query.fields = {"text"};
    EXPECT_THROW(inspector.records_text(query, snt::dip::RecordFormat::Nul, true), std::invalid_argument);
}

TEST(DIPSemantic, SchemaApplicationsPreserveCompositionOrder) {
    snt::dip::DIP parser;
    parser.add_string("$schema first\n  one int = 1\n$schema second\n  two int = 2\nsettings : first, second\n");
    const auto env = parser.parse();
    const auto result = snt::dip::Inspector{env}.schema_hierarchy();
    ASSERT_EQ(result.applications.size(), 1);
    EXPECT_EQ(result.applications[0].path, "settings");
    EXPECT_EQ(result.applications[0].schema_ids, (std::vector<std::string>{"first", "second"}));
}

TEST(DIPSemantic, DescribesOptionalOptionLabels) {
    snt::dip::DIP parser;
    parser.add_string("level int = 2\n  !options [1, 2]\n  !labels [\"Low\", \"High\"]\n");
    const auto env = parser.parse();
    const snt::dip::Inspector inspector{env};
    const auto description = inspector.describe("level");
    EXPECT_EQ(description.enforced_options, (std::vector<std::string>{"1", "2"}));
    EXPECT_EQ(description.option_labels, (std::vector<std::string>{"Low", "High"}));
    const auto contract = inspector.override_contract("level");
    EXPECT_EQ(contract.option_labels, description.option_labels);
}

TEST(DIPSemantic, SchemaMembersExposeOptionLabels) {
    snt::dip::DIP parser;
    parser.add_string(
        "$schema preset\n  level int = 2\n    !options [1, 2]\n    !labels [\"Low\", \"High\"]\nsettings : preset\n"
    );
    const auto env = parser.parse();
    const snt::dip::Inspector inspector{env};
    const auto hierarchy = inspector.schema_hierarchy();
    ASSERT_EQ(hierarchy.definitions.size(), 1);
    ASSERT_EQ(hierarchy.definitions[0].members.size(), 1);
    EXPECT_EQ(hierarchy.definitions[0].members[0].option_labels, (std::vector<std::string>{"Low", "High"}));
    EXPECT_EQ(inspector.describe("settings.level").option_labels, (std::vector<std::string>{"Low", "High"}));
}

TEST(DIPSemantic, RichDescriptionWithRecordedReads) {
    snt::dip::DIP parser;
    parser.add_file(rich_fixture);
    const auto env = parser.parse(true);
    const auto value = snt::dip::Inspector{env}.describe("simulation.speed");
    EXPECT_EQ(value.value_text, "3");
    EXPECT_EQ(value.units, "m*s-1");
    EXPECT_EQ(value.metadata.description, "Average speed calculated from distance and duration");
    EXPECT_EQ(value.metadata.authors, "Example Simulation Team");
    EXPECT_EQ(value.metadata.category, "Motion");
    EXPECT_EQ(value.metadata.requires, (std::vector<std::string>{"simulation.distance", "simulation.duration"}));
    EXPECT_EQ(value.tags, (std::vector<std::string>{"physics", "derived"}));
    EXPECT_EQ(value.enforced_condition, "{.} > 0 m/s");
    EXPECT_TRUE(value.dependencies_recorded);
    ASSERT_EQ(value.dependencies.size(), 2);
    EXPECT_EQ(value.dependencies[0].target, "?simulation.distance");
    EXPECT_EQ(value.dependencies[1].target, "?simulation.duration");
}

TEST(DIPSemantic, OverrideContractUsesCollectionRules) {
    snt::dip::DIP parser;
    parser.add_string(
        "$schema item\n"
        "  mass int = 1\n"
        "    !options [1, 2]\n"
        "items list : item\n"
        "items[]\n"
        "materials map : item\n"
        "plain map\n"
        "scalar float = 2 m\n"
    );
    const auto env = parser.parse();
    const snt::dip::Inspector view{env};

    const auto value = view.override_contract("items[0].mass");
    EXPECT_EQ(value.kind, snt::dip::OverrideTargetKind::ExistingValue);
    EXPECT_EQ(value.declared_type, snt::core::DataType::Integer64);
    EXPECT_EQ(value.enforced_options.size(), 2);
    EXPECT_EQ(value.resolved_path, "items[0].mass");

    const auto existing = view.override_contract("items[0]");
    EXPECT_EQ(existing.kind, snt::dip::OverrideTargetKind::ExistingItem);
    EXPECT_EQ(existing.item_schemas, (std::vector<std::string>{"item"}));
    const auto added = view.override_contract("items[]");
    EXPECT_EQ(added.kind, snt::dip::OverrideTargetKind::NewItem);
    EXPECT_EQ(added.resolved_path, "items[1]");
    EXPECT_EQ(added.item_schemas, (std::vector<std::string>{"item"}));
    EXPECT_EQ(view.override_contract("materials[copper]").kind, snt::dip::OverrideTargetKind::NewItem);
    EXPECT_EQ(view.override_contract("plain[copper]").reason, "schema_required");
    EXPECT_EQ(view.override_contract("items[2]").reason, "invalid_selector");
    EXPECT_EQ(view.override_contract("items[2].mass").reason, "unknown_value");
    EXPECT_EQ(view.override_contract("missing[key]").reason, "unknown_collection");
    EXPECT_EQ(view.override_contract("scalar?").reason, "invalid_path");
}

TEST(DIPSemantic, DescribeAndListBoundValues) {
    snt::dip::DIP parser;
    parser.add_file(fixture);
    const auto env = parser.parse();
    const snt::dip::Inspector view{env};

    const auto value = view.describe("experiment.steps");
    EXPECT_EQ(value.path, "experiment.steps");
    EXPECT_EQ(value.kind, "value");
    EXPECT_EQ(value.declared_type, "int32");
    EXPECT_EQ(value.stored_type, "int32");
    EXPECT_EQ(value.elements, 1);
    EXPECT_EQ(value.value_text, "4");
    EXPECT_TRUE(value.value_unavailable_reason.empty());
    EXPECT_TRUE(value.shape.empty());
    EXPECT_FALSE(value.units);
    EXPECT_TRUE(value.tags.empty());
    EXPECT_FALSE(value.overridden);
    EXPECT_FALSE(value.override_location);
    EXPECT_TRUE(value.source_text_available);
    EXPECT_TRUE(value.enforced_options.empty());
    EXPECT_TRUE(value.enforced_condition.empty());
    EXPECT_FALSE(value.dependencies_recorded);
    EXPECT_TRUE(value.dependencies.empty());
    ASSERT_TRUE(value.declaration);
    EXPECT_EQ(value.declaration->source, fixture.string());
    EXPECT_EQ(value.declaration->line, 3);
    const auto inspected = view.value("experiment.steps");
    EXPECT_TRUE(value.shape.empty()); // Descriptions display scalars without the storage dimension.
    EXPECT_EQ(inspected.shape, (snt::val::Array::ShapeType{1}));
    EXPECT_EQ(value.tags, inspected.tags);
    EXPECT_EQ(value.metadata.description, inspected.metadata.description);
    EXPECT_EQ(value.declaration->source, inspected.declaration_location.source);

    const auto large = view.describe("experiment.gains", 2);
    EXPECT_FALSE(large.value_text);
    EXPECT_EQ(large.value_unavailable_reason, "omitted_by_limit");
    EXPECT_EQ(large.elements, 3);
    EXPECT_EQ(large.shape, (snt::val::Array::ShapeType{3}));

    const auto listed = view.list_descriptions("?experiment.", {}, 2);
    EXPECT_EQ(listed.total, 4);
    ASSERT_EQ(listed.items.size(), 2);
    EXPECT_EQ(listed.items[0].path, "experiment.title");
    EXPECT_FALSE(listed.items[0].value_text);
    EXPECT_EQ(listed.items[0].value_unavailable_reason, "omitted_by_limit");
    EXPECT_EQ(listed.items[1].path, "experiment.steps");
    EXPECT_EQ(listed.items[1].value_unavailable_reason, "omitted_by_limit");
    EXPECT_EQ(view.select_paths("?experiment.").size(), listed.total);
    EXPECT_EQ(view.describe("experiment").kind, "group");
    EXPECT_EQ(view.describe("sensors").kind, "collection");

    snt::dip::DIP long_text_parser;
    long_text_parser.add_string("label str = \"" + std::string(5000, 'a') + "\"");
    const auto long_text_env = long_text_parser.parse();
    const snt::dip::Inspector long_text_view{long_text_env};
    const auto long_text = long_text_view.describe("label");
    EXPECT_FALSE(long_text.value_text);
    EXPECT_EQ(long_text.value_unavailable_reason, "omitted_by_byte_limit");
}

TEST(DIPSemantic, MetadataIsAvailableOnHierarchyNodesAndSchemaMembers) {
    snt::dip::DIP parser;
    parser.add_string(
        "$schema citation\n"
        "  title str\n"
        "    ?authors \"Schema author\"\n"
        "    ?title \"Schema title\"\n"
        "library\n"
        "  ?descr \"Reference library\"\n"
        "  sources map : citation\n"
        "  sources[st_i_3_7]\n"
        "    ?authors \"Sample authors\"\n"
        "    ?title \"\"\n"
        "    title = \"Example work title\"\n"
        "      ?authors \"Field author\"\n"
        "      ?title \"\"\n"
    );
    const auto env = parser.parse();
    const snt::dip::Inspector view{env};
    const auto group = view.describe("library");
    EXPECT_EQ(group.metadata.description, "Reference library");
    EXPECT_TRUE(group.metadata.has_property(snt::dip::PropertyType::Description));

    const auto source = view.describe("library.sources[st_i_3_7]");
    EXPECT_EQ(source.metadata.authors, "Sample authors");
    EXPECT_TRUE(source.metadata.has_property(snt::dip::PropertyType::Authors));
    const auto title = view.describe("library.sources[st_i_3_7].title");
    EXPECT_EQ(title.metadata.authors, "Field author");
    EXPECT_EQ(title.metadata.title, "");
    EXPECT_TRUE(title.metadata.has_property(snt::dip::PropertyType::Title));

    const auto schema = view.schema_hierarchy();
    ASSERT_EQ(schema.definitions.size(), 1);
    ASSERT_EQ(schema.definitions[0].members.size(), 1);
    EXPECT_EQ(schema.definitions[0].members[0].metadata.authors, "Schema author");
    EXPECT_EQ(schema.definitions[0].members[0].metadata.title, "Schema title");
}

TEST(DIPSemantic, TableAndColumnMetadataComeFromHeaderIndentation) {
    snt::dip::DIP parser;
    parser.add_string(
        "measurements table = \"\"\"\n"
        "?descr \"Experiment measurements\"\n"
        "time float s\n"
        "  ?descr \"Elapsed time\"\n"
        "speed float m/s\n"
        "  ?descr \"Measured flow speed\"\n"
        "---\n"
        "0 3\n"
        "1 4\n"
        "\"\"\"\n"
    );
    const auto env = parser.parse();
    const snt::dip::Inspector view{env};
    const auto table_description = view.describe("measurements");
    EXPECT_EQ(table_description.kind, "table");
    EXPECT_EQ(table_description.metadata.description, "Experiment measurements");
    const auto table = view.table("measurements");
    EXPECT_EQ(table.metadata.description, "Experiment measurements");
    ASSERT_EQ(table.columns.size(), 2);
    EXPECT_EQ(table.columns[0].metadata.description, "Elapsed time");
    EXPECT_EQ(table.columns[1].metadata.description, "Measured flow speed");
}

TEST(DIPSemantic, SourceMetadataIsInspectableWithoutValueInheritance) {
    snt::dip::DIP parser;
    parser.add_string(
        "?authors \"Sample research group\"\n"
        "?title \"Sample source register\"\n"
        "ontology\n"
        "  title str = \"Example work title\"\n"
        "    ?descr \"The work title\"\n",
        "ontology.dip"
    );
    const auto env = parser.parse();
    const snt::dip::Inspector view{env};
    const auto source = view.source("ontology.dip");
    ASSERT_TRUE(source);
    EXPECT_EQ(source->metadata.authors, "Sample research group");
    EXPECT_EQ(source->metadata.title, "Sample source register");
    EXPECT_TRUE(source->metadata.has_property(snt::dip::PropertyType::Authors));
    EXPECT_TRUE(view.source("missing.dip") == std::nullopt);
    EXPECT_TRUE(view.describe("ontology.title").metadata.authors.empty());
    EXPECT_EQ(view.describe("ontology.title").metadata.description, "The work title");
}

TEST(DIPSemantic, SharedFactsStayAlignedForOverrides) {
    snt::dip::DIP parser;
    parser.add_string("speed float = 2 m/s\n  !tags [\"runtime\"]\n  ?descr \"Flow speed\"\n");
    parser.add_override_string("speed = 3 m/s\n");
    const auto env = parser.parse();
    const snt::dip::Inspector view{env};
    const auto inspected = view.value("speed");
    const auto described = view.describe("speed");
    EXPECT_TRUE(described.shape.empty());
    EXPECT_EQ(inspected.shape, (snt::val::Array::ShapeType{1}));
    EXPECT_EQ(described.tags, inspected.tags);
    EXPECT_EQ(described.metadata.description, inspected.metadata.description);
    EXPECT_EQ(described.metadata.description, "Flow speed");
    EXPECT_EQ(described.tags, std::vector<std::string>{"runtime"});
    EXPECT_EQ(described.value_text, "3");
    EXPECT_EQ(described.units, inspected.units->to_string());
    EXPECT_TRUE(described.overridden);
    ASSERT_TRUE(described.override_location);
    ASSERT_TRUE(inspected.override_location);
    EXPECT_EQ(described.override_location->line, inspected.override_location->line);
    EXPECT_EQ(described.override_location->line, 1);
}

TEST(DIPSemantic, PreviewValidAndInvalidOverride) {
    const auto valid = snt::dip::preview(fixture, {{snt::dip::PreviewOverride::Kind::Text, "experiment.steps = 200"}});
    EXPECT_TRUE(valid.baseline_valid);
    EXPECT_TRUE(valid.candidate_valid);
    EXPECT_TRUE(valid.baseline_diagnostics.empty());
    EXPECT_TRUE(valid.candidate_diagnostics.empty());
    EXPECT_EQ(valid.comparison.scope, snt::dip::ComparisonScope::Effective);
    EXPECT_EQ(valid.comparison.added, 0);
    EXPECT_EQ(valid.comparison.removed, 0);
    EXPECT_EQ(valid.comparison.changed, 1);
    EXPECT_EQ(valid.accepted_override_targets, std::vector<std::string>{"experiment.steps"});
    ASSERT_EQ(valid.comparison.differences.size(), 1);
    const auto& difference = valid.comparison.differences[0];
    EXPECT_EQ(difference.path, "experiment.steps");
    EXPECT_EQ(difference.category, "value");
    EXPECT_EQ(difference.kind, snt::dip::DifferenceKind::Changed);
    EXPECT_EQ(difference.fields, std::vector<std::string>{"value"});
    EXPECT_EQ(difference.before, "4");
    EXPECT_EQ(difference.after, "200");
    EXPECT_EQ(difference.changed_elements, 1);

    const auto invalid = snt::dip::preview(fixture, {{snt::dip::PreviewOverride::Kind::Text, "missing = 2"}});
    EXPECT_TRUE(invalid.baseline_valid);
    EXPECT_FALSE(invalid.candidate_valid);
    EXPECT_TRUE(invalid.baseline_diagnostics.empty());
    ASSERT_EQ(invalid.candidate_diagnostics.size(), 1);
    const auto& diagnostic = invalid.candidate_diagnostics[0];
    EXPECT_EQ(diagnostic.code, "dip.environment");
    EXPECT_EQ(diagnostic.message, "Unresolved override");
    EXPECT_EQ(diagnostic.details, "The override target `missing` was not defined.");
    EXPECT_EQ(diagnostic.suggestion, "Define the node outside $override or remove the override.");
    EXPECT_FALSE(diagnostic.node_path);
    ASSERT_TRUE(diagnostic.location);
    EXPECT_EQ(diagnostic.location->line, 1);
    EXPECT_TRUE(invalid.accepted_override_targets.empty());
    EXPECT_EQ(invalid.comparison.added, 0);
    EXPECT_EQ(invalid.comparison.removed, 0);
    EXPECT_EQ(invalid.comparison.changed, 0);
    EXPECT_TRUE(invalid.comparison.differences.empty());

    const auto unchanged = snt::dip::preview(fixture, {});
    EXPECT_TRUE(unchanged.baseline_valid);
    EXPECT_TRUE(unchanged.candidate_valid);
    EXPECT_TRUE(unchanged.accepted_override_targets.empty());
    EXPECT_TRUE(unchanged.comparison.equal());

    snt::dip::DIP parser;
    parser.add_file(fixture);
    const auto env = parser.parse();
    const snt::dip::Inspector view{env};
    EXPECT_EQ(view.describe("experiment.steps").value_text, "4");
}
