#ifndef MAT_SET_H
#define MAT_SET_H

#include <cmath>
#include <limits>
#include <map>
#include <snt/mat/data.h>
#include <snt/mat/exceptions.h>
#include <snt/mat/part.h>
#include <snt/mat/settings.h>
#include <string>
#include <utility>
#include <vector>

namespace snt::mat {

    /**
     * A collection of physical members and their proportions.
     *
     * Number modes interpret proportions as counts. Mass-fraction mode interprets
     * them as mass weights. In both cases normalized number and mass fractions are
     * available and the reference-batch mass is computed dimensionally.
     *
     * @tparam MEMBER Type of set members
     * @tparam PROPORTION Proportion data type
     */
    template <typename MEMBER, typename PROPORTION> class Set {
      public:
        using PartMap = std::map<std::string, PROPORTION>; ///< Map of parts and their proportions
        using MemberMap = std::map<std::string, MEMBER>;   ///< Map of materialized members

      protected:
        MemberMap parts;               ///< Materialized members
        std::string expression;        ///< Source expression or generated formula
        bool natural = true;           ///< True when members use natural abundances
        Norm norm_type = Norm::NUMBER; ///< Interpretation of input proportions
        double proportion_norm = 0;    ///< Sum of input number weights or mass weights
        double number_norm = 0;        ///< Sum of number weights or inverse species masses
        double reference_count = 0;    ///< Number of species in one reference batch
        puq::Quantity composite_mass;  ///< Mass of one reference batch or mean species mass

        /** Construct an empty set. */
        Set() : composite_mass(0.0, std::string(MAT_UNIT_ATOMIC_MASS)) {};

        /**
         * Construct a set from a map of expressions and proportions.
         *
         * @param comp Map of component expressions and proportions
         * @param nat Use natural isotopic abundance for members
         * @param expr Source expression or generated formula
         * @param norm Interpretation of the supplied proportions
         */
        Set(const PartMap& comp, bool nat = true, const std::string& expr = "", Norm norm = Norm::NUMBER)
            : expression(expr), natural(nat), norm_type(norm) {
            for (const auto& [pexpr, pprop] : comp) {
                if (!std::isfinite(static_cast<double>(pprop)) || pprop < PROPORTION{})
                    throw mat::SyntaxException(
                        "Invalid component proportion",
                        "The component `" + pexpr + "` has a non-finite or negative proportion.",
                        "Use a finite, non-negative component proportion.",
                        __FILE__,
                        __LINE__
                    );
                parts.emplace(pexpr, MEMBER(pexpr, pprop, natural));
            }
            normalize_composition();
        };

      public:
        /** Return the source composition expression. */
        const std::string& get_expression() const { return expression; }
        /** Return the isotope-selection policy for unspecified isotopes. */
        bool get_natural() const { return natural; }
        /** Return the interpretation of component amounts. */
        Norm normalization() const { return norm_type; }
        /** Return the species count in one reference batch. */
        double get_reference_count() const { return reference_count; }
        /** Return an independent copy of the reference-batch mass. */
        puq::Quantity get_composite_mass() const { return composite_mass; }

        /** Return whether this set has no members. */
        bool empty() const { return parts.empty(); };

        /** Return the stored members in deterministic expression order. */
        const MemberMap& components() const { return parts; };

        /** Whether a nonzero component uses an approximate atomic ion mass. */
        bool uses_ion_mass_approximation() const {
            for (const auto& [expr, member] : parts) {
                if (member.get_proportion() != 0 && member.uses_ion_mass_approximation())
                    return true;
            }
            return false;
        }

        /** Whether a nonzero component uses NIST reference ionization corrections. */
        bool uses_ion_mass_correction() const {
            for (const auto& [expr, member] : parts) {
                if (member.get_proportion() != 0 && member.uses_ion_mass_correction())
                    return true;
            }
            return false;
        }

      protected:
        /** Add or merge a component and recompute normalization. */
        void add(const std::string& expr, PROPORTION prop = PROPORTION{1}) {
            if (!std::isfinite(static_cast<double>(prop)) || prop < PROPORTION{})
                throw mat::SyntaxException(
                    "Invalid component proportion",
                    "The component `" + expr + "` has a non-finite or negative proportion.",
                    "Use a finite, non-negative component proportion.",
                    __FILE__,
                    __LINE__
                );
            auto it = parts.find(expr);
            if (it == parts.end()) {
                parts.emplace(expr, MEMBER(expr, prop, natural));
            } else {
                if (prop > std::numeric_limits<PROPORTION>::max() - it->second.get_proportion())
                    throw mat::SyntaxException(
                        "Component proportion overflow",
                        "The combined component proportion exceeds the supported numeric range.",
                        "Use smaller component proportions.",
                        __FILE__,
                        __LINE__
                    );
                const PROPORTION total = it->second.get_proportion() + prop;
                it->second = MEMBER(expr, total, natural);
            }
            normalize_composition();
        };

      public:
        /** Number contribution of a member to one reference batch. */
        double reference_count_of(const MEMBER& member) const {
            if (norm_type == Norm::MASS_FRACTION) {
                const double mass = quantity_value(member.get_component_mass(), MAT_UNIT_ATOMIC_MASS);
                return (static_cast<double>(member.get_proportion()) / mass) / number_norm;
            }
            return static_cast<double>(member.get_proportion());
        };

        /** Normalized number fraction of a member. */
        double number_fraction(const MEMBER& member) const {
            if (norm_type == Norm::MASS_FRACTION)
                return reference_count_of(member);
            return static_cast<double>(member.get_proportion()) / number_norm;
        };

        /** Normalized mass fraction of a member. */
        double mass_fraction(const MEMBER& member) const {
            if (norm_type == Norm::MASS_FRACTION)
                return static_cast<double>(member.get_proportion()) / proportion_norm;
            const double mass = quantity_value(member.get_component_mass(), MAT_UNIT_ATOMIC_MASS);
            const double total_mass = quantity_value(composite_mass, MAT_UNIT_ATOMIC_MASS);
            return static_cast<double>(member.get_proportion()) * mass / total_mass;
        };

        /** Return component rows with normalized fractions. */
        std::vector<ComponentData> data_components() const {
            std::vector<ComponentData> rows;
            rows.reserve(parts.size());
            for (const auto& [expr, member] : parts) {
                ComponentData row;
                row.expression = expr;
                row.proportion = static_cast<double>(member.get_proportion());
                row.count = reference_count_of(member);
                row.mass = member.get_component_mass();
                row.protons = member.protons();
                row.neutrons = member.neutrons();
                row.electrons = member.electrons();
                row.number_fraction = number_fraction(member);
                row.mass_fraction = mass_fraction(member);
                row.ion_mass_approximation = member.uses_ion_mass_approximation();
                row.ion_mass_correction = member.uses_ion_mass_correction();
                rows.push_back(std::move(row));
            }
            return rows;
        };

        /** Return component contributions plus aggregate and descriptive average rows. */
        CompositeData data_composite() const {
            CompositeData data;
            if (parts.empty())
                return data;

            puq::Quantity sum_mass(0.0, std::string(MAT_UNIT_ATOMIC_MASS));
            CompositeRow sum;
            sum.expression = "sum";
            for (const auto& [expr, member] : parts) {
                const double count = reference_count_of(member);
                CompositeRow row;
                row.expression = expr;
                row.count = count;
                row.mass = count * member.get_component_mass();
                row.protons = count * member.protons();
                row.neutrons = count * member.neutrons();
                row.electrons = count * member.electrons();
                row.number_fraction = number_fraction(member);
                row.mass_fraction = mass_fraction(member);
                row.ion_mass_approximation = count != 0 && member.uses_ion_mass_approximation();
                row.ion_mass_correction = count != 0 && member.uses_ion_mass_correction();
                sum.ion_mass_approximation = sum.ion_mass_approximation || row.ion_mass_approximation;
                sum.ion_mass_correction = sum.ion_mass_correction || row.ion_mass_correction;
                sum_mass += row.mass;
                sum.count += row.count;
                sum.protons += row.protons;
                sum.neutrons += row.neutrons;
                sum.electrons += row.electrons;
                data.components.push_back(row);
            }
            sum.mass = sum_mass;
            sum.number_fraction = 1.0;
            sum.mass_fraction = 1.0;
            data.sum = sum;

            CompositeRow avg;
            avg.expression = "avg";
            avg.ion_mass_approximation = sum.ion_mass_approximation;
            avg.ion_mass_correction = sum.ion_mass_correction;
            const double n = static_cast<double>(data.components.size());
            puq::Quantity avg_mass(0.0, std::string(MAT_UNIT_ATOMIC_MASS));
            for (auto& row : data.components) {
                avg_mass += row.mass;
                avg.count += row.count;
                avg.protons += row.protons;
                avg.neutrons += row.neutrons;
                avg.electrons += row.electrons;
                avg.number_fraction += row.number_fraction;
                avg.mass_fraction += row.mass_fraction;
            }
            avg.mass = avg_mass / n;
            avg.count /= n;
            avg.protons /= n;
            avg.neutrons /= n;
            avg.electrons /= n;
            avg.number_fraction /= n;
            avg.mass_fraction /= n;
            data.avg = std::move(avg);
            return data;
        };

        /** Return species fractions and masses used for matter calculations. */
        std::vector<MatterSpecies> matter_species() const {
            std::vector<MatterSpecies> species;
            species.reserve(parts.size());
            for (const auto& [expr, member] : parts) {
                const double fraction = number_fraction(member);
                if (fraction == 0)
                    continue;
                species.push_back({expr, fraction, member.get_component_mass()});
            }
            return species;
        };

      protected:
        /** Recompute the reference mass, input normalization, and species normalization. */
        void normalize_composition() {
            proportion_norm = 0.0;
            number_norm = 0.0;
            reference_count = 0.0;
            composite_mass = puq::Quantity(0.0, std::string(MAT_UNIT_ATOMIC_MASS));
            if (parts.empty())
                return;

            if (norm_type == Norm::MASS_FRACTION) {
                for (const auto& [expr, member] : parts) {
                    const double weight = static_cast<double>(member.get_proportion());
                    const double mass = quantity_value(member.get_component_mass(), MAT_UNIT_ATOMIC_MASS);
                    if (!std::isfinite(mass) || mass <= 0)
                        throw mat::MatterException(
                            "Invalid component mass",
                            "The component `" + expr + "` has a non-positive mass.",
                            "Use a component with a positive physical mass.",
                            __FILE__,
                            __LINE__
                        );
                    proportion_norm += weight;
                    number_norm += weight / mass;
                }
                if (!std::isfinite(proportion_norm) || !std::isfinite(number_norm) || !(proportion_norm > 0) ||
                    !(number_norm > 0))
                    throw mat::SyntaxException(
                        "Invalid material composition",
                        "The mass-weight and inverse-mass sums must be finite and positive.",
                        "Provide finite positive weights within the supported numeric range.",
                        __FILE__,
                        __LINE__
                    );
                composite_mass = puq::Quantity(proportion_norm / number_norm, std::string(MAT_UNIT_ATOMIC_MASS));
                reference_count = 1.0;
            } else {
                double total_mass = 0.0;
                for (const auto& [expr, member] : parts) {
                    const double count = static_cast<double>(member.get_proportion());
                    const double mass = quantity_value(member.get_component_mass(), MAT_UNIT_ATOMIC_MASS);
                    if (!std::isfinite(mass) || mass <= 0)
                        throw mat::MatterException(
                            "Invalid component mass",
                            "The component `" + expr + "` has a non-positive mass.",
                            "Use a component with a positive physical mass.",
                            __FILE__,
                            __LINE__
                        );
                    proportion_norm += count;
                    total_mass += count * mass;
                }
                if (!std::isfinite(proportion_norm) || !std::isfinite(total_mass) || !(proportion_norm > 0) ||
                    !(total_mass > 0))
                    throw mat::SyntaxException(
                        "Invalid composition",
                        "The component proportion and mass sums must be finite and positive.",
                        "Provide finite positive proportions within the supported numeric range.",
                        __FILE__,
                        __LINE__
                    );
                number_norm = proportion_norm;
                reference_count = proportion_norm;
                composite_mass = puq::Quantity(total_mass, std::string(MAT_UNIT_ATOMIC_MASS));
            }
        };
    };

} // namespace snt::mat

#endif // MAT_SET_H
