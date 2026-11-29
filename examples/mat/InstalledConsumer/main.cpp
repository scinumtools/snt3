#include <cmath>
#include <iostream>
#include <snt/mat/material.h>
#include <snt/mat/substance.h>

int main() {
    using namespace snt;

    const mat::Substance water("H2O");
    const mat::CompositeData water_data = water.data_composite();
    const double formula_mass = mat::quantity_value(water_data.sum.mass, "u");

    mat::MatterSpec matter;
    matter.mass_density = puq::Quantity(1.0, "g/cm3");
    matter.volume = puq::Quantity(1.0, "L");
    const mat::Material material({{"H2O", 1.0}}, mat::Norm::NUMBER_FRACTION, true, matter);
    const mat::MatterData material_data = material.data_matter();

    if (std::abs(formula_mass - 18.015286) > 1e-6 || !material_data.mass.has_value())
        return 1;

    std::cout << "H2O formula mass = " << water_data.sum.mass.to_string() << '\n';
    std::cout << "1 L material mass = " << material_data.mass->to_string() << '\n';
}
