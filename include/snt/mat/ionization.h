#ifndef SNT_MAT_IONIZATION_H
#define SNT_MAT_IONIZATION_H

#include <optional>
#include <string_view>

namespace snt::mat {

    /** NIST ASD's classification of an ionization energy. */
    enum class IonizationMethod { EVALUATED, THEORETICAL, SEMIEMPIRICAL, UNKNOWN };

    /** Ground-state energy to remove one electron from the given initial ion.
     * Missing energies and uncertainties are unknown, not zero. Values refer
     * to NIST's reference element/isotope; isotope shifts are not supplied.
     */
    struct IonizationEnergy {
        unsigned int protons;
        unsigned int initial_charge;
        std::optional<double> energy_eV;
        std::optional<double> uncertainty_eV;
        IonizationMethod method;
        std::string_view references;           ///< NIST ASD bibliography identifiers
        std::string_view reported_energy;      ///< Original eV digits; significant when uncertainty is unknown
        std::string_view reported_uncertainty; ///< Original uncertainty digits, or empty if unknown
    };

    /** Find a compiled NIST stage; nullptr means no stage is present. */
    const IonizationEnergy* find_ionization_energy(unsigned int protons, unsigned int initial_charge);

    /** Sum energies for neutral -> charge; nullopt if any required stage is missing or unknown. */
    std::optional<double> cumulative_ionization_energy(unsigned int protons, unsigned int charge);

    /** Return the NIST ASD release used for the compiled table. */
    std::string_view ionization_data_version();

} // namespace snt::mat

#endif
