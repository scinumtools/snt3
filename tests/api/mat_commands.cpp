#include "pch_tests.h"

#include <snt/api/exceptions.h>
#include <snt/api/mat_eval.h>
#include <snt/mat/settings.h>

using namespace snt;

TEST(MatCommands, Element) {
    api::MATElement command("C{13+2}");
    const auto result = command.execute();
    EXPECT_EQ(result.element.expression, "C{13+2}");
    EXPECT_EQ(result.element.charge, 2);
    EXPECT_EQ(result.element.electrons, 4.0);
    EXPECT_NEAR(mat::quantity_value(result.element.mass, "u"), 13.002258, 1e-6);
}

TEST(MatCommands, ParticleMasses) {
    const auto evaluate = [](const std::string& expression) {
        api::MATElement command(expression);
        return command.execute();
    };
    const auto proton = evaluate("[p]");
    const auto neutron = evaluate("[n]");
    const auto electron = evaluate("[e]");
    EXPECT_NEAR(mat::quantity_value(proton.element.mass, "u"), mat::MAT_PROTON_MASS_U, 1e-15);
    EXPECT_NEAR(mat::quantity_value(neutron.element.mass, "u"), mat::MAT_NEUTRON_MASS_U, 1e-15);
    EXPECT_NEAR(mat::quantity_value(electron.element.mass, "u"), mat::MAT_ELECTRON_MASS_U, 1e-15);
    EXPECT_EQ(proton.element.charge, 1);
    EXPECT_EQ(neutron.element.charge, 0);
    EXPECT_EQ(electron.element.charge, -1);
    EXPECT_FALSE(proton.element.ion_mass_approximation);
}

TEST(MatCommands, IonMassApproximation) {
    api::MATElement uranium("U{238+47}");
    const auto uranium_result = uranium.execute();
    EXPECT_FALSE(uranium_result.element.ion_mass_approximation);
    EXPECT_TRUE(uranium_result.element.ion_mass_correction);

    api::MATSubstance cation("H{1+1}");
    EXPECT_TRUE(cation.execute().composite.sum.ion_mass_correction);

    api::MATMaterial mixture("<H{1+1}>");
    mixture.argument_normalization("number");
    const auto mixture_result = mixture.execute();
    EXPECT_TRUE(mixture_result.composite.sum.ion_mass_correction);
    EXPECT_FALSE(mixture_result.composite.sum.ion_mass_approximation);

    api::MATSubstance anion("H{1-1}");
    EXPECT_TRUE(anion.execute().composite.sum.ion_mass_approximation);
}

TEST(MatCommands, Substance) {
    api::MATSubstance command("H2O");
    const auto result = command.execute();
    EXPECT_EQ(result.formula, "H2O");
    EXPECT_NEAR(mat::quantity_value(result.composite.sum.mass, "u"), 18.015286, 1e-6);
    ASSERT_EQ(result.composite.components.size(), 2);
    EXPECT_NEAR(result.composite.sum.protons, 10.0, 1e-12);
}

TEST(MatCommands, Material) {
    mat::MatterSpec matter;
    matter.mass_density = puq::Quantity(1.02, "g/cm3");
    matter.volume = puq::Quantity(1, "L");
    api::MATMaterial command("0.965 <H2O> 0.035 <NaCl>");
    command.argument_normalization("mass_fraction");
    command.argument_matter(matter);
    const auto result = command.execute();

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

TEST(MatCommands, IndividualArguments) {
    api::MATSubstance command("H2O");
    command.argument_natural(false);
    command.argument_mass_density(puq::Quantity(1.0, "g/cm3"));
    command.argument_volume(puq::Quantity(1.0, "L"));

    const auto result = command.execute();
    ASSERT_TRUE(result.matter.mass.has_value());
    EXPECT_NEAR(mat::quantity_value(*result.matter.mass, "g"), 1000.0, 1e-9);
}

TEST(MatCommands, RejectsInvalidNormalization) {
    api::MATMaterial command("H2O");
    EXPECT_THROW(command.argument_normalization("molarity"), api::ArgumentException);
}
