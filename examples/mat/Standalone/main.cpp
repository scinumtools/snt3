#include <iomanip>
#include <iostream>
#include <snt/mat/material.h>
#include <snt/mat/substance.h>

using namespace snt;

int main() {
    std::cout << std::setprecision(6);

    const mat::Substance water("H2O");
    const mat::CompositeData water_data = water.data_composite();
    std::cout << "Substance: " << water.formula() << '\n';
    std::cout << "Formula mass: " << water_data.sum.mass.to_string() << '\n';
    for (const auto& row : water_data.components) {
        std::cout << "  " << row.expression << " count=" << row.count << " number_fraction=" << row.number_fraction
                  << " mass_fraction=" << row.mass_fraction << '\n';
    }

    mat::MatterSpec brine_matter;
    brine_matter.mass_density = puq::Quantity(1.02, "g/cm3");
    brine_matter.volume = puq::Quantity(1.0, "L");
    const mat::Material brine({{"H2O", 0.965}, {"NaCl", 0.035}}, mat::Norm::MASS_FRACTION, true, brine_matter);

    const mat::CompositeData brine_data = brine.data_composite();
    const mat::MatterData brine_species = brine.data_matter();
    std::cout << "Material: " << brine.to_string() << '\n';
    std::cout << "Reference batch mass: " << brine_data.sum.mass.to_string() << '\n';
    std::cout << "Mean species mass: " << (brine_data.sum.mass / brine.get_reference_count()).to_string() << '\n';
    std::cout << "Total mass: " << brine_species.mass->to_string() << '\n';
    std::cout << "Mass density: "
              << brine_species.mass_density->convert(std::string(mat::MAT_UNIT_MASS_DENSITY)).to_string() << '\n';
    std::cout << "Total species number density: " << brine_species.total_number_density->to_string() << '\n';
    for (const auto& row : brine_species.components) {
        const puq::Quantity mass_density = row.mass_density->convert(std::string(mat::MAT_UNIT_MASS_DENSITY));
        std::cout << "  " << row.expression << " mass_density=" << mass_density.to_string()
                  << " number_density=" << row.number_density->to_string() << '\n';
    }
}
