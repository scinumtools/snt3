#ifndef MAT_MATTER_H
#define MAT_MATTER_H

#include <optional>
#include <snt/mat/data.h>
#include <snt/puq/quantity.h>
#include <string>
#include <vector>

namespace snt::mat {

    /** Optional physical inputs for a matter calculation. */
    struct MatterSpec {
        std::optional<puq::Quantity> number_density; ///< Reference-unit number density
        std::optional<puq::Quantity> mass_density;   ///< Material mass density
        std::optional<puq::Quantity> volume;         ///< Volume
        std::optional<puq::Quantity> mass;           ///< Total material mass
    };

    /**
     * Matter is anything that has mass and occupies space.
     *
     * Optional fields distinguish omitted values from supplied zeros. `number_density`
     * is the density of reference units (atoms, formula units, or mixture reference
     * batches). `total_number_density` is the sum of species number densities.
     */
    class Matter {
      private:
        std::optional<puq::Quantity> volume;               ///< Volume
        std::optional<puq::Quantity> mass;                 ///< Total mass
        std::optional<puq::Quantity> mass_density;         ///< Mass density
        std::optional<puq::Quantity> number_density;       ///< Reference-unit number density
        std::optional<puq::Quantity> total_number_density; ///< Sum of species number densities

      public:
        /** Return independent snapshots of derived matter values. */
        std::optional<puq::Quantity> get_volume() const { return volume; }
        std::optional<puq::Quantity> get_mass() const { return mass; }
        std::optional<puq::Quantity> get_mass_density() const { return mass_density; }
        std::optional<puq::Quantity> get_number_density() const { return number_density; }
        std::optional<puq::Quantity> get_total_number_density() const { return total_number_density; }
        /** Return the original constraints, without derived values. */
        MatterSpec get_matter_spec() const { return supplied_matter; }

      protected:
        Matter() = default;
        /** Construct from optional matter inputs. */
        explicit Matter(const MatterSpec& spec);

        /**
         * Derive missing matter quantities from present ones.
         *
         * @param composite_mass Mass of one reference unit, formula unit, or mean species
         * @param reference_count Number of species associated with one reference unit
         */
        void normalize_matter(const puq::Quantity& composite_mass, double reference_count = 1.0);

        /** Return component and aggregate matter rows. */
        MatterData data_matter(const std::vector<MatterSpecies>& species) const;

        /** Replace original inputs internally; concrete types validate a copy before committing. */
        void replace_matter_inputs(const MatterSpec& spec) { supplied_matter = spec; }

        /** Recompute derived values after a composition change, retaining supplied inputs. */
        void renormalize_matter(const puq::Quantity& composite_mass, double reference_count);

      private:
        MatterSpec supplied_matter;
    };

} // namespace snt::mat

#endif // MAT_MATTER_H
