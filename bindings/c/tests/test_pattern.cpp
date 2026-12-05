#include <atomic>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <memory>
#include <random>
#include <snt/c/pattern.h>
#include <string>

TEST(PatternC, OwnsResultsAndUsesUtf8Paths) {
    namespace fs = std::filesystem;
    static std::atomic<unsigned> sequence{0};
    const auto directory =
        fs::temp_directory_path() /
        fs::u8path(
            "snt C pattern μ Δοκιμή " + std::to_string(std::random_device{}()) + '-' + std::to_string(sequence++)
        );
    fs::create_directory(directory);
    struct Cleanup {
        fs::path directory;
        ~Cleanup() {
            std::error_code ignored;
            fs::remove_all(directory, ignored);
        }
    } cleanup{directory};
    const auto path = directory / fs::u8path("snapshot café.diph5");
    snt_dip_error error{};
    snt_dip* raw_parser = nullptr;
    ASSERT_EQ(snt_dip_parser_create(&raw_parser, &error), 0);
    std::unique_ptr<snt_dip, decltype(&snt_dip_parser_free)> parser(raw_parser, snt_dip_parser_free);
    ASSERT_EQ(snt_dip_parser_add_string(parser.get(), "signal float64 = 1.5\n", &error), 0);
    ASSERT_EQ(snt_dip_parser_parse(parser.get(), &error), 0);
    ASSERT_EQ(snt_dip_environment_save(parser.get(), path.u8string().c_str(), &error), 0);
    snt_dip_pattern_extractor* raw = nullptr;
    ASSERT_EQ(snt_dip_pattern_extractor_create(path.u8string().c_str(), &raw, &error), 0);
    std::unique_ptr<snt_dip_pattern_extractor, decltype(&snt_dip_pattern_extractor_free)> command(
        raw, snt_dip_pattern_extractor_free
    );
    snt_dip_pattern_options options;
    snt_dip_pattern_options_default(&options);
    options.include_dataset_values = 1;
    ASSERT_EQ(snt_dip_pattern_extractor_argument_options(command.get(), &options, &error), 0);
    snt_dip_pattern* output = nullptr;
    ASSERT_EQ(snt_dip_pattern_extractor_execute(command.get(), &output, &error), 0)
        << (error.message ? error.message : "");
    std::unique_ptr<snt_dip_pattern, decltype(&snt_dip_pattern_free)> result(output, snt_dip_pattern_free);
    command.reset();
    EXPECT_EQ(std::string(snt_dip_pattern_format(result.get())), "hdf5");
    EXPECT_NE(std::string(snt_dip_pattern_to_dipl(result.get())).find("signal float64 = 1.5"), std::string::npos);
    EXPECT_EQ(snt_dip_pattern_extractor_execute(nullptr, &output, &error), 1);
    EXPECT_EQ(output, nullptr);
    const auto contract = directory / fs::u8path("contract Δοκιμή.dip");
    const std::string source = snt_dip_pattern_to_dipl(result.get());
    {
        std::ofstream file(contract, std::ios::binary);
        file << source;
    }
    snt_dip_pattern_checker* raw_checker = nullptr;
    ASSERT_EQ(
        snt_dip_pattern_checker_create(path.u8string().c_str(), contract.u8string().c_str(), &raw_checker, &error), 0
    );
    std::unique_ptr<snt_dip_pattern_checker, decltype(&snt_dip_pattern_checker_free)> checker(
        raw_checker, snt_dip_pattern_checker_free
    );
    snt_dip_pattern_check_result* raw_report = nullptr;
    ASSERT_EQ(snt_dip_pattern_checker_execute(checker.get(), &raw_report, &error), 0)
        << (error.message ? error.message : "");
    std::unique_ptr<snt_dip_pattern_check_result, decltype(&snt_dip_pattern_check_result_free)> report(
        raw_report, snt_dip_pattern_check_result_free
    );
    EXPECT_EQ(snt_dip_pattern_check_result_matches(report.get()), 1);
    auto changed = source;
    const auto at = changed.find("signal float64 = 1.5");
    ASSERT_NE(at, std::string::npos);
    changed.replace(at, std::string("signal float64 = 1.5").size(), "signal float64 = 2.5");
    {
        std::ofstream file(contract, std::ios::binary);
        file << changed;
    }
    ASSERT_EQ(snt_dip_pattern_checker_execute(checker.get(), &raw_report, &error), 0);
    report.reset(raw_report);
    checker.reset();
    EXPECT_EQ(snt_dip_pattern_check_result_matches(report.get()), 0);
    snt_dip_pattern_difference difference{};
    ASSERT_EQ(snt_dip_pattern_check_result_get(report.get(), 0, &difference, &error), 0);
    EXPECT_STREQ(difference.category, "value");
}
