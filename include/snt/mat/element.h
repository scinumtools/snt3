#ifndef MAT_ELEMENT_H
#define MAT_ELEMENT_H

#include <cstdint>
#include <snt/mat/matter.h>
#include <snt/mat/part.h>
#include <snt/mat/periodic_table.h>
#include <string>

namespace snt::mat {

    /** Method used to select the isotope of an element. */
    enum class IsotopeSelection : std::uint8_t {
        EXPLICIT, ///< An isotope was requested explicitly
        NATURAL,  ///< Natural-abundance weighted isotope distribution
        DEFAULT,  ///< Most abundant isotope, NIST representative isotope, or first table isotope
        PARTICLE, ///< Proton, neutron, or electron
    };

    /** Physical facts about an element expression. */
    struct ElementData {
        std::string expression;                                 ///< Source expression
        std::string element;                                    ///< Element or particle symbol
        unsigned int declared_isotope = 0;                      ///< Explicitly requested mass number, or zero
        double effective_isotope_number = 0;                    ///< Mass number or abundance-weighted mean mass number
        int charge = 0;                                         ///< Conventional electric charge
        puq::Quantity mass;                                     ///< Mass of one atom or particle
        double protons = 0;                                     ///< Number of protons
        double neutrons = 0;                                    ///< Number of neutrons
        double electrons = 0;                                   ///< Number of electrons
        IsotopeSelection selection = IsotopeSelection::DEFAULT; ///< Isotope selection method
        bool natural = false;                                   ///< True for natural-abundance selection
        bool ion_mass_approximation = false;                    ///< Ion binding-energy correction is omitted
        bool ion_mass_correction = false;                       ///< NIST reference ionization energies were applied
        std::optional<double> applied_ionization_energy_eV;     ///< Sum of all required ionization stages
    };

    /**
     * An element is a pure substance that consists entirely of one type of atom.
     *
     * The signed value in braces is the conventional electric charge in units
     * of the elementary charge: `H{1+1}` is a proton and `H{1-1}` is a hydride
     * anion. Positive charge removes electrons from the neutral atom; negative
     * charge adds them.
     */
    class Element final : private Part<int>, private Matter {
      public:
        using Matter::get_mass;
        using Matter::get_mass_density;
        using Matter::get_matter_spec;
        using Matter::get_number_density;
        using Matter::get_total_number_density;
        using Matter::get_volume;
        using Part<int>::get_proportion;
        using Part<int>::get_expression;
        using Part<int>::has_component_mass;
        using Part<int>::get_component_mass;

      private:
        /** Set of basic element properties. */
        struct ElementProperties {
            unsigned int protons;   ///< Proton number Z
            double neutrons;        ///< Average number of neutrons N
            unsigned int electrons; ///< Electron number e
        } elementProps;             ///< Basic element properties

      private:
        bool natural;                                           ///< True when constructed in natural-abundance mode
        std::string element;                                    ///< Element symbol or particle expression
        unsigned int isotope;                                   ///< Explicitly requested mass number, or zero
        double effective_isotope_number = 0;                    ///< Mass number or abundance-weighted mean mass number
        int charge;                                             ///< Conventional electric charge
        IsotopeSelection selection = IsotopeSelection::DEFAULT; ///< Isotope selection method
        double natural_abundance_sum = 0;                       ///< Sum of positive natural-abundance weights

      public:
        const std::string& get_symbol() const { return element; }
        unsigned int get_isotope() const { return isotope; }
        int get_charge() const { return charge; }
        bool get_natural() const { return natural; }
        IsotopeSelection get_selection() const { return selection; }
        double get_effective_isotope_number() const { return effective_isotope_number; }
        double get_natural_abundance_sum() const { return natural_abundance_sum; }
        /** Return matter rows for this atom or free particle. */
        MatterData data_matter() const { return Matter::data_matter({{get_expression(), 1.0, get_component_mass()}}); }

        /**
         * Construct an element.
         *
         * @param expr Element string representation
         * @param prop Component proportion in a composite
         * @param nat Indicate if the element uses the natural isotope distribution
         * @param matter Optional matter inputs
         */
        Element(const std::string& expr, int prop = 1, bool nat = true, const MatterSpec& matter = {});

        /** Return the number of protons per atom. */
        double protons() const { return static_cast<double>(elementProps.protons); };
        /** Return the abundance-weighted number of neutrons per atom. */
        double neutrons() const { return elementProps.neutrons; };
        /** Return the number of electrons per atom or ion. */
        double electrons() const { return static_cast<double>(elementProps.electrons); };

        /** Whether the atomic ion mass omits a required binding-energy correction. */
        bool uses_ion_mass_approximation() const {
            return selection != IsotopeSelection::PARTICLE && charge != 0 && !uses_ion_mass_correction();
        }
        /** Whether a complete NIST reference-element ionization correction was applied. */
        bool uses_ion_mass_correction() const { return applied_ionization_energy_eV_.has_value(); }

        /** Return a typed view of the element's physical facts. */
        ElementData data() const;

        /**
         * Get an instance of an Element from an expression.
         *
         * @param expr String expression
         * @return An instance of the Element class
         */
        static Element from_string(const std::string& expr);

        /** Return a string representation of an element instance. */
        std::string to_string() const;

        /** Add another instance of the same element. */
        void math_add(Element* other);

        /** Multiply the proportion by another element's proportion. */
        void math_multiply(Element* other);

        /** Return a copy with the proportion scaled by a scalar factor. */
        Element operator*(int factor) const;
        /** Return the sum of two instances of the same element. */
        Element operator+(const Element& other) const;

        /** Replace matter constraints, derive values, and commit only when consistent. */
        void set_matter(const MatterSpec& spec);

      private:
        std::optional<double> applied_ionization_energy_eV_;
        void set_element(const Isotope* isodata, int charge);
        void set_isotope(const std::string& elem, int iso, int charge);
        void set_natural(const std::string& elem, int charge);
        void set_abundant(const std::string& elem, int charge);
        void finalize();
        static const Isotope* find_isotope(const std::string& elem, unsigned int iso);
        static const RepresentativeIsotope* representative_isotope(const std::string& elem);
        static const Isotope* first_isotope(const std::string& elem);
    };

} // namespace snt::mat

#endif // MAT_ELEMENT_H
