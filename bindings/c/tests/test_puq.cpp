#include <gtest/gtest.h>

#include <snt/c/puq.h>

#include <array>
#include <string>

TEST(PUQ, EvaluateAndFormat) {
    snt_puq_quantity* quantity = nullptr;
    snt_puq_error error{};

    ASSERT_EQ(snt_puq_quantity_eval("1*cm + 2*dm", &quantity, &error), 0);
    ASSERT_NE(quantity, nullptr);
    EXPECT_EQ(error.code, 0);
    EXPECT_EQ(error.message, nullptr);

    std::array<char, 64> output{};
    EXPECT_EQ(snt_puq_quantity_format(quantity, output.data(), output.size(), &error), 0);
    EXPECT_EQ(std::string(output.data()), "21*cm");

    snt_puq_quantity_free(quantity);
}

TEST(PUQ, Convert) {
    snt_puq_quantity* quantity = nullptr;
    snt_puq_quantity* converted = nullptr;
    snt_puq_error error{};

    ASSERT_EQ(snt_puq_quantity_eval("1*km", &quantity, &error), 0);
    ASSERT_EQ(snt_puq_quantity_convert(quantity, "m", &converted, &error), 0);
    ASSERT_NE(converted, nullptr);

    std::array<char, 64> output{};
    EXPECT_EQ(snt_puq_quantity_format(converted, output.data(), output.size(), &error), 0);
    EXPECT_EQ(std::string(output.data()), "1e3*m");

    snt_puq_quantity_free(converted);
    snt_puq_quantity_free(quantity);
}

TEST(PUQ, ReportsErrors) {
    snt_puq_error error{};

    EXPECT_NE(snt_puq_quantity_eval(nullptr, nullptr, &error), 0);
    EXPECT_NE(error.code, 0);
    ASSERT_NE(error.message, nullptr);
    EXPECT_NE(std::string(error.message).find("required"), std::string::npos);

    snt_puq_quantity_free(nullptr);
}

TEST(PUQ, NativeConstructionAndSizedFormatting) {
    snt_puq_error error{};
    snt_puq_quantity* quantity = nullptr;
    ASSERT_EQ(snt_puq_quantity_create_value(3.048, "m", &quantity, &error), 0);
    size_t required = 0;
    ASSERT_EQ(snt_puq_quantity_to_string(quantity, nullptr, 0, &required, &error), 0);
    EXPECT_GT(required, 1);
    std::string text(required, '\0');
    ASSERT_EQ(snt_puq_quantity_to_string(quantity, text.data(), text.size(), &required, &error), 0);
    EXPECT_STREQ(text.c_str(), "3.048*m");
    char small[1];
    EXPECT_NE(snt_puq_quantity_to_string(quantity, small, sizeof(small), &required, &error), 0);
    EXPECT_NE(snt_puq_quantity_to_string(quantity, nullptr, 0, nullptr, &error), 0);
    snt_puq_quantity_free(quantity);
}

TEST(PUQ, ReadsScalarUncertainty) {
    snt_puq_error error{};
    snt_puq_quantity* uncertain = nullptr;
    ASSERT_EQ(snt_puq_quantity_eval("10(2)*m", &uncertain, &error), 0);
    int present = 0;
    ASSERT_EQ(snt_puq_quantity_has_uncertainty(uncertain, &present, &error), 0);
    EXPECT_EQ(present, 1);
    double uncertainty = 0;
    ASSERT_EQ(snt_puq_quantity_get_uncertainty(uncertain, &uncertainty, &error), 0);
    EXPECT_DOUBLE_EQ(uncertainty, 2.0);

    snt_puq_quantity* exact = nullptr;
    ASSERT_EQ(snt_puq_quantity_eval("10*m", &exact, &error), 0);
    ASSERT_EQ(snt_puq_quantity_has_uncertainty(exact, &present, &error), 0);
    EXPECT_EQ(present, 0);
    EXPECT_NE(snt_puq_quantity_get_uncertainty(exact, &uncertainty, &error), 0);

    snt_puq_quantity_free(exact);
    snt_puq_quantity_free(uncertain);
}

TEST(PUQ, ExposesBuiltInCatalogs) {
    snt_puq_error error{};
    size_t required = 0;
    ASSERT_EQ(snt_puq_catalog_text(SNT_PUQ_CATALOG_PREFIXES, 1, nullptr, 0, &required, &error), 0);
    ASSERT_GT(required, 2);
    std::string json(required, '\0');
    ASSERT_EQ(
        snt_puq_catalog_text(SNT_PUQ_CATALOG_PREFIXES, 1, json.data(), json.size(), &required, &error), 0
    );
    EXPECT_NE(json.find("kilo"), std::string::npos);
    EXPECT_EQ(json.front(), '{');
    EXPECT_NE(
        snt_puq_catalog_text(static_cast<snt_puq_catalog>(999), 0, nullptr, 0, &required, &error), 0
    );
}
