#include "pch_tests.h"
#include "snt/api/dip_compare.h"
#include "snt/api/dip_parse.h"
#include "snt/api/dip_semantic.h"
#include "snt/api/exceptions.h"
#include "snt/dip/cursor.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace snt;

class DIPCommands : public ::testing::Test {
  protected:
    api::DIPParse cmd;

    void SetUp() override {
        // add a string input
        cmd.argument_add(
            "string",
            {"foo[bar]\n"
             "  jerk bool = true\n"
             "  snap int = 3\n"}
        );
    }
};

TEST(DIPParse, RejectsInvalidAddArguments) {
    for (const char* kind : {"project", "file", "string", "override_string", "override_file"}) {
        SCOPED_TRACE(kind);
        api::DIPParse command;
        EXPECT_THROW(command.argument_add(kind, {}), api::ArgumentException);
        EXPECT_THROW(command.argument_add(kind, {"first", "second"}), api::ArgumentException);
    }
    for (const char* kind : {"source", "unit", "schema_string", "schema_file"}) {
        SCOPED_TRACE(kind);
        api::DIPParse command;
        EXPECT_THROW(command.argument_add(kind, {"only-one"}), api::ArgumentException);
        EXPECT_THROW(command.argument_add(kind, {"first", "second", "third"}), api::ArgumentException);
    }
    api::DIPParse command;
    EXPECT_THROW(command.argument_add("unknown", {"value"}), api::ArgumentException);
}

TEST(DIPParse, RejectsInvalidScalarTypeArgument) {
    api::DIPParse command;
    EXPECT_THROW(command.argument_value("number"), api::ArgumentException);
}

TEST(DIPParse, FunctionCollectionsAreExplicitAndCannotAccompanySnapshots) {
    api::DIPParse plain;
    plain.argument_add("string", {"water mat_substance(\"H2O\")\n"});
    EXPECT_THROW(plain.execute(), dip::EnvironmentException);
    api::DIPParse unknown;
    unknown.argument_functions({"missing"});
    unknown.argument_add("string", {"value int = 1\n"});
    EXPECT_THROW(unknown.execute(), std::invalid_argument);
    api::DIPParse snapshot;
    snapshot.argument_load("unused.diph5");
    EXPECT_THROW(snapshot.argument_functions({"materials"}), api::ArgumentException);
    api::DIPParse selected;
    selected.argument_functions({"materials"});
    EXPECT_THROW(selected.argument_load("unused.diph5"), api::ArgumentException);
}

TEST_F(DIPCommands, AddFile) {

    // create temporary file
    std::filesystem::path temp_dir = std::filesystem::temp_directory_path();
    std::filesystem::path example_filename = temp_dir / "example_file.dip";
    std::string example_code = ("foo[baz]\n"
                                "  yippee\n"
                                "    crackle float = 4e5\n"
                                "    pop str = \"shot\"\n"
                                "  qux[]\n"
                                "    jerk bool[3] = [true, false, true]\n"
                                "    snap int[3] = [3,2,1]\n"
                                "  qux[]\n"
                                "    crackle float[2] = [4e5, 34e2]\n"
                                "    pop str[2] = [\"shot\",\"puff\"]\n");
    {
        std::ofstream example_file(example_filename);
        ASSERT_TRUE(example_file.is_open()) << "Failed to create temp file.";
        example_file << example_code;
    }

    // add a file input
    cmd.argument_add("file", {example_filename.string()});
    cmd.argument_print();

    std::string output = cmd.execute();
    EXPECT_NE(output.find("foo[baz].yippee.crackle = 4e5"), std::string::npos);
}

TEST_F(DIPCommands, InputSource) {

    // create temporary file
    std::filesystem::path temp_dir = std::filesystem::temp_directory_path();
    std::filesystem::path example_filename = temp_dir / "example_file.dip";
    std::string example_code = ("foo[baz]\n"
                                "  yippee\n"
                                "    crackle float = 4e5\n"
                                "    pop str = \"shot\"\n"
                                "  qux[]\n"
                                "    jerk bool[3] = [true, false, true]\n"
                                "    snap int[3] = [3,2,1]\n"
                                "  qux[]\n"
                                "    crackle float[2] = [4e5, 34e2]\n"
                                "    pop str[2] = [\"shot\",\"puff\"]\n");
    {
        std::ofstream example_file(example_filename);
        ASSERT_TRUE(example_file.is_open()) << "Failed to create temp file.";
        example_file << example_code;
    }

    // add a file input
    cmd.argument_add("source", {"example", example_filename.string()});
    cmd.argument_add("string", {"sphinx float = {example?foo[baz].yippee.crackle}"});
    cmd.argument_print();

    std::string output = cmd.execute();
    EXPECT_NE(output.find("sphinx = 4e5"), std::string::npos);
}

TEST_F(DIPCommands, AddUnit) {
    // add a file input
    cmd.argument_add("unit", {"length", "km"});
    cmd.argument_add(
        "string",
        {"baz float cm\n"
         "baz = 1 length\n"}
    );
    cmd.argument_print();

    std::string output = cmd.execute();
    EXPECT_NE(output.find("baz = 1e5 cm"), std::string::npos);
}

TEST(DIPParse, AddProject) {
    const auto directory = std::filesystem::temp_directory_path() / "scinumtools3-api-project";
    std::filesystem::remove_all(directory);
    ASSERT_TRUE(std::filesystem::create_directories(directory));
    {
        std::ofstream parameters(directory / "parameters.dip");
        parameters << "answer int = 42\n";
    }
    {
        std::ofstream project(directory / "DIPfile");
        project << "code[]\n"
                   "  file = \"parameters.dip\"\n";
    }

    api::DIPParse command;
    command.argument_add("project", {(directory / "DIPfile").string()});
    command.argument_request("answer");
    command.argument_value("integer");
    EXPECT_EQ(command.execute(), "42\n");

    std::filesystem::remove_all(directory);
}

TEST_F(DIPCommands, Print) {

    cmd.argument_print();

    std::string output = cmd.execute();
    EXPECT_NE(output.find("foo[bar].snap = 3"), std::string::npos);
}

TEST_F(DIPCommands, Request) {

    cmd.argument_request("foo[bar].snap");
    cmd.argument_print();

    std::string output = cmd.execute();
    EXPECT_NE(output.find("snap = 3"), std::string::npos);
}

TEST_F(DIPCommands, ScalarBoolean) {
    cmd.argument_request("?foo[bar].jerk");
    cmd.argument_value("bool");
    EXPECT_EQ(cmd.execute(), "true\n");
}

TEST_F(DIPCommands, ScalarInteger) {
    cmd.argument_request("foo[bar].snap");
    cmd.argument_value("integer");
    EXPECT_EQ(cmd.execute(), "3\n");
}

TEST_F(DIPCommands, ScalarStringPreservesContent) {
    cmd.argument_add("string", {"text str = \"  a;b ${literal}  \"\n"});
    cmd.argument_request("text");
    cmd.argument_value("string");
    EXPECT_EQ(cmd.execute(), "  a;b ${literal}  \n");
}

TEST_F(DIPCommands, ScalarTypeMismatch) {
    cmd.argument_request("foo[bar].snap");
    cmd.argument_value("bool");
    EXPECT_THROW(cmd.execute(), std::exception);
}

TEST_F(DIPCommands, ScalarRejectsMultipleValues) {
    cmd.argument_request("foo[bar]");
    cmd.argument_value();
    EXPECT_THROW(cmd.execute(), std::exception);
}

TEST_F(DIPCommands, ScalarRejectsMissingValue) {
    cmd.argument_request("missing");
    cmd.argument_value();
    EXPECT_THROW(cmd.execute(), std::exception);
}

TEST_F(DIPCommands, ScalarRejectsArrayAndUnits) {
    for (const auto& source : {"array int[1] = [3]\n", "array float = 3 m\n", "array int\n"}) {
        api::DIPParse scalar;
        scalar.argument_add("string", {source});
        scalar.argument_request("array");
        scalar.argument_value();
        EXPECT_THROW(scalar.execute(), std::exception);
    }
}

class DIPPersistenceCommands : public DIPCommands {
  protected:
    std::filesystem::path file;

    void SetUp() override {
        DIPCommands::SetUp();
        file = std::filesystem::temp_directory_path() /
               (std::string("snt-api-") + ::testing::UnitTest::GetInstance()->current_test_info()->name() + ".diph5");
    }

    void TearDown() override { std::filesystem::remove(file); }

    void prepare_file() {
        dip::DIP parser;
        parser.add_string("simulation.steps int = 100\nsimulation.enabled bool = true\n");
        auto env = parser.parse();
        env.save(file);
    }
};

TEST_F(DIPPersistenceCommands, Save) {
    cmd.argument_save(file.string());
    EXPECT_EQ(cmd.execute(), "");
    ASSERT_TRUE(std::filesystem::exists(file));
    dip::Environment env;
    env.load(file);
    EXPECT_EQ(env["foo[bar].snap"].as<int64_t>(), 3);
    EXPECT_TRUE(env["foo[bar].jerk"].as<bool>());
}

TEST_F(DIPPersistenceCommands, Compare) {
    prepare_file();
    api::DIPCompare same(file, file);
    EXPECT_TRUE(same.compare().equal());
    EXPECT_NE(same.execute().find("0 added, 0 removed, 0 changed"), std::string::npos);
    dip::ComparisonOptions full;
    full.scope = dip::ComparisonScope::Full;
    same.set_options(full);
    EXPECT_EQ(same.compare().scope, dip::ComparisonScope::Full);
    const auto other = file.parent_path() / (file.stem().string() + "-other.diph5");
    dip::DIP parser;
    parser.add_string("simulation.steps int = 101\nsimulation.enabled bool = true\n");
    parser.parse().save(other);
    api::DIPCompare changed(file, other);
    EXPECT_EQ(changed.compare().changed, 1);
    std::filesystem::remove(other);
    EXPECT_NE(changed.execute().find("1 changed"), std::string::npos);
}

TEST(DIPSemanticCommand, ReusesEnvironmentUntilReload) {
    const auto suffix = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const auto file = std::filesystem::temp_directory_path() / ("snt-semantic-" + suffix + ".dipl");
    {
        std::ofstream output(file);
        output << "value int = 1\n  ?title \"\"\n";
    }
    api::DIPSemantic semantic(file);
    EXPECT_NE(semantic.describe_json("value").find("\"text\":\"1\""), std::string::npos);
    EXPECT_NE(semantic.describe_json("value").find("\"present\":[\"title\"]"), std::string::npos);
    EXPECT_NE(semantic.list_json().find("\"total\":1"), std::string::npos);
    {
        std::ofstream output(file);
        output << "value int = 2\n";
    }
    EXPECT_NE(semantic.describe_json("value").find("\"text\":\"1\""), std::string::npos);
    semantic.reload();
    EXPECT_NE(semantic.describe_json("value").find("\"text\":\"2\""), std::string::npos);
    std::filesystem::remove(file);
    EXPECT_THROW(semantic.reload(), std::exception);
    EXPECT_NE(semantic.describe_json("value").find("\"text\":\"2\""), std::string::npos);
}

TEST(DIPSemanticCommand, RecordExportsReuseInputAndPreserveJsonLimits) {
    const auto suffix = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    const auto file = std::filesystem::temp_directory_path() / ("snt-records-" + suffix + ".dipl");
    {
        std::ofstream output(file);
        output << "people[first]\n  name str = \"Alice\"\n  age int = 30\n";
    }
    api::DIPSemantic semantic(file);
    dip::RecordQuery query;
    query.collection = "people";
    query.fields = {"name", "age"};
    query.limit = std::nullopt;
    EXPECT_EQ(semantic.records_text(query, dip::RecordFormat::Tsv), "Alice\t30\n");
    {
        std::ofstream output(file);
        output << "people[first]\n  name str = \"Bob\"\n  age int = 40\n";
    }
    EXPECT_EQ(semantic.records_text(query, dip::RecordFormat::Tsv), "Alice\t30\n");
    EXPECT_THROW(semantic.records_json(query), std::invalid_argument);
    query.limit = 1001;
    EXPECT_THROW(semantic.records_json(query), std::invalid_argument);
    query.limit = 100;
    EXPECT_NE(semantic.records_json(query).find("Alice"), std::string::npos);
    semantic.reload();
    EXPECT_EQ(semantic.records_text(query, dip::RecordFormat::Tsv), "Bob\t40\n");
    std::filesystem::remove(file);
}

TEST_F(DIPPersistenceCommands, Generate) {
    const std::filesystem::path output = file.parent_path() / (file.stem().string() + ".json");
    cmd.argument_generate("json", output.string());
    EXPECT_EQ(cmd.execute(), "");
    ASSERT_TRUE(std::filesystem::exists(output));
    {
        std::ifstream generated(output);
        std::stringstream contents;
        contents << generated.rdbuf();
        EXPECT_NE(contents.str().find("\"foo\""), std::string::npos);
        EXPECT_NE(contents.str().find("\"bar\""), std::string::npos);
    }
    std::filesystem::remove(output);
}

TEST_F(DIPPersistenceCommands, GenerateJulia) {
    const std::filesystem::path output = file.parent_path() / (file.stem().string() + ".jl");
    cmd.argument_generate("julia", output.string());
    EXPECT_EQ(cmd.execute(), "");
    {
        std::ifstream generated(output);
        std::stringstream contents;
        contents << generated.rdbuf();
        EXPECT_NE(contents.str().find("const parameters"), std::string::npos);
        EXPECT_NE(contents.str().find("\"bar\" =>"), std::string::npos);
    }
    std::filesystem::remove(output);
}

TEST_F(DIPPersistenceCommands, Load) {
    prepare_file();
    api::DIPParse loaded;
    loaded.argument_load(file.string());
    loaded.argument_request("simulation.steps");
    loaded.argument_value("integer");
    EXPECT_EQ(loaded.execute(), "100\n");
}

TEST_F(DIPPersistenceCommands, SaveIgnoresOutputFilters) {
    cmd.argument_request("foo[bar].snap");
    cmd.argument_value("integer");
    cmd.argument_save(file.string());
    EXPECT_EQ(cmd.execute(), "3\n");
    dip::Environment env;
    env.load(file);
    EXPECT_TRUE(env["foo[bar].jerk"].as<bool>());
}

TEST_F(DIPPersistenceCommands, LoadAndSaveSameFile) {
    prepare_file();
    api::DIPParse loaded;
    loaded.argument_load(file.string());
    loaded.argument_save(file.string());
    loaded.argument_print();
    EXPECT_NE(loaded.execute().find("simulation.steps = 100"), std::string::npos);
    dip::Environment env;
    env.load(file);
    EXPECT_EQ(env["simulation.steps"].as<int64_t>(), 100);
}

TEST_F(DIPPersistenceCommands, FailedQueryDoesNotOverwrite) {
    prepare_file();
    cmd.argument_save(file.string());
    cmd.argument_request("foo[bar].snap");
    cmd.argument_value("bool");
    EXPECT_THROW(cmd.execute(), api::ArgumentException);
    dip::Environment env;
    env.load(file);
    EXPECT_EQ(env["simulation.steps"].as<int64_t>(), 100);
}

TEST_F(DIPPersistenceCommands, RejectsMixedInputs) {
    EXPECT_THROW(cmd.argument_load(file.string()), api::ArgumentException);
    for (const auto& kind : {"file", "string", "source", "unit"}) {
        api::DIPParse loaded;
        loaded.argument_load(file.string());
        EXPECT_THROW(loaded.argument_add(kind, {"unused"}), api::ArgumentException);
    }
}

TEST_F(DIPPersistenceCommands, RejectsEmptyPaths) {
    api::DIPParse loaded;
    EXPECT_THROW(loaded.argument_load(""), api::ArgumentException);
    EXPECT_THROW(cmd.argument_save(""), api::ArgumentException);
    EXPECT_THROW(cmd.argument_generate("json", ""), api::ArgumentException);
    EXPECT_THROW(cmd.argument_generate("toml", file.string()), api::ArgumentException);
}

TEST_F(DIPPersistenceCommands, LoadFailure) {
    api::DIPParse loaded;
    loaded.argument_load((file / "missing.diph5").string());
    EXPECT_THROW(loaded.execute(), std::exception);
}

TEST_F(DIPPersistenceCommands, SaveFailure) {
    prepare_file();
    cmd.argument_save((file / "invalid.diph5").string());
    EXPECT_THROW(cmd.execute(), std::exception);
}
