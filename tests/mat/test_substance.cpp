#include "pch_tests.h"

#include <limits>
#include <snt/mat/exceptions.h>
#include <snt/mat/settings.h>
#include <snt/mat/solvers/substance_solver.h>
#include <snt/mat/substance.h>

using namespace snt;

namespace {

    const mat::ComponentData& find_component(const std::vector<mat::ComponentData>& rows, const std::string& expr) {
        for (const auto& row : rows) {
            if (row.expression == expr)
                return row;
        }
        throw std::runtime_error("component not found: " + expr);
    }

    const mat::CompositeRow& find_row(const mat::CompositeData& data, const std::string& expr) {
        for (const auto& row : data.components) {
            if (row.expression == expr)
                return row;
        }
        throw std::runtime_error("composite row not found: " + expr);
    }

} // namespace

TEST(Substance, Empty) {

    mat::Substance substance;
    EXPECT_TRUE(substance.empty());
    EXPECT_TRUE(substance.data_components().empty());
    EXPECT_TRUE(substance.data_composite().components.empty());
    EXPECT_EQ(substance.to_string(), "Substance()");
}

TEST(Substance, FormulaComposition) {

    mat::Substance water("H2O");
    EXPECT_EQ(water.formula(), "H2O");

    const auto data = water.data_composite();
    ASSERT_EQ(data.components.size(), 2);
    EXPECT_NEAR(mat::quantity_value(data.sum.mass, "u"), 18.015286, 1e-6);
    EXPECT_NEAR(data.sum.protons, 10.0, 1e-12);
    EXPECT_NEAR(data.sum.neutrons, 8.00471, 1e-5);
    EXPECT_NEAR(data.sum.electrons, 10.0, 1e-12);
    EXPECT_NEAR(data.sum.number_fraction, 1.0, 1e-15);
    EXPECT_NEAR(data.sum.mass_fraction, 1.0, 1e-15);

    const auto& hydrogen = find_row(data, "H");
    const auto& oxygen = find_row(data, "O");
    EXPECT_NEAR(hydrogen.number_fraction, 2.0 / 3.0, 1e-15);
    EXPECT_NEAR(oxygen.number_fraction, 1.0 / 3.0, 1e-15);
    EXPECT_NEAR(hydrogen.mass_fraction + oxygen.mass_fraction, 1.0, 1e-14);

    const auto components = water.data_components();
    EXPECT_NEAR(find_component(components, "H").proportion, 2.0, 1e-15);
    EXPECT_NEAR(find_component(components, "O").proportion, 1.0, 1e-15);
}

TEST(Substance, NaturalAndDefaultIsotopes) {

    mat::Substance natural_water("H2O");
    mat::Substance default_water("H2O", 1.0, false);
    EXPECT_NEAR(mat::quantity_value(natural_water.data_composite().sum.mass, "u"), 18.015286, 1e-6);
    EXPECT_NEAR(mat::quantity_value(default_water.data_composite().sum.mass, "u"), 18.010565, 1e-6);

    mat::Substance curium("Cm", 1.0, false);
    EXPECT_NEAR(mat::quantity_value(curium.data_composite().sum.mass, "u"), 243.0613893, 1e-6);
    EXPECT_THROW(mat::Substance("Cm"), mat::SyntaxException);
}

TEST(Substance, IsotopeFormula) {

    mat::Substance substance("B{11}N{14}H{1}6");
    EXPECT_EQ(substance.formula(), "B{11}N{14}H{1}6");
    const auto data = substance.data_composite();
    EXPECT_NEAR(mat::quantity_value(data.sum.mass, "u"), 31.05933, 1e-5);
    EXPECT_NEAR(data.sum.protons, 18.0, 1e-12);
    EXPECT_NEAR(data.sum.neutrons, 13.0, 1e-12);
    EXPECT_NEAR(data.sum.electrons, 18.0, 1e-12);
}

TEST(Substance, MapAndParentheses) {

    mat::Substance braced({{"H", 2}});
    EXPECT_EQ(braced.formula(), "H2");

    mat::Substance mapped({{"H", 2}, {"O", 1}});
    EXPECT_EQ(mapped.formula(), "H2O");
    EXPECT_NEAR(mat::quantity_value(mapped.data_composite().sum.mass, "u"), 18.015286, 1e-6);

    mat::Substance magnesium_nitrate("Mg(NO3)2");
    const auto components = magnesium_nitrate.data_components();
    EXPECT_NEAR(find_component(components, "Mg").proportion, 1.0, 1e-15);
    EXPECT_NEAR(find_component(components, "N").proportion, 2.0, 1e-15);
    EXPECT_NEAR(find_component(components, "O").proportion, 6.0, 1e-15);
}

TEST(Substance, AddElement) {

    mat::Substance substance;
    substance.add("B");
    EXPECT_EQ(substance.formula(), "B");
    EXPECT_NEAR(mat::quantity_value(substance.data_composite().sum.mass, "u"), 10.811028046410001, 1e-12);
    substance.add("H", 2);
    EXPECT_EQ(substance.formula(), "BH2");
    EXPECT_NEAR(find_component(substance.data_components(), "H").proportion, 2.0, 1e-15);
}

TEST(Substance, Nucleons) {

    mat::Substance substance("[p]3[n]2[e]");
    const auto data = substance.data_composite();
    EXPECT_NEAR(data.sum.protons, 3.0, 1e-12);
    EXPECT_NEAR(data.sum.neutrons, 2.0, 1e-12);
    EXPECT_NEAR(data.sum.electrons, 1.0, 1e-12);
    EXPECT_NEAR(mat::quantity_value(data.sum.mass, "u"), 5.039708, 1e-5);
}

TEST(Substance, NumberDensityAndMatter) {

    mat::MatterSpec matter;
    matter.number_density = puq::Quantity(1.5123538e22, "cm-3");
    mat::Substance substance("B{11}N{14}H{1}6", 1.0, true, matter);

    ASSERT_TRUE(substance.get_number_density().has_value());
    ASSERT_TRUE(substance.get_total_number_density().has_value());
    EXPECT_NEAR(mat::quantity_value(*substance.get_number_density(), "cm-3"), 1.5123538e22, 1e6);
    EXPECT_NEAR(mat::quantity_value(*substance.get_total_number_density(), "cm-3"), 1.20988304e23, 1e17);
    ASSERT_TRUE(substance.get_mass_density().has_value());
    EXPECT_NEAR(mat::quantity_value(*substance.get_mass_density(), "g/cm3"), 0.780, 1e-6);

    const auto data = substance.data_matter();
    ASSERT_EQ(data.components.size(), 3);
    ASSERT_TRUE(data.sum.number_density.has_value());
    ASSERT_TRUE(data.sum.mass_density.has_value());
    EXPECT_NEAR(mat::quantity_value(*data.sum.number_density, "cm-3"), 1.20988304e23, 1e17);
    EXPECT_NEAR(mat::quantity_value(*data.sum.mass_density, "g/cm3"), 0.780, 1e-6);
    EXPECT_FALSE(data.sum.count.has_value());
    EXPECT_FALSE(data.sum.mass.has_value());

    mat::Substance atomic("H2O", 1.0, false, matter);
    const auto atomic_data = atomic.data_matter();
    EXPECT_NEAR(mat::quantity_value(*atomic_data.components[0].number_density, "cm-3"), 2.0 * 1.5123538e22, 1e6);
    EXPECT_NEAR(mat::quantity_value(*atomic_data.components[1].number_density, "cm-3"), 1.5123538e22, 1e6);
}

TEST(Substance, VolumeAndMass) {

    mat::MatterSpec matter;
    matter.mass_density = puq::Quantity(997, "kg/m3");
    matter.volume = puq::Quantity(1, "L");
    mat::Substance water("H2O", 1.0, false, matter);

    ASSERT_TRUE(water.get_mass().has_value());
    EXPECT_NEAR(mat::quantity_value(*water.get_mass(), "g"), 997.0, 1e-8);
    const auto data = water.data_matter();
    ASSERT_TRUE(data.sum.mass.has_value());
    ASSERT_TRUE(data.sum.count.has_value());
    EXPECT_NEAR(mat::quantity_value(*data.sum.mass, "g"), 997.0, 1e-8);

    mat::MatterSpec incomplete;
    incomplete.volume = puq::Quantity(1, "L");
    mat::Substance partial("H2O", 1.0, false, incomplete);
    EXPECT_TRUE(partial.get_volume().has_value());
    EXPECT_FALSE(partial.get_mass().has_value());
    EXPECT_FALSE(partial.get_mass_density().has_value());
    EXPECT_FALSE(partial.data_matter().sum.mass.has_value());
}

TEST(Substance, SuppliedZeroAndInconsistentMatter) {

    mat::MatterSpec zero;
    zero.mass_density = puq::Quantity(0, "g/cm3");
    mat::Substance vacuum("H2O", 1.0, false, zero);
    ASSERT_TRUE(vacuum.get_mass_density().has_value());
    ASSERT_TRUE(vacuum.get_number_density().has_value());
    EXPECT_DOUBLE_EQ(mat::quantity_value(*vacuum.get_mass_density(), "g/cm3"), 0.0);
    EXPECT_DOUBLE_EQ(mat::quantity_value(*vacuum.get_number_density(), "cm-3"), 0.0);

    mat::MatterSpec inconsistent;
    inconsistent.mass_density = puq::Quantity(1, "g/cm3");
    inconsistent.number_density = puq::Quantity(1, "cm-3");
    EXPECT_THROW(mat::Substance("H2O", 1.0, false, inconsistent), mat::MatterException);
}

TEST(Substance, FiniteAndRoundedMatter) {

    mat::MatterSpec rounded;
    rounded.mass_density = puq::Quantity(0.997, "g/cm3");
    rounded.number_density = puq::Quantity(3.3327665e22, "cm-3");
    EXPECT_NO_THROW(mat::Substance("H2O", 1.0, true, rounded));

    mat::MatterSpec infinite;
    infinite.volume = puq::Quantity(std::numeric_limits<double>::infinity(), "L");
    EXPECT_THROW(mat::Substance("H2O", 1.0, true, infinite), mat::MatterException);

    mat::MatterSpec not_a_number;
    not_a_number.volume = puq::Quantity(std::numeric_limits<double>::quiet_NaN(), "L");
    EXPECT_THROW(mat::Substance("H2O", 1.0, true, not_a_number), mat::MatterException);

    mat::MatterSpec infinite_density;
    infinite_density.mass_density = puq::Quantity(std::numeric_limits<double>::infinity(), "g/cm3");
    EXPECT_THROW(mat::Substance("H2O", 1.0, true, infinite_density), mat::MatterException);
}

TEST(Substance, InvalidExpressions) {

    EXPECT_THROW(mat::Substance(""), mat::SyntaxException);
    EXPECT_THROW(mat::Substance("H2O)"), mat::SyntaxException);
    EXPECT_THROW(mat::Substance("(H2O"), mat::SyntaxException);
    EXPECT_THROW(mat::Substance("H{}"), mat::SyntaxException);
    EXPECT_THROW(mat::Substance("H{12"), mat::SyntaxException);
    EXPECT_THROW(mat::Substance("[x]"), mat::SyntaxException);
    EXPECT_THROW(mat::Substance("H +"), mat::SyntaxException);
    EXPECT_THROW(mat::Substance("H0"), mat::SyntaxException);
}

TEST(Substance, Arithmetic) {

    mat::Substance water("H2O", 2.0);
    EXPECT_DOUBLE_EQ((water * 3.0).get_proportion(), 6.0);
    mat::Substance sum = mat::Substance("H2O") + mat::Substance("H2O");
    EXPECT_NEAR(find_component(sum.data_components(), "H").proportion, 4.0, 1e-15);
    EXPECT_NEAR(find_component(sum.data_components(), "O").proportion, 2.0, 1e-15);
}

TEST(Substance, AdditionRequiresMatchingIsotopeSelection) {
    const mat::Substance natural("H2O", 1.0, true);
    const mat::Substance defaults("H2O", 1.0, false);
    EXPECT_THROW(natural + defaults, mat::SyntaxException);
    EXPECT_THROW(defaults + natural, mat::SyntaxException);
    for (bool use_natural : {true, false}) {
        const mat::Substance water("H2O", 1.0, use_natural);
        const mat::Substance salt("NaCl", 1.0, use_natural);
        const auto sum = water + salt;
        EXPECT_NEAR(
            mat::quantity_value(sum.get_component_mass(), "u"),
            mat::quantity_value(water.get_component_mass() + salt.get_component_mass(), "u"),
            1e-12
        );
        EXPECT_DOUBLE_EQ(sum.protons(), water.protons() + salt.protons());
        EXPECT_DOUBLE_EQ(sum.electrons(), water.electrons() + salt.electrons());
    }
}

TEST(Substance, AddRecomputesMatterFromSuppliedInputs) {
    mat::MatterSpec spec;
    spec.mass_density = puq::Quantity(1, "g/cm3");
    spec.volume = puq::Quantity(1, "L");
    mat::Substance substance("H2", 1.0, true, spec);
    substance.add("O");
    const mat::Substance water("H2O", 1.0, true, spec);
    EXPECT_EQ(substance.formula(), "H2O");
    EXPECT_NEAR(
        mat::quantity_value(*substance.get_number_density(), "cm-3") /
            mat::quantity_value(*water.get_number_density(), "cm-3"),
        1.0,
        1e-14
    );
    EXPECT_NEAR(mat::quantity_value(*substance.data_matter().sum.mass, "g"), 1000.0, 1e-10);

    spec.number_density = water.get_number_density();
    mat::Substance constrained("H2O", 1.0, true, spec);
    EXPECT_THROW(constrained.add("H"), mat::MatterException);
    EXPECT_EQ(constrained.formula(), "H2O");
    EXPECT_DOUBLE_EQ(find_component(constrained.data_components(), "H").proportion, 2.0);
}

TEST(Substance, RejectsCountOverflow) {
    for (const auto& expression : {"H65536*65537", "(H65536)65537", "H2147483647H", "H2147483648"})
        EXPECT_THROW((void)mat::Substance(expression), mat::SyntaxException) << expression;

    mat::Substance large({{"H", std::numeric_limits<int>::max()}});
    EXPECT_THROW(large + mat::Substance("H"), mat::SyntaxException);
    EXPECT_THROW(large.add("H"), mat::SyntaxException);
    EXPECT_DOUBLE_EQ(find_component(large.data_components(), "H").proportion, std::numeric_limits<int>::max());
}

TEST(Substance, MatterRequiresSingleValues) {
    for (auto field :
         {&mat::MatterSpec::volume,
          &mat::MatterSpec::mass,
          &mat::MatterSpec::mass_density,
          &mat::MatterSpec::number_density}) {
        const std::string unit = field == &mat::MatterSpec::volume         ? "L"
                                 : field == &mat::MatterSpec::mass         ? "g"
                                 : field == &mat::MatterSpec::mass_density ? "g/cm3"
                                                                           : "cm-3";
        mat::MatterSpec spec;
        spec.*field = puq::Quantity("[1,-1]*" + unit);
        EXPECT_THROW(mat::Substance("H2O", 1, true, spec), mat::MatterException);
        EXPECT_THROW(mat::Element("H", 1, true, spec), mat::MatterException);
    }
}
