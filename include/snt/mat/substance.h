#ifndef MAT_SUBSTANCE_H
#define MAT_SUBSTANCE_H

#include <initializer_list>
#include <snt/mat/element.h>
#include <snt/mat/matter.h>
#include <snt/mat/part.h>
#include <snt/mat/set.h>
#include <snt/mat/solvers/substance_solver.h>

namespace snt::mat {

    /**
     * A form of matter with uniform and definite composition and distinct physical and chemical properties.
     */
    class Substance final : private Set<Element, int>, private Part<double>, private Matter {
      public:
        using Matter::get_mass;
        using Matter::get_mass_density;
        using Matter::get_matter_spec;
        using Matter::get_number_density;
        using Matter::get_total_number_density;
        using Matter::get_volume;
        using Part<double>::get_proportion;
        using Part<double>::get_expression;
        using Part<double>::has_component_mass;
        using Part<double>::get_component_mass;
        using Set<Element, int>::MemberMap;
        using Set<Element, int>::components;
        using Set<Element, int>::empty;
        using Set<Element, int>::get_natural;
        using Set<Element, int>::get_reference_count;
        using Set<Element, int>::get_composite_mass;
        using Set<Element, int>::normalization;
        using Set<Element, int>::number_fraction;
        using Set<Element, int>::mass_fraction;
        using Set<Element, int>::reference_count_of;
        using Set<Element, int>::uses_ion_mass_approximation;
        using Set<Element, int>::uses_ion_mass_correction;

        /** Construct an empty substance. */
        Substance();

        /**
         * Substance class constructor from a scalar number
         *
         * @param num Number
         */
        explicit Substance(double num);

        /**
         * Substance class constructor from a map of components and their proportions
         *
         * @param comp Map of components and their proportions
         * @param prop Component proportion in a Composite
         * @param nat Indicate if substance atoms should use natural abundance
         */
        Substance(const ElementMap& comp, double prop = 1, bool nat = true, const MatterSpec& matter = {});

        /**
         * Construct a substance from braced element counts.
         *
         * This disambiguates single-entry construction such as
         * `Substance({{"H", 2}})` from copy construction.
         */
        Substance(
            std::initializer_list<ElementMap::value_type> comp,
            double prop = 1,
            bool nat = true,
            const MatterSpec& matter = {}
        );

        /**
         * Substance class constructor from an expression
         *
         * @param expr Element string representation
         * @param prop Component proportion in a Composite
         * @param nat Indicate if substance atoms should use natural abundance
         */
        Substance(const std::string& expr, double prop = 1, bool nat = true, const MatterSpec& matter = {});

        /**
         * Convert element to a string
         *
         * @return String representation of a substance
         */
        std::string to_string() const;

        /** Add an element, regenerate the formula, and recompute matter from supplied inputs. */
        void add(const std::string& expr, int prop = 1);

        /** Return the formula expression of this substance. */
        std::string formula() const { return Set<Element, int>::expression; };

        /** Return the number of protons in one formula unit. */
        double protons() const;
        /** Return the abundance-weighted number of neutrons in one formula unit. */
        double neutrons() const;
        /** Return the number of electrons in one formula unit. */
        double electrons() const;

        /** Return element rows with normalized composition fractions. */
        std::vector<ComponentData> data_components() const { return Set<Element, int>::data_components(); };
        /** Return formula composition contributions and summaries. */
        CompositeData data_composite() const { return Set<Element, int>::data_composite(); };
        /** Return component and aggregate matter values. */
        MatterData data_matter() const { return Matter::data_matter(Set<Element, int>::matter_species()); };

        /** Return a copy with a different component proportion. */
        Substance operator*(double factor) const;
        /** Return merged element compositions; requires matching natural-abundance settings. */
        Substance operator+(const Substance& other) const;

        /** Replace matter constraints, derive values, and commit only when consistent. */
        void set_matter(const MatterSpec& spec);

      private:
        void finalize();
        static std::string formula_from_map(const ElementMap& comp);
    };

} // namespace snt::mat

#endif // MAT_SUBSTANCE_H
