#include <algorithm>
#include <cmath>
#include <snt/mat/exceptions.h>
#include <snt/mat/matter.h>
#include <snt/mat/settings.h>
#include <utility>

namespace snt::mat {

    namespace {

        void ensure_finite_non_negative(const puq::Quantity& quantity, const std::string& name) {
            const double value = quantity_estimate(quantity);
            if (!std::isfinite(value))
                throw mat::MatterException(
                    "Non-finite matter quantity",
                    "The " + name + " must be a finite number.",
                    "Supply a finite, non-negative " + name + ".",
                    __FILE__,
                    __LINE__
                );
            if (value < 0)
                throw mat::MatterException(
                    "Negative matter quantity",
                    "The " + name + " must be zero or positive.",
                    "Supply a non-negative " + name + ".",
                    __FILE__,
                    __LINE__
                );
        }

        bool approximately_equal(const puq::Quantity& left, const puq::Quantity& right) {
            const double a = quantity_estimate(left);
            const double b = quantity_estimate(right);
            const double scale = std::max(std::abs(a), std::abs(b));
            if (scale == 0.0)
                return true;
            // Exact equality is too unforgiving for values copied back from
            // MAT's rounded output. This is still tight enough to catch a
            // wrong unit or a genuinely inconsistent density.
            return std::abs(a - b) <= MAT_MATTER_CONSISTENCY_RELATIVE_TOLERANCE * scale;
        }

        void require_consistent(
            const puq::Quantity& supplied,
            const puq::Quantity& derived,
            const std::string& supplied_name,
            const std::string& derived_name
        ) {
            if (!approximately_equal(supplied, derived))
                throw mat::MatterException(
                    "Inconsistent matter quantities",
                    "The supplied " + supplied_name + " is inconsistent with the " + derived_name +
                        " derived from the other matter inputs.",
                    "Supply only independent matter quantities or make the supplied values consistent.",
                    __FILE__,
                    __LINE__
                );
        }

    } // namespace

    Matter::Matter(const MatterSpec& spec)
        : volume(spec.volume), mass(spec.mass), mass_density(spec.mass_density), number_density(spec.number_density),
          supplied_matter(spec) {}

    void Matter::renormalize_matter(const puq::Quantity& composite_mass, double reference_count) {
        volume = supplied_matter.volume;
        mass = supplied_matter.mass;
        mass_density = supplied_matter.mass_density;
        number_density = supplied_matter.number_density;
        total_number_density.reset();
        normalize_matter(composite_mass, reference_count);
    }

    void Matter::normalize_matter(const puq::Quantity& composite_mass, double reference_count) {
        if (!(std::isfinite(reference_count) && reference_count > 0))
            throw mat::MatterException(
                "Invalid reference count",
                "The matter reference count must be positive.",
                "Use a non-empty composition with a positive reference count.",
                __FILE__,
                __LINE__
            );

        if (volume) {
            volume = volume->convert(std::string(MAT_UNIT_VOLUME));
            ensure_finite_non_negative(*volume, "volume");
        }
        if (mass) {
            mass = mass->convert(std::string(MAT_UNIT_MATERIAL_MASS));
            ensure_finite_non_negative(*mass, "mass");
        }
        if (mass_density) {
            mass_density = mass_density->convert(std::string(MAT_UNIT_MASS_DENSITY));
            ensure_finite_non_negative(*mass_density, "mass density");
        }
        if (number_density) {
            number_density = number_density->convert(std::string(MAT_UNIT_NUMBER_DENSITY));
            ensure_finite_non_negative(*number_density, "number density");
        }

        const double component_mass = quantity_value(composite_mass, MAT_UNIT_ATOMIC_MASS);
        if ((mass_density || number_density) && !(std::isfinite(component_mass) && component_mass > 0))
            throw mat::MatterException(
                "Invalid composite mass",
                "A density cannot be converted without a positive composite mass.",
                "Construct a non-empty material before supplying a density.",
                __FILE__,
                __LINE__
            );

        if (mass && volume && !mass_density) {
            const double volume_value = quantity_estimate(*volume);
            const double mass_value = quantity_estimate(*mass);
            if (volume_value == 0) {
                if (mass_value != 0)
                    throw mat::MatterException(
                        "Zero volume with non-zero mass",
                        "A positive mass cannot occupy zero volume.",
                        "Supply a positive volume or zero mass.",
                        __FILE__,
                        __LINE__
                    );
            } else {
                mass_density = (*mass / *volume).convert(std::string(MAT_UNIT_MASS_DENSITY));
            }
        }

        if (!mass_density && number_density) {
            mass_density = (*number_density * composite_mass).convert(std::string(MAT_UNIT_MASS_DENSITY));
        }
        if (!number_density && mass_density) {
            number_density = (*mass_density / composite_mass).convert(std::string(MAT_UNIT_NUMBER_DENSITY));
        }
        if (mass_density && number_density)
            require_consistent(
                *number_density,
                (*mass_density / composite_mass).convert(std::string(MAT_UNIT_NUMBER_DENSITY)),
                "number density",
                "number density"
            );

        if (mass_density) {
            const double density = quantity_estimate(*mass_density);
            if (mass && volume) {
                if (quantity_estimate(*volume) == 0) {
                    if (quantity_estimate(*mass) != 0)
                        throw mat::MatterException(
                            "Zero volume with non-zero mass",
                            "A positive mass cannot occupy zero volume.",
                            "Supply a positive volume or zero mass.",
                            __FILE__,
                            __LINE__
                        );
                } else {
                    require_consistent(
                        *mass, (*mass_density * *volume).convert(std::string(MAT_UNIT_MATERIAL_MASS)), "mass", "mass"
                    );
                }
            } else if (volume && !mass) {
                mass = (*mass_density * *volume).convert(std::string(MAT_UNIT_MATERIAL_MASS));
            } else if (mass && !volume) {
                if (density > 0)
                    volume = (*mass / *mass_density).convert(std::string(MAT_UNIT_VOLUME));
                else if (quantity_estimate(*mass) != 0)
                    throw mat::MatterException(
                        "Zero density with non-zero mass",
                        "A positive mass cannot have zero density.",
                        "Supply a positive mass density or zero mass.",
                        __FILE__,
                        __LINE__
                    );
            }
        }

        if (volume)
            ensure_finite_non_negative(*volume, "volume");
        if (mass)
            ensure_finite_non_negative(*mass, "mass");
        if (mass_density)
            ensure_finite_non_negative(*mass_density, "mass density");
        if (number_density)
            ensure_finite_non_negative(*number_density, "number density");

        if (number_density) {
            total_number_density = (*number_density * reference_count).convert(std::string(MAT_UNIT_NUMBER_DENSITY));
            ensure_finite_non_negative(*total_number_density, "total number density");
        }
    }

    MatterData Matter::data_matter(const std::vector<MatterSpecies>& species) const {
        MatterData data;
        data.volume = volume;
        data.mass = mass;
        data.mass_density = mass_density;
        data.number_density = number_density;
        data.total_number_density = total_number_density;

        if (!total_number_density)
            return data;

        MatterRow sum;
        sum.expression = "sum";
        sum.number_density = puq::Quantity(0.0, std::string(MAT_UNIT_NUMBER_DENSITY));
        sum.mass_density = puq::Quantity(0.0, std::string(MAT_UNIT_MASS_DENSITY));
        if (volume) {
            sum.count = puq::Quantity(0.0);
            sum.mass = puq::Quantity(0.0, std::string(MAT_UNIT_MATERIAL_MASS));
        }

        for (const auto& component : species) {
            MatterRow row;
            row.expression = component.expression;
            row.number_density = component.number_fraction * *total_number_density;
            row.mass_density = *row.number_density * component.mass;
            if (volume) {
                row.count = *row.number_density * *volume;
                row.mass = *row.mass_density * *volume;
                sum.count = *sum.count + *row.count;
                sum.mass = *sum.mass + *row.mass;
            }
            sum.number_density = *sum.number_density + *row.number_density;
            sum.mass_density = *sum.mass_density + *row.mass_density;
            data.components.push_back(std::move(row));
        }
        data.sum = sum;

        if (!data.components.empty()) {
            MatterRow avg;
            avg.expression = "avg";
            avg.number_density = puq::Quantity(0.0, std::string(MAT_UNIT_NUMBER_DENSITY));
            avg.mass_density = puq::Quantity(0.0, std::string(MAT_UNIT_MASS_DENSITY));
            if (volume) {
                avg.count = puq::Quantity(0.0);
                avg.mass = puq::Quantity(0.0, std::string(MAT_UNIT_MATERIAL_MASS));
            }
            for (const auto& row : data.components) {
                avg.number_density = *avg.number_density + *row.number_density;
                avg.mass_density = *avg.mass_density + *row.mass_density;
                if (volume) {
                    avg.count = *avg.count + *row.count;
                    avg.mass = *avg.mass + *row.mass;
                }
            }
            const double count = static_cast<double>(data.components.size());
            avg.number_density = *avg.number_density / count;
            avg.mass_density = *avg.mass_density / count;
            if (volume) {
                avg.count = *avg.count / count;
                avg.mass = *avg.mass / count;
            }
            data.avg = std::move(avg);
        }
        return data;
    }

} // namespace snt::mat
