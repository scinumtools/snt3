#include "pch_tests.h"

#include <limits>
#include <snt/mat/element.h>
#include <snt/mat/exceptions.h>
#include <snt/mat/ionization.h>
#include <snt/mat/settings.h>

using namespace snt;

namespace {

    double mass_u(const mat::Element& element) {
        return mat::quantity_value(element.get_component_mass(), mat::MAT_UNIT_ATOMIC_MASS);
    }

} // namespace

TEST(Element, Nucleons) {

    // Yes, these once printed as literal "{m_p}" placeholders. No, that was
    // not a newly discovered particle.
    mat::Element element("[p]");
    EXPECT_EQ(element.to_string(), "[p]");
    EXPECT_NEAR(mass_u(element), mat::MAT_PROTON_MASS_U, 1e-15);
    EXPECT_EQ(element.protons(), 1);
    EXPECT_DOUBLE_EQ(element.neutrons(), 0);
    EXPECT_EQ(element.electrons(), 0);
    EXPECT_EQ(element.get_selection(), mat::IsotopeSelection::PARTICLE);

    element = mat::Element("[n]");
    EXPECT_EQ(element.to_string(), "[n]");
    EXPECT_NEAR(mass_u(element), mat::MAT_NEUTRON_MASS_U, 1e-15);
    EXPECT_EQ(element.protons(), 0);
    EXPECT_DOUBLE_EQ(element.neutrons(), 1);
    EXPECT_EQ(element.electrons(), 0);

    element = mat::Element("[e]");
    EXPECT_EQ(element.to_string(), "[e]");
    EXPECT_NEAR(mass_u(element), mat::MAT_ELECTRON_MASS_U, 1e-15);
    EXPECT_EQ(element.protons(), 0);
    EXPECT_DOUBLE_EQ(element.neutrons(), 0);
    EXPECT_EQ(element.electrons(), 1);
}

TEST(Element, Isotopes) {

    mat::Element element("H{1}");
    EXPECT_EQ(element.to_string(), "H{1}");
    EXPECT_NEAR(mass_u(element), 1.00782503223, 1e-12);
    EXPECT_EQ(element.protons(), 1);
    EXPECT_DOUBLE_EQ(element.neutrons(), 0);
    EXPECT_EQ(element.electrons(), 1);
    EXPECT_EQ(element.get_isotope(), 1);
    EXPECT_DOUBLE_EQ(element.get_effective_isotope_number(), 1);

    element = mat::Element("D");
    EXPECT_EQ(element.to_string(), "H{2}");
    EXPECT_NEAR(mass_u(element), 2.01410177812, 1e-12);
    EXPECT_DOUBLE_EQ(element.neutrons(), 1);

    element = mat::Element("T");
    EXPECT_EQ(element.to_string(), "H{3}");
    EXPECT_NEAR(mass_u(element), 3.0160492779, 1e-12);
    EXPECT_DOUBLE_EQ(element.neutrons(), 2);

    element = mat::Element("Mg{24}");
    EXPECT_EQ(element.to_string(), "Mg{24}");
    EXPECT_NEAR(mass_u(element), 23.985041697, 1e-9);
    EXPECT_EQ(element.protons(), 12);
    EXPECT_DOUBLE_EQ(element.neutrons(), 12);

    element = mat::Element("Cm{245}");
    EXPECT_EQ(element.to_string(), "Cm{245}");
    EXPECT_NEAR(mass_u(element), 245.0654915, 1e-9);
    EXPECT_EQ(element.protons(), 96);
    EXPECT_DOUBLE_EQ(element.neutrons(), 149);
}

TEST(Element, NaturalAbundance) {

    mat::Element element("B");
    EXPECT_EQ(element.to_string(), "B");
    EXPECT_NEAR(mass_u(element), 10.811028046410001, 1e-12);
    EXPECT_NEAR(element.get_natural_abundance_sum(), 1.0, 1e-15);
    EXPECT_EQ(element.protons(), 5);
    EXPECT_NEAR(element.neutrons(), 5.801, 1e-12);
    EXPECT_NEAR(element.get_effective_isotope_number(), 10.801, 1e-12);
    EXPECT_EQ(element.get_selection(), mat::IsotopeSelection::NATURAL);
    EXPECT_EQ(element.data().charge, 0);

    element = mat::Element("Mg");
    EXPECT_NEAR(mass_u(element), 24.3051, 1e-4);
    EXPECT_EQ(element.protons(), 12);
    EXPECT_NEAR(element.neutrons(), 12.3202, 1e-4);

    EXPECT_THROW(mat::Element("Cm"), mat::SyntaxException);
    EXPECT_THROW(mat::Element("Tc"), mat::SyntaxException);
}

TEST(Element, UnknownSymbol) {

    try {
        mat::Element element("Xx");
        FAIL() << "Expected mat::SyntaxException";
    } catch (const mat::SyntaxException& error) {
        EXPECT_EQ(error.info().message, "Unknown element");
    }
}

TEST(Element, DefaultIsotope) {

    mat::Element carbon("C", 1, false);
    EXPECT_EQ(carbon.to_string(), "C");
    EXPECT_EQ(carbon.get_isotope(), 0);
    EXPECT_DOUBLE_EQ(carbon.get_effective_isotope_number(), 12);
    EXPECT_NEAR(mass_u(carbon), 12.0, 1e-12);
    EXPECT_EQ(carbon.get_selection(), mat::IsotopeSelection::DEFAULT);

    mat::Element curium("Cm", 1, false);
    EXPECT_EQ(curium.get_isotope(), 0);
    EXPECT_DOUBLE_EQ(curium.get_effective_isotope_number(), 243);
    EXPECT_NEAR(mass_u(curium), 243.0613893, 1e-9);

    mat::Element technetium("Tc", 1, false);
    EXPECT_EQ(technetium.get_isotope(), 0);
    EXPECT_DOUBLE_EQ(technetium.get_effective_isotope_number(), 98);
    EXPECT_NEAR(mass_u(technetium), 97.9072124, 1e-9);

    mat::Element radon("Rn", 1, false);
    EXPECT_DOUBLE_EQ(radon.get_effective_isotope_number(), 222);
    EXPECT_NEAR(mass_u(radon), 222.0175782, 1e-9);

    mat::Element radium("Ra", 1, false);
    EXPECT_DOUBLE_EQ(radium.get_effective_isotope_number(), 226);
    EXPECT_NEAR(mass_u(radium), 226.0254103, 1e-9);

    mat::Element neptunium("Np", 1, false);
    EXPECT_DOUBLE_EQ(neptunium.get_effective_isotope_number(), 237);
    EXPECT_NEAR(mass_u(neptunium), 237.0481736, 1e-9);

    mat::Element plutonium("Pu", 1, false);
    EXPECT_DOUBLE_EQ(plutonium.get_effective_isotope_number(), 244);
    EXPECT_NEAR(mass_u(plutonium), 244.0642053, 1e-9);
}

TEST(Element, Charge) {

    mat::Element neutral("H{1}");
    mat::Element proton("H{1+1}");

    // The isotope snapshot and CODATA particle masses come from different
    // evaluations. This independent check still detects an omitted or reversed
    // 1.46e-8 u ionization correction without requiring identical source data.
    EXPECT_NEAR(mass_u(proton), mat::MAT_PROTON_MASS_U, 1e-9);
    EXPECT_NEAR(
        mass_u(proton),
        mass_u(neutral) - mat::MAT_ELECTRON_MASS_U + 13.598434599702 / mat::MAT_ATOMIC_MASS_ENERGY_EV,
        1e-15
    );
    EXPECT_EQ(proton.electrons(), 0);
    EXPECT_EQ(proton.get_charge(), 1);
    EXPECT_EQ(proton.to_string(), "H{1+1}");

    mat::Element hydride("H{1-1}");
    EXPECT_NEAR(mass_u(hydride), mass_u(neutral) + mat::MAT_ELECTRON_MASS_U, 1e-15);
    EXPECT_EQ(hydride.electrons(), 2);
    EXPECT_EQ(hydride.get_charge(), -1);
    EXPECT_EQ(hydride.to_string(), "H{1-1}");

    mat::Element anion("C{13-2}");
    EXPECT_NEAR(mass_u(anion), 13.00335483507 + 2 * mat::MAT_ELECTRON_MASS_U, 1e-15);
    EXPECT_EQ(anion.electrons(), 8);
    EXPECT_EQ(anion.get_charge(), -2);
    EXPECT_EQ(anion.to_string(), "C{13-2}");

    mat::Element cation("C{13+2}");
    EXPECT_NEAR(
        mass_u(cation),
        13.00335483507 - 2 * mat::MAT_ELECTRON_MASS_U + 35.643431 / mat::MAT_ATOMIC_MASS_ENERGY_EV,
        1e-15
    );
    EXPECT_EQ(cation.electrons(), 4);
    EXPECT_EQ(cation.get_charge(), 2);
    EXPECT_EQ(cation.to_string(), "C{13+2}");

    EXPECT_THROW(mat::Element("H{1+2}"), mat::SyntaxException);
}

TEST(Element, Arithmetic) {

    mat::Element one("B");
    mat::Element two("B", 2);
    EXPECT_EQ((one + two).get_proportion(), 3);
    EXPECT_EQ((one * 3).get_proportion(), 3);
    EXPECT_EQ(two.to_string(), "B");
    EXPECT_THROW(one + mat::Element("C"), mat::SyntaxException);
}

TEST(Element, Matter) {

    mat::MatterSpec matter;
    matter.mass_density = puq::Quantity(1, "g/cm3");
    matter.volume = puq::Quantity(1, "L");
    mat::Element element("B", 1, true, matter);

    ASSERT_TRUE(element.get_mass_density().has_value());
    ASSERT_TRUE(element.get_number_density().has_value());
    ASSERT_TRUE(element.get_total_number_density().has_value());
    ASSERT_TRUE(element.get_mass().has_value());
    EXPECT_NEAR(mat::quantity_value(*element.get_mass(), "g"), 1000.0, 1e-9);

    const auto rows = element.data_matter();
    ASSERT_EQ(rows.components.size(), 1);
    ASSERT_TRUE(rows.components.front().number_density.has_value());
    EXPECT_NEAR(mat::quantity_value(*rows.components.front().mass_density, "g/cm3"), 1.0, 1e-12);
    EXPECT_NEAR(mat::quantity_value(*rows.sum.mass, "g"), 1000.0, 1e-9);
}

TEST(Element, ParticleChargeConservation) {
    for (const auto& expression : {"[p]", "[n]", "[e]", "H{1+1}", "H{1-1}", "C{13+2}"}) {
        const auto data = mat::Element(expression).data();
        EXPECT_DOUBLE_EQ(data.charge, data.protons - data.electrons);
    }
}

TEST(Element, ValidatesExplicitIsotopesAndAliases) {
    for (const auto& expression : {"H{0}", "H{0+1}", "D{3}", "D{0}", "T{2}", "T{0}"})
        EXPECT_THROW((void)mat::Element(expression), mat::SyntaxException) << expression;
    EXPECT_EQ(mat::Element("D{2+1}").to_string(), "H{2+1}");
    EXPECT_EQ(mat::Element("T{3-1}").to_string(), "H{3-1}");
    EXPECT_EQ(mat::Element("H{+1}").get_charge(), 1);
}

TEST(Element, ArithmeticChecksSelectionAndCountRange) {
    mat::Element natural("B", 1, true), defaults("B", 1, false);
    EXPECT_THROW(natural + defaults, mat::SyntaxException);
    EXPECT_THROW(defaults + natural, mat::SyntaxException);
    EXPECT_THROW(natural.math_multiply(&defaults), mat::SyntaxException);
    EXPECT_EQ(natural.get_proportion(), 1);
    EXPECT_EQ((natural + natural).get_proportion(), 2);
    EXPECT_EQ((defaults + defaults).get_proportion(), 2);

    mat::Element large("H", std::numeric_limits<int>::max());
    const mat::Element one("H");
    EXPECT_THROW(large + one, mat::SyntaxException);
    EXPECT_THROW(large * 2, mat::SyntaxException);
    EXPECT_THROW(one * -1, mat::SyntaxException);
    EXPECT_THROW(mat::Element("H", -1), mat::SyntaxException);
    EXPECT_EQ(large.get_proportion(), std::numeric_limits<int>::max());
    EXPECT_EQ((large * 0).get_proportion(), 0);
}

TEST(Element, IonMassApproximationIsExplicit) {
    EXPECT_FALSE(mat::Element("U{238+47}").data().ion_mass_approximation);
    EXPECT_TRUE(mat::Element("U{238+47}").data().ion_mass_correction);
    EXPECT_TRUE(mat::Element("H{1-1}").data().ion_mass_approximation);
    EXPECT_FALSE(mat::Element("H{1+1}").uses_ion_mass_approximation());
    EXPECT_TRUE(mat::Element("H{1+1}").uses_ion_mass_correction());
    EXPECT_FALSE(mat::Element("U{238}").data().ion_mass_approximation);
    EXPECT_FALSE(mat::Element("[p]").data().ion_mass_approximation);
    EXPECT_FALSE(mat::Element("[e]").data().ion_mass_approximation);
}

TEST(Element, PositiveIonizationCorrectionAndMissingStages) {
    // Both stages are needed for He2+; using the next single stage or a negative
    // binding-energy sign would disagree with this independent NIST sum.
    const mat::Element helium("He{4+2}");
    const auto data = helium.data();
    ASSERT_TRUE(data.applied_ionization_energy_eV);
    EXPECT_NEAR(*data.applied_ionization_energy_eV, 79.0051545392, 1e-12);
    EXPECT_NEAR(
        mass_u(helium),
        4.00260325413 - 2 * mat::MAT_ELECTRON_MASS_U + 79.0051545392 / mat::MAT_ATOMIC_MASS_ENERGY_EV,
        1e-15
    );
    EXPECT_NEAR(*mat::cumulative_ionization_energy(1, 1), 13.598434599702, 1e-13);
    EXPECT_EQ(*mat::cumulative_ionization_energy(2, 0), 0.0);
    EXPECT_FALSE(mat::cumulative_ionization_energy(1, 2));
    EXPECT_FALSE(mat::cumulative_ionization_energy(118, 1));
    EXPECT_FALSE(mat::cumulative_ionization_energy(110, 108));

    for (bool natural : {true, false}) {
        const mat::Element neutral("He", 1, natural);
        const mat::Element ion("He{+2}", 1, natural);
        EXPECT_NEAR(
            mass_u(ion),
            mass_u(neutral) - 2 * mat::MAT_ELECTRON_MASS_U + 79.0051545392 / mat::MAT_ATOMIC_MASS_ENERGY_EV,
            1e-15
        );
    }
    const mat::Element unknown("Og{294+1}");
    EXPECT_TRUE(unknown.uses_ion_mass_approximation());
    EXPECT_FALSE(unknown.uses_ion_mass_correction());
    EXPECT_FALSE(unknown.data().applied_ionization_energy_eV);
    EXPECT_NEAR(mass_u(unknown), mass_u(mat::Element("Og{294}")) - mat::MAT_ELECTRON_MASS_U, 1e-13);
    const mat::Element incomplete("Ds{281+108}");
    EXPECT_TRUE(incomplete.uses_ion_mass_approximation());
    EXPECT_FALSE(incomplete.data().applied_ionization_energy_eV); // No partial correction
}

TEST(Element, CompiledNistDataRetainsUncertaintiesAndCoverage) {
    const auto hydrogen = mat::find_ionization_energy(1, 0);
    ASSERT_NE(hydrogen, nullptr);
    ASSERT_TRUE(hydrogen->energy_eV);
    EXPECT_DOUBLE_EQ(*hydrogen->energy_eV, 13.598434599702);
    ASSERT_TRUE(hydrogen->uncertainty_eV);
    EXPECT_DOUBLE_EQ(*hydrogen->uncertainty_eV, 1.2e-11);
    EXPECT_EQ(hydrogen->method, mat::IonizationMethod::THEORETICAL);
    EXPECT_EQ(hydrogen->references, "HDEL");
    EXPECT_EQ(hydrogen->reported_energy, "13.598434599702");
    EXPECT_FALSE(mat::ionization_data_version().empty());
    EXPECT_EQ(mat::find_ionization_energy(1, 1), nullptr);
    const auto unknown = mat::find_ionization_energy(110, 107);
    ASSERT_NE(unknown, nullptr);
    EXPECT_FALSE(unknown->energy_eV);
    EXPECT_FALSE(unknown->uncertainty_eV);
    EXPECT_EQ(unknown->method, mat::IonizationMethod::UNKNOWN);

    EXPECT_DOUBLE_EQ(*mat::PT_DATA.front().mass_uncertainty_u, 9e-11);
    EXPECT_DOUBLE_EQ(*mat::PT_DATA.front().abundance_uncertainty, 0.00007);
    EXPECT_FALSE(mat::PT_DATA.front().mass_extrapolated);
}
