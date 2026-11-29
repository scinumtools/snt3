#ifndef MAT_MATERIAL_H
#define MAT_MATERIAL_H

#include <initializer_list>
#include <snt/mat/matter.h>
#include <snt/mat/set.h>
#include <snt/mat/solvers/material_solver.h>
#include <snt/mat/substance.h>
#include <string>

namespace snt::mat {

    /**
     * A material represented as a mixture of substances.
     *
     * Number modes treat amounts as species counts. Mass-fraction mode treats
     * amounts as mass weights and derives the mean species mass from
     * `sum(w_i) / sum(w_i / m_i)`.
     */
    class Material final : private Set<Substance, double>, private Matter {
      public:
        using Matter::get_mass;
        using Matter::get_mass_density;
        using Matter::get_matter_spec;
        using Matter::get_number_density;
        using Matter::get_total_number_density;
        using Matter::get_volume;
        using Set<Substance, double>::MemberMap;
        using Set<Substance, double>::components;
        using Set<Substance, double>::empty;
        using Set<Substance, double>::get_natural;
        using Set<Substance, double>::get_reference_count;
        using Set<Substance, double>::get_composite_mass;
        using Set<Substance, double>::normalization;
        using Set<Substance, double>::number_fraction;
        using Set<Substance, double>::mass_fraction;
        using Set<Substance, double>::reference_count_of;
        using Set<Substance, double>::uses_ion_mass_approximation;
        using Set<Substance, double>::uses_ion_mass_correction;
        using Set<Substance, double>::get_expression;

        /** Construct an empty material. */
        Material();

        /** Construct a material from a map of substances and amounts. */
        Material(
            const SubstanceMap& comp,
            Norm norm = Norm::NUMBER_FRACTION,
            bool natural = true,
            const MatterSpec& matter = {}
        );

        /**
         * Construct a material from braced substance amounts.
         *
         * This disambiguates single-entry construction such as
         * `Material({{"H2O", 1.0}})` from copy construction.
         */
        Material(
            std::initializer_list<SubstanceMap::value_type> comp,
            Norm norm = Norm::NUMBER_FRACTION,
            bool natural = true,
            const MatterSpec& matter = {}
        );

        /** Construct a material from a map with optional matter and natural selection. */
        Material(const SubstanceMap& comp, Norm norm, const MatterSpec& matter, bool natural = true);

        /** Construct a material from an expression such as `0.2 <H2O> 0.8 <NaCl>`. */
        Material(
            const std::string& expr,
            Norm norm = Norm::NUMBER_FRACTION,
            bool natural = true,
            const MatterSpec& matter = {}
        );

        /** Construct a material from an expression with matter and natural selection. */
        Material(const std::string& expr, Norm norm, const MatterSpec& matter, bool natural = true);

        /** Construct a material with Python-style natural-before-norm argument order. */
        Material(const std::string& expr, bool natural, Norm norm, const MatterSpec& matter = {});

        /** Add a substance and recompute composition and matter from the supplied inputs. */
        void add(const std::string& expr, double prop = 1.0);

        /** Return substance rows with normalized composition fractions. */
        std::vector<ComponentData> data_components() const { return Set<Substance, double>::data_components(); };
        /** Return mixture composition contributions and summaries. */
        CompositeData data_composite() const { return Set<Substance, double>::data_composite(); };
        /** Return species and aggregate matter values. */
        MatterData data_matter() const { return Matter::data_matter(Set<Substance, double>::matter_species()); };

        /** Return the number of protons in one reference mixture batch. */
        double protons() const;
        /** Return the abundance-weighted number of neutrons in one reference mixture batch. */
        double neutrons() const;
        /** Return the number of electrons in one reference mixture batch. */
        double electrons() const;

        /** Return a compact description of the mixture amounts. */
        std::string to_string() const;

        /** Return a material with all input amounts scaled by a factor. */
        Material operator*(double factor) const;
        /** Return a material with merged amounts from both materials. */
        Material operator+(const Material& other) const;

        /** Replace matter constraints, derive values, and commit only when consistent. */
        void set_matter(const MatterSpec& spec);

      private:
        void finalize();
        static std::string expression_from_map(const SubstanceMap& comp);
    };

} // namespace snt::mat

#endif // MAT_MATERIAL_H
