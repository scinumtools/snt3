#include "pch_tests.h"

#include <snt/dip/cursor.h>
#include <snt/dip/dip.h>
#include <snt/dip/exceptions.h>
#include <snt/dip/inspect/inspector.h>
#include <snt/puq/exceptions.h>

#ifdef SNT_DIP_ENABLE_MAT
#include <snt/mat/element.h>
#include <snt/mat/material.h>
#include <snt/mat/substance.h>
#endif

using namespace snt;

#ifdef SNT_DIP_ENABLE_MAT

namespace {
    double quantity(const dip::Environment& env, const std::string& path, const std::string& unit) {
        const auto value = env.request_value("?" + path, dip::RequestType::Reference, unit);
        return val::ArrayValueFloat64(value.get()).get_value(0);
    }
}

TEST(DefaultFunctions, MatScalarsAreRegisteredAutomaticallyAndPreserveUnits) {
    dip::DIP parser;
    parser.add_string(R"DIPL(
formula str = "H2O"
natural bool = false
mass float = mat_substance_component_mass({?formula}) kg
carbon_mass float = mat_element_component_mass("C", {?natural}) u
protons float = mat_substance_protons("H2O")
electrons float = mat_element_electrons("H{1+1}")
group
  formula str = "NaCl"
  mass float = mat_substance_component_mass({.formula}) u
)DIPL");
    const auto env = parser.parse(true);
    EXPECT_NEAR(quantity(env, "mass", "u"), mat::quantity_value(mat::Substance("H2O").get_component_mass(), "u"), 1e-10);
    EXPECT_DOUBLE_EQ(env["carbon_mass"].as<double>(), mat::quantity_value(mat::Element("C", 1, false).get_component_mass(), "u"));
    EXPECT_DOUBLE_EQ(env["protons"].as<double>(), 10);
    EXPECT_DOUBLE_EQ(env["electrons"].as<double>(), 0);
    EXPECT_DOUBLE_EQ(env["group.mass"].as<double>(), mat::quantity_value(mat::Substance("NaCl").get_component_mass(), "u"));

    bool recorded = false;
    for (const auto& event : dip::Inspector(env).graph().events)
        for (const auto& read : event.reads)
            recorded |= read.target == "?formula";
    EXPECT_TRUE(recorded);
}

TEST(DefaultFunctions, MatNodeImportsUseTheSamePropertiesAsScalarFunctions) {
    dip::DIP parser;
    parser.add_string(R"DIPL(
carbon mat_element("C")
water mat_substance("H2O")
mixture mat_material("0.2 <H2O> 0.8 <NaCl>", "mass_fraction")
mass float = mat_material_composite_mass("0.2 <H2O> 0.8 <NaCl>", "mass_fraction") u
protons float = mat_material_protons("0.2 <H2O> 0.8 <NaCl>", "mass_fraction")
expression str = mat_substance_expression("H2O")
copied float = {?water.component_mass} kg
)DIPL");
    const auto env = parser.parse();
    EXPECT_EQ(env["water.expression"].as<std::string>(), "H2O");
    EXPECT_EQ(env["expression"].as<std::string>(), "H2O");
    EXPECT_DOUBLE_EQ(env["carbon.protons"].as<double>(), 6);
    EXPECT_DOUBLE_EQ(env["water.electrons"].as<double>(), 10);
    EXPECT_DOUBLE_EQ(quantity(env, "water.component_mass", "u"), quantity(env, "water.composite_mass", "u"));
    EXPECT_DOUBLE_EQ(quantity(env, "mass", "u"), quantity(env, "mixture.composite_mass", "u"));
    EXPECT_DOUBLE_EQ(env["protons"].as<double>(), env["mixture.protons"].as<double>());
    EXPECT_NEAR(quantity(env, "copied", "u"), quantity(env, "water.component_mass", "u"), 1e-10);
}

TEST(DefaultFunctions, MaterialNormalizationAndNaturalSelectionFollowMat) {
    for (const auto norm : {"number", "number_fraction", "mass_fraction"}) {
        dip::DIP parser;
        parser.add_string(
            std::string("norm str = \"") + norm + "\"\n"
            "result float = mat_material_composite_mass(\"2 <H2O> 3 <NaCl>\", {?norm}, false) u\n"
        );
        const auto env = parser.parse();
        const mat::Material expected("2 <H2O> 3 <NaCl>", mat::norm_from_string(norm), false);
        EXPECT_DOUBLE_EQ(env["result"].as<double>(), mat::quantity_value(expected.get_composite_mass(), "u"));
    }
}

TEST(DefaultFunctions, MatRejectsInvalidArgumentCountsTypesShapesAndResults) {
    for (const auto* call : {
             "mat_substance_component_mass()",
             "mat_substance_component_mass(\"H2O\", true, false)",
             "mat_substance_component_mass(12)",
             "mat_substance_component_mass(true)",
             "mat_substance_component_mass(\"H2O\", 1)",
             "mat_substance_component_mass({?formulas})",
             "mat_substance_component_mass({?absent})",
             "mat_substance_component_mass(\"H2O\", {?flags})",
             "mat_substance_component_mass(\"H2O\", 1 cm)",
             "mat_substance_component_mass(\"NotAnElement\")",
             "mat_material_composite_mass(\"<H2O>\", \"invalid\")",
             "mat_material_composite_mass(\"<H2O>\", true)",
             "mat_material_composite_mass(\"<H2O>\", \"number\", \"false\")",
         }) {
        SCOPED_TRACE(call);
        dip::DIP parser;
        parser.add_string(
            std::string("formulas str[1] = [\"H2O\"]\nabsent str = none\nflags bool[1] = [true]\nresult float = ") +
            call + " u\n"
        );
        EXPECT_THROW(parser.parse(), std::exception);
    }
    dip::DIP wrong_units;
    wrong_units.add_string("result float = mat_substance_component_mass(\"H2O\") m\n");
    EXPECT_THROW(wrong_units.parse(), puq::Exception);

    dip::DIP wrong_context;
    wrong_context.add_string("result float = mat_substance(\"H2O\") u\n");
    EXPECT_THROW(wrong_context.parse(), dip::EnvironmentException);
}

TEST(DefaultFunctions, EveryParserGetsBuiltinsWithoutReplacingCustomFunctions) {
    for (int index = 0; index < 2; ++index) {
        dip::DIP parser;
        parser.add_function_value("custom", [](const dip::Environment&) -> dip::ValueNodeData {
            return {std::make_unique<val::ArrayValueFloat64>(7), std::nullopt};
        });
        parser.add_string("mass float = mat_substance_component_mass(\"H2O\") u\ncustom float = custom()\n");
        const auto env = parser.parse();
        EXPECT_DOUBLE_EQ(env["custom"].as<double>(), 7);
        EXPECT_EQ(env.functions.get_value_info("custom").id.find("_FUNCTION0"), env.functions.get_value_info("custom").id.size() - 10);
        EXPECT_THROW(parser.add_function_value("mat_substance_component_mass", [](const dip::Environment&) -> dip::ValueNodeData {
            return {};
        }), dip::EnvironmentException);
    }
}

#else

TEST(DefaultFunctions, MatFunctionsAreAbsentWhenMatIsDisabled) {
    dip::DIP parser;
    parser.add_string("result float = mat_substance_component_mass(\"H2O\") u\n");
    EXPECT_THROW(parser.parse(), dip::EnvironmentException);
    dip::DIP importer;
    importer.add_string("water mat_substance(\"H2O\")\n");
    EXPECT_THROW(importer.parse(), dip::EnvironmentException);
}

#endif
