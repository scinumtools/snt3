#include "pch_tests.h"

#include <snt/api/mat_eval.h>
#include <snt/mat/settings.h>

using namespace snt;

TEST(MatCommands, Element) {
    const auto result = api::evaluate_mat_element("C{13+2}");
    EXPECT_EQ(result.element.expression, "C{13+2}");
    EXPECT_EQ(result.element.charge, 2);
    EXPECT_EQ(result.element.electrons, 4.0);
    EXPECT_NEAR(mat::quantity_value(result.element.mass, "u"), 13.002258, 1e-6);
}

TEST(MatCommands, ParticleMasses) {
    const auto proton = api::evaluate_mat_element("[p]");
    const auto neutron = api::evaluate_mat_element("[n]");
    const auto electron = api::evaluate_mat_element("[e]");
    EXPECT_NEAR(mat::quantity_value(proton.element.mass, "u"), mat::MAT_PROTON_MASS_U, 1e-15);
    EXPECT_NEAR(mat::quantity_value(neutron.element.mass, "u"), mat::MAT_NEUTRON_MASS_U, 1e-15);
    EXPECT_NEAR(mat::quantity_value(electron.element.mass, "u"), mat::MAT_ELECTRON_MASS_U, 1e-15);
    EXPECT_EQ(proton.element.charge, 1);
    EXPECT_EQ(neutron.element.charge, 0);
    EXPECT_EQ(electron.element.charge, -1);
    EXPECT_FALSE(proton.element.ion_mass_approximation);
}

TEST(MatCommands, IonMassApproximation) {
    EXPECT_FALSE(api::evaluate_mat_element("U{238+47}").element.ion_mass_approximation);
    EXPECT_TRUE(api::evaluate_mat_element("U{238+47}").element.ion_mass_correction);
    EXPECT_TRUE(api::evaluate_mat_substance("H{1+1}").composite.sum.ion_mass_correction);
    EXPECT_TRUE(api::evaluate_mat_material("<H{1+1}>", "number").composite.sum.ion_mass_correction);
    EXPECT_FALSE(api::evaluate_mat_material("<H{1+1}>", "number").composite.sum.ion_mass_approximation);
    EXPECT_TRUE(api::evaluate_mat_substance("H{1-1}").composite.sum.ion_mass_approximation);
}

TEST(MatCommands, Substance) {
    const auto result = api::evaluate_mat_substance("H2O");
    EXPECT_EQ(result.formula, "H2O");
    EXPECT_NEAR(mat::quantity_value(result.composite.sum.mass, "u"), 18.015286, 1e-6);
    ASSERT_EQ(result.composite.components.size(), 2);
    EXPECT_NEAR(result.composite.sum.protons, 10.0, 1e-12);
}

TEST(MatCommands, Material) {
    mat::MatterSpec matter;
    matter.mass_density = puq::Quantity(1.02, "g/cm3");
    matter.volume = puq::Quantity(1, "L");
    const auto result = api::evaluate_mat_material("0.965 <H2O> 0.035 <NaCl>", "mass_fraction", true, matter);

    EXPECT_EQ(result.expression, "0.965 <H2O> 0.035 <NaCl>");
    EXPECT_EQ(result.normalization, mat::Norm::MASS_FRACTION);
    EXPECT_NEAR(result.reference_count, 1.0, 1e-15);
    ASSERT_TRUE(result.matter.mass.has_value());
    EXPECT_NEAR(mat::quantity_value(*result.matter.mass, "g"), 1020.0, 1e-9);
    ASSERT_EQ(result.matter.components.size(), 2);
    EXPECT_NEAR(
        mat::quantity_value(*result.matter.components[0].mass_density, "g/cm3") +
            mat::quantity_value(*result.matter.components[1].mass_density, "g/cm3"),
        1.02,
        1e-12
    );
}
