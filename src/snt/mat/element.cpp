#include <cmath>
#include <regex>
#include <snt/mat/detail/count.h>
#include <snt/mat/element.h>
#include <snt/mat/exceptions.h>
#include <snt/mat/ionization.h>
#include <snt/mat/periodic_table.h>
#include <snt/mat/settings.h>
#include <snt/puq/quantity.h>
#include <sstream>

namespace snt::mat {

    Element::Element(const std::string& expr, int prop, bool nat, const MatterSpec& matter)
        : elementProps({0, 0, 0}), Part<int>(prop, expr), Matter(matter), natural(nat), isotope(0), charge(0) {
        detail::require_count(prop >= 0);
        if (expr.size() == 3 && expr[0] == '[' && expr[2] == ']') {
            element = expr;
            selection = IsotopeSelection::PARTICLE;
            natural = false;
            if (expr[1] == 'p') {
                set_component_mass(puq::Quantity(MAT_PROTON_MASS_U, std::string(MAT_UNIT_ATOMIC_MASS)));
                elementProps = {1, 0, 0};
                charge = 1;
            } else if (expr[1] == 'n') {
                set_component_mass(puq::Quantity(MAT_NEUTRON_MASS_U, std::string(MAT_UNIT_ATOMIC_MASS)));
                elementProps = {0, 1, 0};
            } else if (expr[1] == 'e') {
                set_component_mass(puq::Quantity(MAT_ELECTRON_MASS_U, std::string(MAT_UNIT_ATOMIC_MASS)));
                elementProps = {0, 0, 1};
                charge = -1;
            } else {
                throw mat::SyntaxException(
                    "Invalid particle",
                    "The particle expression `" + expr + "` does not identify a supported particle.",
                    "Use `[p]` for a proton, `[n]` for a neutron, or `[e]` for an electron.",
                    __FILE__,
                    __LINE__
                );
            }
            effective_isotope_number = 0;
            finalize();
            return;
        }

        std::smatch match;
        static const std::regex pattern("^([a-zA-Z]{1,2})(?:\\{([0-9]+|)([-+][0-9]*|)\\}|)?$");
        if (!std::regex_match(expr, match, pattern))
            throw mat::SyntaxException(
                "Invalid element",
                "The element expression could not be parsed: `" + expr + "`.",
                "Use an element symbol such as `H` or `He`, optionally followed by an isotope and charge state "
                "in `{}`.",
                __FILE__,
                __LINE__
            );

        std::string elem = match[1];
        int iso = match[2] == "" ? 0 : std::stoi(match[2]);
        if (match[2] != "" && iso == 0)
            throw mat::SyntaxException(
                "Invalid isotope number",
                "An explicitly supplied isotope number must be positive.",
                "Omit the isotope number for natural/default selection or supply a positive isotope.",
                __FILE__,
                __LINE__
            );
        if ((elem == "D" && iso != 0 && iso != 2) || (elem == "T" && iso != 0 && iso != 3))
            throw mat::SyntaxException(
                "Conflicting isotope alias",
                "D identifies hydrogen-2 and T identifies hydrogen-3.",
                "Use a matching isotope number or use H with an explicit isotope.",
                __FILE__,
                __LINE__
            );
        if (elem == "D") {
            elem = "H";
            iso = 2;
        } else if (elem == "T") {
            elem = "H";
            iso = 3;
        }

        int charge_value = 0;
        if (match[3] == "-" || match[3] == "+")
            charge_value = std::stoi(std::string(match[3]) + "1");
        else if (match[3] != "")
            charge_value = std::stoi(match[3]);

        if (iso > 0)
            set_isotope(elem, iso, charge_value);
        else if (natural)
            set_natural(elem, charge_value);
        else
            set_abundant(elem, charge_value);

        finalize();
    }

    const Isotope* Element::find_isotope(const std::string& elem, unsigned int iso) {
        for (const auto& isodata : PT_DATA) {
            if (isodata.symbol == elem && isodata.isotope_number == iso)
                return &isodata;
        }
        return nullptr;
    }

    const Isotope* Element::first_isotope(const std::string& elem) {
        for (const auto& isodata : PT_DATA) {
            if (isodata.symbol == elem)
                return &isodata;
        }
        return nullptr;
    }

    const RepresentativeIsotope* Element::representative_isotope(const std::string& elem) {
        for (const auto& representative : PT_REPRESENTATIVE) {
            if (representative.symbol == elem)
                return &representative;
        }
        return nullptr;
    }

    void Element::set_element(const Isotope* isodata, const int element_charge) {
        element = std::string(isodata->symbol);
        effective_isotope_number = static_cast<double>(isodata->isotope_number);
        charge = element_charge;
        // NIST atomic masses are neutral-atom masses. Removing an electron
        // subtracts its rest mass; adding one does the reverse. finalize()
        // applies the positive ionization-energy term when all stages are known.
        set_component_mass(
            puq::Quantity(
                isodata->relative_atomic_mass - static_cast<double>(element_charge) * MAT_ELECTRON_MASS_U,
                std::string(MAT_UNIT_ATOMIC_MASS)
            )
        );
        elementProps.protons = isodata->protons;
        elementProps.neutrons = static_cast<double>(isodata->isotope_number) - static_cast<double>(isodata->protons);

        const auto electrons = static_cast<long long>(isodata->protons) - element_charge;
        if (electrons < 0)
            throw mat::SyntaxException(
                "Invalid charge state",
                "The charge state `" + std::to_string(element_charge) +
                    "` requires more electrons to be removed than the neutral atom contains.",
                "Use a positive charge no larger than the proton number, or a negative charge.",
                __FILE__,
                __LINE__
            );
        elementProps.electrons = static_cast<unsigned int>(electrons);
        natural_abundance_sum = 0;
    }

    void Element::set_isotope(const std::string& elem, const int iso, const int element_charge) {
        if (iso <= 0)
            throw mat::SyntaxException(
                "Invalid isotope number",
                "The isotope number must be positive.",
                "Specify a positive isotope number.",
                __FILE__,
                __LINE__
            );
        const Isotope* isodata = find_isotope(elem, static_cast<unsigned int>(iso));
        if (isodata == nullptr)
            throw mat::SyntaxException(
                "Unknown isotope",
                "The isotope `" + std::to_string(iso) + "` of element `" + elem + "` could not be found.",
                "Specify a valid isotope for the given element.",
                __FILE__,
                __LINE__
            );
        selection = IsotopeSelection::EXPLICIT;
        isotope = static_cast<unsigned int>(iso);
        set_element(isodata, element_charge);
    }

    void Element::set_abundant(const std::string& elem, const int element_charge) {
        const Isotope* chosen = nullptr;
        double maximum = 0;
        for (const auto& isodata : PT_DATA) {
            if (isodata.symbol == elem && isodata.natural_abundance > maximum) {
                chosen = &isodata;
                maximum = isodata.natural_abundance;
            }
        }
        if (chosen == nullptr) {
            // No natural composition to average, so fall back to the isotope
            // NIST puts in brackets for these elements.
            const RepresentativeIsotope* representative = representative_isotope(elem);
            if (representative != nullptr)
                chosen = find_isotope(elem, representative->isotope_number);
        }
        if (chosen == nullptr)
            chosen = first_isotope(elem);
        if (chosen == nullptr)
            throw mat::SyntaxException(
                "Unknown element",
                "The element `" + elem + "` could not be found in the isotope data.",
                "Specify a valid chemical element symbol.",
                __FILE__,
                __LINE__
            );
        selection = IsotopeSelection::DEFAULT;
        isotope = 0;
        set_element(chosen, element_charge);
    }

    void Element::set_natural(const std::string& elem, const int element_charge) {
        if (first_isotope(elem) == nullptr)
            throw mat::SyntaxException(
                "Unknown element",
                "The element `" + elem + "` could not be found in the isotope data.",
                "Specify a valid chemical element symbol.",
                __FILE__,
                __LINE__
            );

        double abundance = 0;
        double weighted_mass = 0;
        double weighted_neutrons = 0;
        double weighted_isotope = 0;
        unsigned int protons = 0;
        bool found = false;
        for (const auto& isodata : PT_DATA) {
            if (isodata.symbol != elem || isodata.natural_abundance <= 0)
                continue;
            found = true;
            abundance += isodata.natural_abundance;
            weighted_mass += isodata.relative_atomic_mass * isodata.natural_abundance;
            weighted_neutrons += (static_cast<double>(isodata.isotope_number) - static_cast<double>(isodata.protons)) *
                                 isodata.natural_abundance;
            weighted_isotope += static_cast<double>(isodata.isotope_number) * isodata.natural_abundance;
            protons = isodata.protons;
        }
        if (!found || !(abundance > 0))
            throw mat::SyntaxException(
                "No natural abundance",
                "The element `" + elem + "` has no positive natural isotope abundances in the isotope data.",
                "Specify an explicit isotope or construct the element with natural=false for the default isotope.",
                __FILE__,
                __LINE__
            );

        const auto electrons = static_cast<long long>(protons) - element_charge;
        if (electrons < 0)
            throw mat::SyntaxException(
                "Invalid charge state",
                "The charge state `" + std::to_string(element_charge) +
                    "` requires more electrons to be removed than the neutral atom contains.",
                "Use a positive charge no larger than the proton number, or a negative charge.",
                __FILE__,
                __LINE__
            );

        element = elem;
        isotope = 0;
        charge = element_charge;
        selection = IsotopeSelection::NATURAL;
        natural_abundance_sum = abundance;
        effective_isotope_number = weighted_isotope / abundance;
        elementProps.protons = protons;
        elementProps.neutrons = weighted_neutrons / abundance;
        elementProps.electrons = static_cast<unsigned int>(electrons);
        set_component_mass(
            puq::Quantity(
                weighted_mass / abundance - static_cast<double>(element_charge) * MAT_ELECTRON_MASS_U,
                std::string(MAT_UNIT_ATOMIC_MASS)
            )
        );
    }

    void Element::finalize() {
        if (!has_component_mass())
            throw mat::MatterException(
                "Missing element mass",
                "The element has no assigned physical mass.",
                "Construct the element from a valid isotope or natural abundance.",
                __FILE__,
                __LINE__
            );
        if (selection != IsotopeSelection::PARTICLE && charge > 0) {
            applied_ionization_energy_eV_ =
                cumulative_ionization_energy(elementProps.protons, static_cast<unsigned int>(charge));
            if (applied_ionization_energy_eV_)
                set_component_mass(
                    get_component_mass() +
                    puq::Quantity(
                        *applied_ionization_energy_eV_ / MAT_ATOMIC_MASS_ENERGY_EV, std::string(MAT_UNIT_ATOMIC_MASS)
                    )
                );
        }
        normalize_matter(get_component_mass(), 1.0);
    }

    Element Element::from_string(const std::string& expr) {
        return Element(expr);
    }

    ElementData Element::data() const {
        return ElementData{
            get_expression(),
            element,
            isotope,
            effective_isotope_number,
            charge,
            get_component_mass(),
            protons(),
            neutrons(),
            electrons(),
            selection,
            selection == IsotopeSelection::NATURAL,
            uses_ion_mass_approximation(),
            uses_ion_mass_correction(),
            applied_ionization_energy_eV_,
        };
    }

    std::string Element::to_string() const {
        std::stringstream ss;
        if (!element.empty() && element[0] == '[') {
            ss << element;
        } else {
            ss << element;
            if (isotope != 0 || charge != 0) {
                ss << "{";
                if (isotope != 0)
                    ss << isotope;
                if (charge > 0)
                    ss << '+' << charge;
                else if (charge < 0)
                    ss << charge;
                ss << "}";
            }
        }
        return ss.str();
    }

    void Element::math_add(Element* other) {
        if (other == nullptr || to_string() != other->to_string() || selection != other->selection)
            throw mat::SyntaxException(
                "Cannot add different elements",
                "Only instances of the same element can be added.",
                "Add elements with identical isotope and charge expressions.",
                __FILE__,
                __LINE__
            );
        set_proportion(detail::add_count(get_proportion(), other->get_proportion()));
    }

    void Element::math_multiply(Element* other) {
        if (other == nullptr || to_string() != other->to_string() || selection != other->selection)
            throw mat::SyntaxException(
                "Cannot multiply different elements",
                "Only proportions of the same element can be multiplied.",
                "Use the scalar multiplication operator for stoichiometric scaling.",
                __FILE__,
                __LINE__
            );
        set_proportion(detail::multiply_count(get_proportion(), other->get_proportion()));
    }

    Element Element::operator*(const int factor) const {
        Element result = *this;
        result.set_proportion(detail::multiply_count(get_proportion(), factor));
        return result;
    }

    Element Element::operator+(const Element& other) const {
        Element result = *this;
        Element copy = other;
        result.math_add(&copy);
        return result;
    }

    void Element::set_matter(const MatterSpec& spec) {
        Element updated = *this;
        updated.replace_matter_inputs(spec);
        updated.renormalize_matter(updated.get_component_mass(), 1.0);
        *this = std::move(updated);
    }

} // namespace snt::mat
