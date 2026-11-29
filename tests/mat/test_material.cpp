#include "pch_tests.h"

#include <limits>
#include <snt/mat/exceptions.h>
#include <snt/mat/material.h>
#include <snt/mat/settings.h>
#include <type_traits>
#include <utility>

using namespace snt;

// External callers cannot assign an implementation base and leave another
// base's derived state stale. Quantity accessors must not expose mutable PUQ pointers.
static_assert(!std::is_convertible_v<mat::Material*, mat::Set<mat::Substance, double>*>);
static_assert(!std::is_convertible_v<mat::Substance*, mat::Set<mat::Element, int>*>);
static_assert(!std::is_convertible_v<mat::Element*, mat::Part<int>*>);
static_assert(!std::is_convertible_v<mat::Substance*, mat::Part<double>*>);
static_assert(!std::is_convertible_v<mat::Material*, mat::Matter*>);
static_assert(!std::is_convertible_v<mat::Substance*, mat::Matter*>);
static_assert(!std::is_convertible_v<mat::Element*, mat::Matter*>);
static_assert(!std::is_reference_v<decltype(std::declval<const mat::Element&>().get_component_mass())>);
static_assert(!std::is_reference_v<decltype(std::declval<const mat::Material&>().get_composite_mass())>);
static_assert(!std::is_reference_v<decltype(std::declval<const mat::Material&>().get_mass_density())>);
static_assert(
    std::is_const_v<std::remove_reference_t<decltype((std::declval<mat::Material&>().components().begin()->second))>>
);

template <typename T, typename = void> struct HasPublicMassSetter : std::false_type {};
template <typename T>
struct HasPublicMassSetter<T, std::void_t<decltype(std::declval<T&>().set_component_mass(puq::Quantity(1, "u")))>>
    : std::true_type {};
static_assert(!HasPublicMassSetter<mat::Element>::value);
static_assert(!HasPublicMassSetter<mat::Substance>::value);

template <typename T, typename = void> struct HasPublicParts : std::false_type {};
template <typename T> struct HasPublicParts<T, std::void_t<decltype(std::declval<T&>().parts)>> : std::true_type {};
static_assert(!HasPublicParts<mat::Material>::value);
static_assert(!HasPublicParts<mat::Substance>::value);

namespace {

    const mat::ComponentData& component(const std::vector<mat::ComponentData>& rows, const std::string& expr) {
        for (const auto& row : rows) {
            if (row.expression == expr)
                return row;
        }
        throw std::runtime_error("component not found: " + expr);
    }

    const mat::MatterRow& matter_row(const mat::MatterData& data, const std::string& expr) {
        for (const auto& row : data.components) {
            if (row.expression == expr)
                return row;
        }
        throw std::runtime_error("matter row not found: " + expr);
    }

} // namespace

TEST(Material, EmptyAndMapConstruction) {

    mat::Material empty;
    EXPECT_TRUE(empty.empty());
    EXPECT_TRUE(empty.data_components().empty());
    EXPECT_TRUE(empty.data_composite().components.empty());
    EXPECT_EQ(empty.to_string(), "Material()");

    mat::Material water({{"H2O", 1.0}});
    const auto rows = water.data_components();
    ASSERT_EQ(rows.size(), 1);
    EXPECT_EQ(rows.front().expression, "H2O");
    EXPECT_NEAR(rows.front().proportion, 1.0, 1e-15);
    EXPECT_NEAR(rows.front().number_fraction, 1.0, 1e-15);
    EXPECT_NEAR(rows.front().mass_fraction, 1.0, 1e-15);
    EXPECT_NEAR(mat::quantity_value(rows.front().mass, "u"), 18.015286, 1e-6);
}

TEST(Material, ExpressionAndDefaultNormalization) {

    mat::Material material("0.2 <H2O> 0.8 <NaCl>");
    const auto rows = material.data_components();
    ASSERT_EQ(rows.size(), 2);
    EXPECT_NEAR(component(rows, "H2O").proportion, 0.2, 1e-15);
    EXPECT_NEAR(component(rows, "NaCl").proportion, 0.8, 1e-15);
    EXPECT_NEAR(component(rows, "H2O").number_fraction, 0.2, 1e-15);
    EXPECT_NEAR(component(rows, "NaCl").number_fraction, 0.8, 1e-15);
    EXPECT_NEAR(component(rows, "H2O").mass_fraction + component(rows, "NaCl").mass_fraction, 1.0, 1e-14);

    const auto composite = material.data_composite();
    EXPECT_NEAR(composite.sum.number_fraction, 1.0, 1e-15);
    EXPECT_NEAR(composite.sum.mass_fraction, 1.0, 1e-15);
    EXPECT_NEAR(material.protons(), composite.sum.protons, 1e-12);
    EXPECT_NEAR(material.neutrons(), composite.sum.neutrons, 1e-12);
    EXPECT_NEAR(material.electrons(), composite.sum.electrons, 1e-12);
}

TEST(Material, NumberNormalization) {

    mat::Material material("2 <H2O> 3 <NaCl>", mat::Norm::NUMBER);
    const auto rows = material.data_components();
    EXPECT_NEAR(component(rows, "H2O").number_fraction, 0.4, 1e-15);
    EXPECT_NEAR(component(rows, "NaCl").number_fraction, 0.6, 1e-15);
    EXPECT_NEAR(material.get_reference_count(), 5.0, 1e-15);
    EXPECT_NEAR(mat::quantity_value(material.get_composite_mass(), "u"), 2.0 * 18.015286 + 3.0 * 58.442707, 1e-4);
}

TEST(Material, MassFractionNormalization) {

    mat::Material material("0.2 <H2O> 0.3 <NaCl>", mat::Norm::MASS_FRACTION);
    const auto rows = material.data_components();
    EXPECT_NEAR(component(rows, "H2O").mass_fraction, 0.4, 1e-15);
    EXPECT_NEAR(component(rows, "NaCl").mass_fraction, 0.6, 1e-15);
    EXPECT_NEAR(component(rows, "H2O").number_fraction, 0.68381526, 1e-6);
    EXPECT_NEAR(component(rows, "NaCl").number_fraction, 0.31618474, 1e-6);
    EXPECT_NEAR(material.get_reference_count(), 1.0, 1e-15);

    const double water_mass = mat::quantity_value(component(rows, "H2O").mass, "u");
    const double salt_mass = mat::quantity_value(component(rows, "NaCl").mass, "u");
    const double expected_mean = 1.0 / (0.4 / water_mass + 0.6 / salt_mass);
    EXPECT_NEAR(mat::quantity_value(material.get_composite_mass(), "u"), expected_mean, 1e-9);
}

TEST(Material, MassFractionDensityRegression) {

    mat::MatterSpec matter;
    matter.mass_density = puq::Quantity(0.3, "g/cm3");
    matter.volume = puq::Quantity(1, "L");
    mat::Material material("0.2 <H2O> 0.3 <NaCl>", mat::Norm::MASS_FRACTION, matter);

    const double rho = mat::quantity_value(*material.get_mass_density(), "g/cm3");
    EXPECT_NEAR(rho, 0.3, 1e-15);
    ASSERT_TRUE(material.get_number_density().has_value());
    ASSERT_TRUE(material.get_total_number_density().has_value());
    EXPECT_NEAR(
        mat::quantity_value(*material.get_number_density(), "cm-3"),
        mat::quantity_value(*material.get_total_number_density(), "cm-3"),
        1e-6
    );
    ASSERT_TRUE(material.get_mass().has_value());
    EXPECT_NEAR(mat::quantity_value(*material.get_mass(), "g"), 300.0, 1e-9);

    const auto data = material.data_matter();
    ASSERT_EQ(data.components.size(), 2);
    double sum_number_density = 0;
    double sum_mass_density = 0;
    for (const auto& row : data.components) {
        ASSERT_TRUE(row.number_density.has_value());
        ASSERT_TRUE(row.mass_density.has_value());
        sum_number_density += mat::quantity_value(*row.number_density, "cm-3");
        sum_mass_density += mat::quantity_value(*row.mass_density, "g/cm3");
    }
    EXPECT_NEAR(sum_number_density, mat::quantity_value(*material.get_total_number_density(), "cm-3"), 1e-6);
    EXPECT_NEAR(sum_mass_density, rho, 1e-14);
    EXPECT_NEAR(mat::quantity_value(*matter_row(data, "H2O").mass_density, "g/cm3") / rho, 0.4, 1e-14);
    EXPECT_NEAR(mat::quantity_value(*matter_row(data, "NaCl").mass_density, "g/cm3") / rho, 0.6, 1e-14);
    EXPECT_NEAR(mat::quantity_value(*data.sum.mass, "g"), 300.0, 1e-9);
}

TEST(Material, NumberModeMatter) {

    mat::MatterSpec matter;
    matter.mass_density = puq::Quantity(0.3, "g/cm3");
    mat::Material material("0.2 <H2O> 0.3 <NaCl>", mat::Norm::NUMBER, matter);

    ASSERT_TRUE(material.get_number_density().has_value());
    ASSERT_TRUE(material.get_total_number_density().has_value());
    EXPECT_NEAR(mat::quantity_value(*material.get_number_density(), "cm-3"), 8.548e21, 1e18);
    EXPECT_NEAR(mat::quantity_value(*material.get_total_number_density(), "cm-3"), 4.274e21, 1e18);

    const auto data = material.data_matter();
    double sum_mass_density = 0;
    double sum_number_density = 0;
    for (const auto& row : data.components) {
        sum_mass_density += mat::quantity_value(*row.mass_density, "g/cm3");
        sum_number_density += mat::quantity_value(*row.number_density, "cm-3");
    }
    EXPECT_NEAR(sum_mass_density, 0.3, 1e-14);
    EXPECT_NEAR(sum_number_density, mat::quantity_value(*material.get_total_number_density(), "cm-3"), 1e-6);
}

TEST(Material, NaturalAndDefaultSubstances) {

    mat::Material natural({{"H2O", 1.0}}, mat::Norm::NUMBER_FRACTION, true);
    mat::Material default_isotopes({{"H2O", 1.0}}, mat::Norm::NUMBER_FRACTION, false);
    EXPECT_NEAR(mat::quantity_value(natural.data_components().front().mass, "u"), 18.015286, 1e-6);
    EXPECT_NEAR(mat::quantity_value(default_isotopes.data_components().front().mass, "u"), 18.010565, 1e-6);
}

TEST(Material, MatterPresenceAndValidation) {

    mat::MatterSpec volume_only;
    volume_only.volume = puq::Quantity(2, "L");
    mat::Material material({{"H2O", 1.0}}, mat::Norm::NUMBER_FRACTION, true, volume_only);
    EXPECT_TRUE(material.get_volume().has_value());
    EXPECT_FALSE(material.get_mass().has_value());
    EXPECT_FALSE(material.get_mass_density().has_value());

    mat::MatterSpec inconsistent;
    inconsistent.mass_density = puq::Quantity(1, "g/cm3");
    inconsistent.number_density = puq::Quantity(1, "cm-3");
    EXPECT_THROW(mat::Material({{"H2O", 1.0}}, mat::Norm::NUMBER_FRACTION, true, inconsistent), mat::MatterException);

    mat::MatterSpec density_for_empty;
    density_for_empty.mass_density = puq::Quantity(1, "g/cm3");
    const mat::SubstanceMap no_substances;
    EXPECT_THROW(
        mat::Material(no_substances, mat::Norm::NUMBER_FRACTION, true, density_for_empty), mat::MatterException
    );
}

TEST(Material, Arithmetic) {

    mat::Material material("0.2 <H2O> 0.8 <NaCl>");
    mat::Material scaled = material * 2.0;
    EXPECT_NEAR(component(scaled.data_components(), "H2O").proportion, 0.4, 1e-15);
    EXPECT_NEAR(component(scaled.data_components(), "NaCl").proportion, 1.6, 1e-15);

    mat::Material combined = mat::Material("0.2 <H2O>") + mat::Material("0.3 <H2O> 0.5 <NaCl>");
    EXPECT_NEAR(component(combined.data_components(), "H2O").proportion, 0.5, 1e-15);
    EXPECT_NEAR(component(combined.data_components(), "NaCl").proportion, 0.5, 1e-15);
}

TEST(Material, InvalidValues) {

    EXPECT_THROW(mat::Material("0.2 <H2O"), mat::SyntaxException);
    EXPECT_THROW(mat::Material({{"H2O", -1.0}}, mat::Norm::NUMBER_FRACTION), mat::SyntaxException);
    EXPECT_THROW(mat::Material({{"H2O", 0.0}}, mat::Norm::NUMBER_FRACTION), mat::SyntaxException);
}

TEST(Material, AddPreservesSuppliedMatterAndConservation) {
    for (auto norm : {mat::Norm::NUMBER, mat::Norm::NUMBER_FRACTION, mat::Norm::MASS_FRACTION}) {
        mat::MatterSpec spec;
        spec.mass_density = puq::Quantity(1, "g/cm3");
        spec.volume = puq::Quantity(1, "L");
        mat::Material mixture({{"H2O", 1.0}}, norm, true, spec);
        mixture.add("NaCl", 1.0);
        mat::Material expected({{"H2O", 1.0}, {"NaCl", 1.0}}, norm, true, spec);
        EXPECT_EQ(mixture.get_expression(), expected.get_expression());
        EXPECT_NEAR(
            mat::quantity_value(*mixture.get_number_density(), "cm-3") /
                mat::quantity_value(*expected.get_number_density(), "cm-3"),
            1.0,
            1e-14
        );
        auto data = mixture.data_matter();
        EXPECT_NEAR(mat::quantity_value(*data.sum.mass_density, "g/cm3"), 1.0, 1e-14);
        EXPECT_NEAR(mat::quantity_value(*data.sum.mass, "g"), 1000.0, 1e-10);
        EXPECT_NEAR(
            mat::quantity_value(*data.sum.number_density, "cm-3") /
                mat::quantity_value(*mixture.get_total_number_density(), "cm-3"),
            1.0,
            1e-14
        );
    }

    mat::MatterSpec spec;
    spec.number_density = puq::Quantity(1e20, "cm-3");
    mat::Material mixture("<H2O>", mat::Norm::NUMBER, true, spec);
    mixture.add("NaCl");
    EXPECT_NEAR(mat::quantity_value(*mixture.get_number_density(), "cm-3") / 1e20, 1.0, 1e-14);
    EXPECT_NEAR(
        mat::quantity_value(*mixture.data_matter().sum.mass_density, "g/cm3") /
            mat::quantity_value(*mixture.get_mass_density(), "g/cm3"),
        1.0,
        1e-14
    );
}

TEST(Material, FailedAddLeavesOriginalIntact) {
    mat::MatterSpec spec;
    spec.mass_density = puq::Quantity(1, "g/cm3");
    mat::Material mixture("<H2O>", mat::Norm::NUMBER, true, spec);
    // Both densities are now supplied constraints; changing the composition violates them.
    spec.number_density = mixture.get_number_density();
    mat::Material constrained("<H2O>", mat::Norm::NUMBER, true, spec);
    EXPECT_THROW(constrained.add("NaCl"), mat::MatterException);
    EXPECT_EQ(constrained.get_expression(), "<H2O>");
    EXPECT_EQ(constrained.components().size(), 1);
    EXPECT_THROW(constrained.add("H2O", std::numeric_limits<double>::infinity()), mat::SyntaxException);
    EXPECT_EQ(constrained.components().size(), 1);
}

TEST(Material, RejectsNonFiniteComposition) {
    for (auto norm : {mat::Norm::NUMBER, mat::Norm::NUMBER_FRACTION, mat::Norm::MASS_FRACTION}) {
        EXPECT_THROW(mat::Material({{"H2O", std::numeric_limits<double>::infinity()}}, norm), mat::SyntaxException);
        EXPECT_THROW(
            mat::Material({{"H2O", 1.0}, {"NaCl", std::numeric_limits<double>::quiet_NaN()}}, norm),
            mat::SyntaxException
        );
        EXPECT_THROW(mat::Material("1e308 <H2O> 1e308 <NaCl>", norm), mat::SyntaxException);
        EXPECT_THROW(mat::Material("1e308 * 1e308 * <H2O>", norm), mat::SyntaxException);
    }
}

TEST(Material, ScalarMatterAndIonApproximation) {
    mat::MatterSpec spec;
    spec.mass_density = puq::Quantity("[1,-1]*g/cm3");
    EXPECT_THROW(mat::Material("<H2O>", mat::Norm::NUMBER, true, spec), mat::MatterException);
    const mat::Material ions("<H{1+1}> <H{1-1}>");
    EXPECT_TRUE(ions.uses_ion_mass_approximation());
    EXPECT_TRUE(ions.uses_ion_mass_correction());
    EXPECT_FALSE(component(ions.data_components(), "H{1+1}").ion_mass_approximation);
    EXPECT_TRUE(component(ions.data_components(), "H{1+1}").ion_mass_correction);
    EXPECT_TRUE(component(ions.data_components(), "H{1-1}").ion_mass_approximation);
    EXPECT_TRUE(ions.data_composite().sum.ion_mass_approximation);
    EXPECT_TRUE(ions.data_composite().sum.ion_mass_correction);
    EXPECT_TRUE(ions.data_composite().avg.ion_mass_approximation);
    EXPECT_FALSE(mat::Material("<H2O>").data_composite().sum.ion_mass_approximation);
    EXPECT_FALSE(mat::Material("<[p][e]>").uses_ion_mass_approximation());
    // A zero-weight ion does not affect the reference mass or its accuracy label.
    EXPECT_FALSE(mat::Material({{"H2O", 1.0}, {"H{1+1}", 0.0}}).uses_ion_mass_approximation());
}

TEST(Material, CorrectedIonMassPropagatesToCompositionAndDensity) {
    const double ion_mass =
        4.00260325413 - 2 * mat::MAT_ELECTRON_MASS_U + 79.0051545392 / mat::MAT_ATOMIC_MASS_ENERGY_EV;
    mat::MatterSpec spec;
    spec.number_density = puq::Quantity(1e20, "cm-3");
    spec.volume = puq::Quantity(1, "cm3");
    const double expected_density = mat::quantity_value(puq::Quantity(1e20 * ion_mass, "u/cm3"), "g/cm3");
    mat::Substance substance("He{4+2}", 1, true, spec);
    EXPECT_TRUE(substance.data_composite().sum.ion_mass_correction);
    EXPECT_NEAR(mat::quantity_value(substance.get_component_mass(), "u"), ion_mass, 1e-15);
    EXPECT_NEAR(mat::quantity_value(*substance.get_mass_density(), "g/cm3") / expected_density, 1, 1e-14);
    for (auto norm : {mat::Norm::NUMBER, mat::Norm::NUMBER_FRACTION, mat::Norm::MASS_FRACTION}) {
        const mat::Material material("<He{4+2}>", norm, true, spec);
        EXPECT_NEAR(mat::quantity_value(material.get_composite_mass(), "u"), ion_mass, 1e-15);
        EXPECT_TRUE(material.data_composite().sum.ion_mass_correction);
        EXPECT_FALSE(material.data_composite().sum.ion_mass_approximation);
        const auto data = material.data_matter();
        EXPECT_NEAR(mat::quantity_value(*data.mass_density, "g/cm3") / expected_density, 1, 1e-14);
        EXPECT_NEAR(mat::quantity_value(*data.sum.mass_density, "g/cm3") / expected_density, 1, 1e-14);
        EXPECT_NEAR(mat::quantity_value(*data.sum.mass, "g") / expected_density, 1, 1e-14);
    }
}

namespace {
    template <typename T> void check_matter_replacement(T& object) {
        const auto description = object.to_string();
        mat::MatterSpec spec;
        spec.mass_density = puq::Quantity(1, "g/cm3");
        spec.volume = puq::Quantity(1, "L");
        object.set_matter(spec);
        EXPECT_EQ(object.to_string(), description);
        EXPECT_NEAR(mat::quantity_value(*object.get_mass(), "g"), 1000, 1e-10);
        EXPECT_NEAR(mat::quantity_value(*object.data_matter().sum.mass, "g"), 1000, 1e-10);

        // Exercise deep mutation through PUQ's public owning pointers, not just
        // assigning the returned optional or a new Quantity object.
        auto density = object.get_mass_density();
        density->measurement.result.estimate = std::make_unique<val::ArrayValueFloat64>(-9.0);
        EXPECT_DOUBLE_EQ(mat::quantity_value(*object.get_mass_density(), "g/cm3"), 1);
        auto inputs = object.get_matter_spec();
        inputs.mass_density->measurement.result.estimate = std::make_unique<val::ArrayValueFloat64>(-9.0);
        EXPECT_DOUBLE_EQ(mat::quantity_value(*object.get_matter_spec().mass_density, "g/cm3"), 1);

        mat::MatterSpec inconsistent;
        inconsistent.volume = puq::Quantity(1, "cm3");
        inconsistent.mass = puq::Quantity(2, "g");
        inconsistent.mass_density = puq::Quantity(1, "g/cm3");
        EXPECT_THROW(object.set_matter(inconsistent), mat::MatterException);
        EXPECT_NEAR(mat::quantity_value(*object.get_mass(), "g"), 1000, 1e-10);
        EXPECT_EQ(object.to_string(), description);
        object.set_matter({});
        EXPECT_FALSE(object.get_mass());
        EXPECT_FALSE(object.get_volume());
        EXPECT_FALSE(object.get_number_density());
        EXPECT_FALSE(object.get_total_number_density());
    }
} // namespace

TEST(Material, EncapsulatedMatterUpdatesAndSnapshots) {
    mat::Element atom("He{4+2}");
    const double corrected_mass = mat::quantity_value(atom.get_component_mass(), "u");
    check_matter_replacement(atom);
    EXPECT_DOUBLE_EQ(mat::quantity_value(atom.get_component_mass(), "u"), corrected_mass);
    auto atom_mass = atom.get_component_mass();
    atom_mass.measurement.result.estimate = std::make_unique<val::ArrayValueFloat64>(0.0);
    EXPECT_DOUBLE_EQ(mat::quantity_value(atom.get_component_mass(), "u"), corrected_mass);

    mat::Substance substance("He{4+2}");
    check_matter_replacement(substance);
    mat::Material material("<He{4+2}>");
    check_matter_replacement(material);
    auto batch_mass = material.get_composite_mass();
    batch_mass.measurement.result.estimate = std::make_unique<val::ArrayValueFloat64>(0.0);
    EXPECT_DOUBLE_EQ(mat::quantity_value(material.get_composite_mass(), "u"), corrected_mass);
    auto member = material.components().begin()->second;
    member.add("H");
    EXPECT_DOUBLE_EQ(mat::quantity_value(material.get_composite_mass(), "u"), corrected_mass);
}

TEST(Material, PartAmountsCannotBecomeInvalidThroughArithmetic) {
    EXPECT_THROW(mat::Substance("H2O") * -1, mat::SyntaxException);
    EXPECT_THROW(mat::Substance("H2O") * std::numeric_limits<double>::infinity(), mat::SyntaxException);
    EXPECT_THROW((void)mat::Substance(std::numeric_limits<double>::quiet_NaN()), mat::SyntaxException);
}
