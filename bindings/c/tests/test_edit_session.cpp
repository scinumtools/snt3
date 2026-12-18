#include "../../../src/snt/core/path.h"
#include "../../../tests/dip/test_file_helpers.h"

#include <atomic>
#include <filesystem>
#include <gtest/gtest.h>
#include <memory>
#include <random>
#include <snt/c/edit_session.h>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
    struct Directory {
        std::filesystem::path root;
        Directory() {
            static std::atomic<unsigned> sequence{0};
            std::random_device random;
            for (unsigned attempt = 0; attempt < 100; ++attempt) {
                root = std::filesystem::temp_directory_path() /
                       snt::core::path_from_utf8(
                           "snt C edit μ 测试 " + std::to_string(random()) + "-" + std::to_string(sequence.fetch_add(1))
                       );
                if (std::filesystem::create_directory(root))
                    return;
            }
            throw std::runtime_error("Cannot create edit test directory");
        }
        ~Directory() {
            std::error_code ignored;
            std::filesystem::remove_all(root, ignored);
        }
        std::filesystem::path file(const std::string& name) { return root / snt::core::path_from_utf8(name); }
        void write(const std::string& name, const std::string& text) { test_file::write_text(file(name), text); }
        std::string read(const std::string& name) { return test_file::read_text(file(name)); }
    };
    using Session = std::unique_ptr<snt_dip_edit_session, decltype(&snt_dip_edit_session_free)>;
    using Targets = std::unique_ptr<snt_dip_value_edit_targets, decltype(&snt_dip_value_edit_targets_free)>;
    using Preview = std::unique_ptr<snt_dip_preview_result, decltype(&snt_dip_preview_result_free)>;
} // namespace

TEST(DIPEditSession, ProjectSelectionPreviewAndOwnership) {
    Directory dir;
    std::filesystem::create_directory(dir.file("sources"));
    dir.write("DIPfile", "code[]\n  file = \"sources/model μ.dip\"\noverrides[]\n  file = \"override μ.dip\"\n");
    dir.write("sources/model μ.dip", "steps int = 100\r\ndependent int = ({?steps} * 2)\r\n");
    dir.write("override μ.dip", "steps = 150 # keep\r\n");
    snt_dip_error error{};
    snt_dip_edit_session* raw = nullptr;
    const auto artifact = snt::core::path_to_utf8(std::filesystem::canonical(dir.file("DIPfile")));
    ASSERT_EQ(snt_dip_edit_session_create(artifact.c_str(), 0, &raw, &error), 0) << error.message;
    Session session(raw, snt_dip_edit_session_free);
    snt_dip_value_edit_targets* entries = nullptr;
    ASSERT_EQ(snt_dip_edit_session_value_edit_targets(raw, "steps", &entries, &error), 0) << error.message;
    Targets targets(entries, snt_dip_value_edit_targets_free);
    ASSERT_EQ(snt_dip_value_edit_targets_count(entries), 2);
    snt_dip_value_edit_target target{};
    ASSERT_EQ(snt_dip_value_edit_targets_get(entries, 0, &target, &error), 0);
    EXPECT_EQ(target.role, SNT_DIP_LOCATION_OVERRIDE);
    EXPECT_STREQ(target.document, "override μ.dip");
    EXPECT_STREQ(target.value_text, "150");
    EXPECT_TRUE(target.literal);
    EXPECT_STREQ(target.unavailable_reason, "");
    EXPECT_EQ(target.logical_line, 1);
    size_t required = 0;
    ASSERT_EQ(snt_dip_edit_session_document_text(raw, target.document, nullptr, 0, &required, &error), 0);
    std::vector<char> text(required);
    ASSERT_EQ(snt_dip_edit_session_document_text(raw, target.document, text.data(), text.size(), &required, &error), 0);
    EXPECT_EQ(std::string(text.data()).substr(target.range_begin, target.range_end - target.range_begin), "150");
    snt_dip_preview_result* result = nullptr;
    ASSERT_EQ(snt_dip_edit_session_preview_value(raw, target.id, "200", nullptr, &result, &error), 0);
    Preview preview(result, snt_dip_preview_result_free);
    EXPECT_TRUE(snt_dip_preview_result_baseline_valid(result));
    EXPECT_TRUE(snt_dip_preview_result_candidate_valid(result));
    const auto* comparison = snt_dip_preview_result_comparison(result);
    size_t added, removed, changed;
    ASSERT_EQ(snt_dip_comparison_summary(comparison, &added, &removed, &changed, &error), 0);
    EXPECT_EQ(changed, 2);
    EXPECT_EQ(dir.read("override μ.dip"), "steps = 150 # keep\r\n");
    ASSERT_EQ(snt_dip_edit_session_save_value(raw, target.id, "200", nullptr, &error), 0) << error.message;
    EXPECT_EQ(dir.read("override μ.dip"), "steps = 200 # keep\r\n");
    EXPECT_NE(snt_dip_edit_session_save_value(raw, target.id, "300", nullptr, &error), 0);
    session.reset();
    EXPECT_STREQ(target.value_text, "150"); // Snapshot survives session destruction and saves.
    snt_dip_difference difference{};
    ASSERT_EQ(snt_dip_comparison_get(comparison, 0, &difference, &error), 0);
    EXPECT_STREQ(difference.path, "dependent");
}

TEST(DIPEditSession, ValidationPolicyAndExternalChanges) {
    Directory dir;
    const std::string original = "steps int = 1\n  !options [1, 2]\nref int = {?steps}\n";
    dir.write("model μ.dip", original);
    const auto artifact = snt::core::path_to_utf8(dir.file("model μ.dip"));
    snt_dip_error error{};
    snt_dip_edit_session* raw = nullptr;
    ASSERT_EQ(snt_dip_edit_session_create(artifact.c_str(), 0, &raw, &error), 0);
    Session session(raw, snt_dip_edit_session_free);
    snt_dip_value_edit_targets* entries = nullptr;
    ASSERT_EQ(snt_dip_edit_session_value_edit_targets(raw, "steps", &entries, &error), 0);
    Targets targets(entries, snt_dip_value_edit_targets_free);
    snt_dip_value_edit_target target{};
    ASSERT_EQ(snt_dip_value_edit_targets_get(entries, 0, &target, &error), 0);
    for (const char* value : {"3", "\"wrong\"", "2\nother int = 9", "2 # hide", ""}) {
        snt_dip_preview_result* result = nullptr;
        ASSERT_EQ(snt_dip_edit_session_preview_value(raw, target.id, value, nullptr, &result, &error), 0);
        Preview preview(result, snt_dip_preview_result_free);
        EXPECT_FALSE(snt_dip_preview_result_candidate_valid(result));
        ASSERT_GT(snt_dip_preview_result_diagnostic_count(result, 0), 0);
        snt_dip_edit_diagnostic diagnostic{};
        ASSERT_EQ(snt_dip_preview_result_diagnostic_get(result, 0, 0, &diagnostic, &error), 0);
        EXPECT_NE(std::string(diagnostic.message), "");
        EXPECT_NE(snt_dip_edit_session_save_value(raw, target.id, value, nullptr, &error), 0);
        EXPECT_EQ(dir.read("model μ.dip"), original);
    }
    ASSERT_EQ(snt_dip_edit_session_value_edit_targets(raw, "ref", &entries, &error), 0);
    Targets reference(entries, snt_dip_value_edit_targets_free);
    ASSERT_EQ(snt_dip_value_edit_targets_get(entries, 0, &target, &error), 0);
    EXPECT_NE(snt_dip_edit_session_save_value(raw, target.id, "2", nullptr, &error), 0);
    const auto policy = SNT_DIP_EDIT_REPLACE_EXPRESSION;
    ASSERT_EQ(snt_dip_edit_session_save_value(raw, target.id, "2", &policy, &error), 0);
    ASSERT_EQ(snt_dip_edit_session_value_edit_targets(raw, "steps", &entries, &error), 0);
    Targets fresh(entries, snt_dip_value_edit_targets_free);
    ASSERT_EQ(snt_dip_value_edit_targets_get(entries, 0, &target, &error), 0);
    dir.write("model μ.dip", "steps int = 20\n");
    EXPECT_NE(snt_dip_edit_session_save_value(raw, target.id, "2", nullptr, &error), 0);
    EXPECT_EQ(dir.read("model μ.dip"), "steps int = 20\n");
}

TEST(DIPEditSession, NullArgumentsAndInvalidIndicesReturnErrors) {
    snt_dip_error error{};
    snt_dip_edit_session* session = nullptr;
    EXPECT_NE(snt_dip_edit_session_create(nullptr, 0, &session, &error), 0);
    EXPECT_EQ(session, nullptr);
    EXPECT_NE(snt_dip_edit_session_save_value(nullptr, 0, "1", nullptr, &error), 0);
    snt_dip_value_edit_target target{};
    EXPECT_NE(snt_dip_value_edit_targets_get(nullptr, 0, &target, &error), 0);
    EXPECT_EQ(snt_dip_value_edit_targets_count(nullptr), 0);
    EXPECT_EQ(snt_dip_preview_result_comparison(nullptr), nullptr);
    snt_dip_preview_result_free(nullptr);
    snt_dip_value_edit_targets_free(nullptr);
    snt_dip_edit_session_free(nullptr);
}
