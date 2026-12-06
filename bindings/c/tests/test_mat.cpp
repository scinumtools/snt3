#include <array>
#include <gtest/gtest.h>
#include <memory>
#include <snt/c/dip.h>
#include <snt/c/mat.h>
#include <string>

namespace {
    std::string json(const snt_mat_result* result) {
        snt_mat_error error{};
        size_t required = 0;
        EXPECT_EQ(snt_mat_result_json(result, nullptr, 0, &required, &error), 0);
        std::string value(required, '\0');
        EXPECT_EQ(snt_mat_result_json(result, value.data(), value.size(), &required, &error), 0);
        value.resize(required - 1);
        return value;
    }
} // namespace

TEST(MAT, NativeDipFunctionsAreExplicitlyLoaded) {
    snt_dip_error error{};
    snt_dip* raw = nullptr;
    ASSERT_EQ(snt_dip_parser_create(&raw, &error), 0);
    std::unique_ptr<snt_dip, decltype(&snt_dip_parser_free)> parser(raw, snt_dip_parser_free);
    ASSERT_EQ(snt_dip_parser_load_functions(parser.get(), "materials", &error), 0) << error.message;
    ASSERT_EQ(snt_dip_parser_load_functions(parser.get(), "materials", &error), 0) << error.message;
    ASSERT_EQ(snt_dip_parser_add_string(parser.get(),
        "formula str = \"H2O\"\n"
        "mass float = mat_substance_component_mass({?formula}) u\n"
        "water mat_substance({?formula})\n", &error), 0);
    ASSERT_EQ(snt_dip_parser_parse(parser.get(), &error), 0) << error.message;
    EXPECT_NE(snt_dip_parser_load_functions(parser.get(), "materials", &error), 0);
    for (const auto* path : {"mass", "water.component_mass", "water.electrons"}) {
        snt_dip_node* raw_node = nullptr;
        ASSERT_EQ(snt_dip_environment_get_node(parser.get(), path, &raw_node, &error), 0) << error.message;
        std::unique_ptr<snt_dip_node, decltype(&snt_dip_node_free)> node(raw_node, snt_dip_node_free);
        double value = 0;
        ASSERT_EQ(snt_dip_node_get_double(node.get(), &value, &error), 0);
        EXPECT_NEAR(value, std::string(path) == "water.electrons" ? 10.0 : 18.015286, 1e-5);
    }
}

TEST(MAT, EvaluateElement) {
    snt_mat_result* result = nullptr;
    snt_mat_error error{};
    ASSERT_EQ(snt_mat_element_eval("C{13+2}", 1, nullptr, nullptr, nullptr, nullptr, &result, &error), 0);
    ASSERT_NE(result, nullptr);
    EXPECT_EQ(error.code, 0);
    EXPECT_EQ(error.message, nullptr);
    const std::string value = json(result);
    EXPECT_NE(value.find("\"kind\":\"element\""), std::string::npos);
    EXPECT_NE(value.find("\"charge\":2"), std::string::npos);
    EXPECT_NE(value.find("\"electrons\":4"), std::string::npos);
    snt_mat_result_free(result);
}

TEST(MAT, EvaluateSubstanceWithMatter) {
    snt_mat_result* result = nullptr;
    snt_mat_error error{};
    ASSERT_EQ(snt_mat_substance_eval("H2O", 1, nullptr, "997*kg/m3", "1*L", nullptr, &result, &error), 0);
    ASSERT_NE(result, nullptr);
    const std::string value = json(result);
    EXPECT_NE(value.find("\"kind\":\"substance\""), std::string::npos);
    EXPECT_NE(value.find("\"formula\":\"H2O\""), std::string::npos);
    EXPECT_NE(value.find("\"mass_density\""), std::string::npos);
    snt_mat_result_free(result);
}

TEST(MAT, EvaluateMaterial) {
    snt_mat_result* result = nullptr;
    snt_mat_error error{};
    ASSERT_EQ(
        snt_mat_material_eval(
            "0.965 <H2O> 0.035 <NaCl>", "mass_fraction", 1, nullptr, "1.02*g/cm3", "1*L", nullptr, &result, &error
        ),
        0
    );
    ASSERT_NE(result, nullptr);
    const std::string value = json(result);
    EXPECT_NE(value.find("\"kind\":\"material\""), std::string::npos);
    EXPECT_NE(value.find("\"normalization\":\"mass_fraction\""), std::string::npos);
    snt_mat_result_free(result);
}

TEST(MAT, ReportsErrorsAndSmallBuffers) {
    snt_mat_result* result = nullptr;
    snt_mat_error error{};
    EXPECT_NE(snt_mat_element_eval("H2O)", 1, nullptr, nullptr, nullptr, nullptr, &result, &error), 0);
    EXPECT_EQ(result, nullptr);
    EXPECT_NE(error.code, 0);
    ASSERT_NE(error.message, nullptr);

    ASSERT_EQ(snt_mat_element_eval("C", 1, nullptr, nullptr, nullptr, nullptr, &result, &error), 0);
    size_t required = 0;
    EXPECT_EQ(snt_mat_result_json(result, nullptr, 0, &required, &error), 0);
    EXPECT_GT(required, 1u);
    std::array<char, 2> small{};
    EXPECT_NE(snt_mat_result_json(result, small.data(), small.size(), &required, &error), 0);
    EXPECT_GT(required, small.size());
    snt_mat_result_free(result);
    snt_mat_result_free(nullptr);
}

TEST(MAT, NativeObjectsReturnOwnedQuantities) {
    snt_mat_error error{};
    snt_puq_error quantity_error{};
    snt_mat_substance* water = nullptr;
    ASSERT_EQ(snt_mat_substance_create("H2O", &water, &error), 0);
    snt_puq_quantity* volume = nullptr;
    ASSERT_EQ(snt_mat_substance_get_volume(water, &volume, &error), 0);
    EXPECT_EQ(volume, nullptr);
    snt_puq_quantity* mass = nullptr;
    ASSERT_EQ(snt_mat_substance_get_component_mass(water, &mass, &error), 0);
    ASSERT_NE(mass, nullptr);
    snt_mat_substance_free(water);
    snt_puq_quantity* converted = nullptr;
    ASSERT_EQ(snt_puq_quantity_convert(mass, "u", &converted, &quantity_error), 0);
    double value = 0;
    ASSERT_EQ(snt_puq_quantity_get_value(converted, &value, &quantity_error), 0);
    EXPECT_NEAR(value, 18.015286, 1e-5);
    snt_puq_quantity_free(converted);
    snt_puq_quantity_free(mass);
    EXPECT_NE(snt_mat_element_create(nullptr, nullptr, &error), 0);
    snt_mat_material* material = nullptr;
    EXPECT_NE(snt_mat_material_create_with_norm("H2O", static_cast<snt_mat_norm>(-1), &material, &error), 0);
    EXPECT_EQ(material, nullptr);
    snt_mat_element_free(nullptr);
    snt_mat_substance_free(nullptr);
    snt_mat_material_free(nullptr);
}
