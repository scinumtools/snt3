#include "../../src/snt/core/path.h"
#include "pch_tests.h"
#include "test_file_helpers.h"

#include <atomic>
#include <filesystem>
#include <random>
#include <snt/dip/cursor.h>
#include <snt/dip/dip.h>
#include <snt/dip/edit_session.h>
#include <stdexcept>
#include <string>
#include <system_error>

namespace dip = snt::dip;

namespace {
    class EditDirectory {
      public:
        std::filesystem::path path;

        EditDirectory() {
            static std::atomic<unsigned> sequence{0};
            std::random_device random;
            for (unsigned attempt = 0; attempt < 100; ++attempt) {
                path = std::filesystem::temp_directory_path() /
                       snt::core::path_from_utf8(
                           "snt edit μ 测试 " + std::to_string(random()) + "-" + std::to_string(sequence.fetch_add(1))
                       );
                if (std::filesystem::create_directory(path))
                    return;
            }
            throw std::runtime_error("Cannot create a unique edit test directory.");
        }

        ~EditDirectory() {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }

        std::filesystem::path file(const std::string& name = "model μ.dip") const {
            return path / snt::core::path_from_utf8(name);
        }
        void write(const std::string& text, const std::string& name = "model μ.dip") const {
            test_file::write_text(file(name), text);
        }
        std::string read(const std::string& name = "model μ.dip") const { return test_file::read_text(file(name)); }
    };

    int value(const std::filesystem::path& file, const std::string& path = "value") {
        dip::DIP parser;
        parser.add_file(file);
        return parser.parse()[path].as<int>();
    }
} // namespace

TEST(EditSession, SelectsDeclarationModificationAndOverrideExplicitly) {
    EditDirectory directory;
    const std::string original = "value int = 1  # declaration\r\nvalue = 2 # modification\r\n";
    directory.write(original);
    dip::EditSession session(std::filesystem::canonical(directory.file()));
    auto targets = session.value_edit_targets("value");
    ASSERT_EQ(targets.size(), 2u);
    EXPECT_EQ(targets[0].location.role, dip::SourceLocationRole::Modification);
    EXPECT_EQ(targets[1].location.role, dip::SourceLocationRole::Declaration);
    EXPECT_EQ(targets[0].value_text, "2");
    EXPECT_EQ(targets[1].value_text, "1");
    EXPECT_EQ(session.value_edit_targets("value")[0].id, targets[0].id);
    EXPECT_TRUE(session.preview_value(targets[0].id, "4").candidate_valid);
    EXPECT_EQ(directory.read(), original);
    session.save_value(targets[0].id, "5");
    EXPECT_EQ(directory.read(), "value int = 1  # declaration\r\nvalue = 5 # modification\r\n");
    EXPECT_EQ(value(directory.file()), 5);
    EXPECT_FALSE(session.preview_value(targets[0].id, "4").candidate_valid);
    targets = session.value_edit_targets("value");
    session.save_value(targets[1].id, "6");
    EXPECT_EQ(directory.read(), "value int = 6  # declaration\r\nvalue = 5 # modification\r\n");
    session.save_document("model μ.dip", directory.read() + "$override\r\n  value = 3  # override\r\n");
    targets = session.value_edit_targets("value");
    ASSERT_EQ(targets.size(), 2u); // Overrides suppress ordinary modifications.
    EXPECT_EQ(targets[0].location.role, dip::SourceLocationRole::Override);
    session.save_value(targets[0].id, "4");
    EXPECT_EQ(value(directory.file()), 4);
}

TEST(EditSession, PreservesBytesAroundMultilineAndEscapedValues) {
    EditDirectory directory;
    const std::string original = "# μ header\r\ntext str\r\n  = \"\"\"first # = [\r\n\r\nlast\"\"\"  # keep\r\n"
                                 "other str = \"a\\\"b\\u03bc Z@\"   \r\n";
    directory.write(original);
    dip::EditSession session(directory.file());
    auto targets = session.value_edit_targets("text");
    ASSERT_EQ(targets.size(), 1u);
    ASSERT_TRUE(targets[0].editable()) << targets[0].unavailable_reason;
    EXPECT_EQ(targets[0].value_text, "\"\"\"first # = [\r\n\r\nlast\"\"\"");
    session.save_value(targets[0].id, "\"\"\"new\r\n# contents = ]\r\nend\"\"\"");
    EXPECT_EQ(
        directory.read(),
        "# μ header\r\ntext str\r\n  = \"\"\"new\r\n# contents = ]\r\nend\"\"\"  # keep\r\n"
        "other str = \"a\\\"b\\u03bc Z@\"   \r\n"
    );
    targets = session.value_edit_targets("other");
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_EQ(targets[0].value_text, "\"a\\\"b\\u03bc Z@\"");
    session.save_value(targets[0].id, "\"changed\"");
    EXPECT_NE(directory.read().find("other str = \"changed\"   \r\n"), std::string::npos);
}

TEST(EditSession, RequiresExplicitPolicyForBothOldAndNewExpressions) {
    EditDirectory directory;
    directory.write("base int = 2\nreference int = {?base}\nvalue int = ({?base} + 1)\n");
    dip::EditSession session(directory.file());
    const auto reference = session.value_edit_targets("reference").front();
    EXPECT_FALSE(reference.literal);
    EXPECT_FALSE(session.preview_value(reference.id, "5").candidate_valid);
    EXPECT_THROW(session.save_value(reference.id, "5"), std::invalid_argument);
    session.save_value(reference.id, "5", dip::ValueEditPolicy::ReplaceExpression);
    EXPECT_EQ(value(directory.file(), "base"), 2);
    EXPECT_EQ(value(directory.file(), "reference"), 5);
    const auto expression = session.value_edit_targets("value").front();
    EXPECT_FALSE(session.preview_value(expression.id, "7").candidate_valid);
    session.save_value(expression.id, "7", dip::ValueEditPolicy::ReplaceExpression);
    const auto literal = session.value_edit_targets("value").front();
    EXPECT_FALSE(session.preview_value(literal.id, "({?base} + 3)").candidate_valid);
    session.save_value(literal.id, "({?base} + 3)", dip::ValueEditPolicy::ReplaceExpression);
    EXPECT_EQ(value(directory.file()), 5);
}

TEST(EditSession, RejectsInvalidValuesAndInjectedSourceWithoutWriting) {
    EditDirectory directory;
    const std::string original = "value int = 1\n  !options [1, 2]\narray int[2] = [3, 4]\n"
                                 "dependent int = ({?value} + 2)\n";
    directory.write(original);
    dip::EditSession session(directory.file());
    const auto target = session.value_edit_targets("value").front();
    for (const std::string replacement : {"3", "\"wrong\"", "2\nother int = 9", "2 # hide", "", "none = 2"}) {
        const auto preview = session.preview_value(target.id, replacement);
        EXPECT_FALSE(preview.candidate_valid) << replacement;
        EXPECT_FALSE(preview.candidate_diagnostics.empty()) << replacement;
        EXPECT_ANY_THROW(session.save_value(target.id, replacement));
        EXPECT_EQ(directory.read(), original);
    }
    const auto array = session.value_edit_targets("array").front();
    EXPECT_FALSE(session.preview_value(array.id, "[1, 2, 3]").candidate_valid);
    EXPECT_TRUE(session.preview_value(array.id, "[\n  5, # inside\n  6\n]").candidate_valid);
    EXPECT_TRUE(session.preview_value(target.id, "2").candidate_valid);
    session.save_value(array.id, "[\n  5, # inside\n  6\n]");
    EXPECT_NE(directory.read().find("array int[2] = [\n  5, # inside\n  6\n]\n"), std::string::npos);
}

TEST(EditSession, RejectsForeignTargetsAndExternalChanges) {
    EditDirectory directory;
    directory.write("value int = 1\n");
    dip::EditSession first(directory.file());
    dip::EditSession second(directory.file());
    const auto target = first.value_edit_targets("value").front();
    EXPECT_FALSE(second.preview_value(target.id, "2").candidate_valid);
    directory.write("value int = 3\n");
    EXPECT_THROW(first.save_value(target.id, "2"), std::runtime_error);
    EXPECT_EQ(value(directory.file()), 3);
}

TEST(EditSession, EditsProjectOverrideFileAndChecksOtherInputsForChanges) {
    EditDirectory directory;
    directory.write("code[]\n  file = \"model μ.dip\"\noverrides[]\n  file = \"override μ.dip\"\n", "DIPfile");
    directory.write("value float = 1 m\n");
    directory.write("value = 2 m # retain\n", "override μ.dip");
    dip::EditSession session(directory.file("DIPfile"));
    auto targets = session.value_edit_targets("value");
    ASSERT_EQ(targets.size(), 2u);
    EXPECT_EQ(targets.front().document, "override μ.dip");
    EXPECT_EQ(targets.front().value_text, "2 m");
    EXPECT_FALSE(session.preview_value(targets.front().id, "3 s").candidate_valid);
    session.save_value(targets.front().id, "3 m");
    EXPECT_EQ(directory.read("override μ.dip"), "value = 3 m # retain\n");
    targets = session.value_edit_targets("value");
    directory.write("value float = 4 m\n");
    EXPECT_THROW(session.save_value(targets.front().id, "5 m"), std::runtime_error);
    EXPECT_EQ(directory.read("override μ.dip"), "value = 3 m # retain\n");
}

TEST(EditSession, ReportsEmbeddedAssignmentsAndMissingRhsAsUnavailable) {
    EditDirectory directory;
    directory.write("code[]\n  string = \"value int = 1\"\n", "DIPfile");
    dip::EditSession project(directory.file("DIPfile"));
    const auto targets = project.value_edit_targets("value");
    ASSERT_EQ(targets.size(), 1u);
    EXPECT_FALSE(targets.front().editable());
    EXPECT_FALSE(project.preview_value(targets.front().id, "2").candidate_valid);
    directory.write("value int\n  !setup\n");
    dip::EditSession standalone(directory.file(), true);
    const auto missing = standalone.value_edit_targets("value");
    ASSERT_EQ(missing.size(), 1u);
    EXPECT_FALSE(missing.front().editable());
}

TEST(EditSession, EditsSharedSchemaDefaultsAndNamedSourceAssignments) {
    EditDirectory directory;
    directory.write(
        "schemas[]\n  name = \"settings\"\n  file = \"schema.dip\"\n"
        "sources[]\n  name = \"input\"\n  filepath = \"input.dip\"\n"
        "code[]\n  file = \"model μ.dip\"\n",
        "DIPfile"
    );
    directory.write("value int = 1 # shared\n", "schema.dip");
    directory.write("value int = 3\n", "input.dip");
    directory.write("first : settings\nsecond : settings\nread int = {input?value}\n");
    dip::EditSession session(directory.file("DIPfile"));
    const auto schema = session.value_edit_targets("first.value");
    ASSERT_EQ(schema.size(), 1u);
    ASSERT_TRUE(schema.front().editable()) << schema.front().unavailable_reason;
    EXPECT_EQ(schema.front().document, "schema.dip");
    session.save_value(schema.front().id, "2");
    EXPECT_EQ(directory.read("schema.dip"), "value int = 2 # shared\n");
    const auto source = session.value_edit_targets("input?value");
    ASSERT_EQ(source.size(), 1u);
    ASSERT_TRUE(source.front().editable()) << source.front().unavailable_reason;
    EXPECT_EQ(source.front().document, "input.dip");
    session.save_value(source.front().id, "4");
    dip::DIP parser;
    parser.add_project(directory.file("DIPfile"));
    const auto env = parser.parse();
    EXPECT_EQ(env["first.value"].as<int>(), 2);
    EXPECT_EQ(env["second.value"].as<int>(), 2);
    EXPECT_EQ(env["read"].as<int>(), 4);
}

TEST(EditSession, InvalidatesTargetsAfterDocumentSavesAndRelocatesSaveAsTargets) {
    EditDirectory directory;
    directory.write("code[]\n  file = \"model μ.dip\"\n", "DIPfile");
    directory.write("value int = 1\n");
    dip::EditSession session(directory.file("DIPfile"));
    auto target = session.value_edit_targets("value").front();
    session.save_document("model μ.dip", "value int = 2\n");
    EXPECT_FALSE(session.preview_value(target.id, "3").candidate_valid);
    target = session.value_edit_targets("value").front();
    const auto destination = directory.file("copied μ project");
    ASSERT_TRUE(session.save_as(destination));
    EXPECT_FALSE(session.preview_value(target.id, "3").candidate_valid);
    target = session.value_edit_targets("value").front();
    ASSERT_TRUE(target.editable()) << target.unavailable_reason;
    session.save_value(target.id, "3");
    EXPECT_EQ(value(destination / snt::core::path_from_utf8("model μ.dip")), 3);
    EXPECT_EQ(value(directory.file()), 2);
}

TEST(EditSession, ProtectsFormattedStringsAndFunctionCallsAndRejectsNonUtf8Source) {
    EditDirectory directory;
    directory.write(
        "base str = \"root\"\nplain str = (\"a\" \"b\")\n"
        "formatted str = f\"{{?base}}/path\"\nfunction int = unavailable()\n"
        "$override\n  function = 3\n"
    );
    dip::EditSession session(directory.file());
    auto target = session.value_edit_targets("plain").front();
    EXPECT_TRUE(target.literal);
    session.save_value(target.id, "(\"new\" \" value\")");
    target = session.value_edit_targets("formatted").front();
    EXPECT_FALSE(target.literal);
    EXPECT_FALSE(session.preview_value(target.id, "\"literal\"").candidate_valid);
    session.save_value(target.id, "\"literal\"", dip::ValueEditPolicy::ReplaceExpression);
    const auto function = session.value_edit_targets("function");
    ASSERT_EQ(function.size(), 2u);
    EXPECT_FALSE(function.back().literal);
    EXPECT_FALSE(session.preview_value(function.back().id, "4").candidate_valid);
    session.save_value(function.back().id, "4", dip::ValueEditPolicy::ReplaceExpression);
    target = session.value_edit_targets("plain").front();
    EXPECT_FALSE(session.preview_value(target.id, "\"" + std::string(1, char(0xff)) + "\"").candidate_valid);
    EXPECT_FALSE(session.preview_value(target.id, std::string("\"a\0b\"", 5)).candidate_valid);
}
