#ifndef MAT_SETTINGS_H
#define MAT_SETTINGS_H

#include <cstdint>
#include <map>
#include <snt/puq/quantity.h>
#include <string>
#include <string_view>

namespace snt::mat {

    using ElementMap = std::map<std::string, int>;      ///< Map of elements in a substance and their proportions
    using SubstanceMap = std::map<std::string, double>; ///< Map of substances in a material and their proportions

    /** Interpretation of material component amounts. */
    enum class Norm : std::uint8_t {
        NUMBER,          ///< Raw number amounts
        NUMBER_FRACTION, ///< Number fractions or raw number amounts, normalized by the total
        MASS_FRACTION    ///< Mass fractions or raw mass amounts, normalized by the total
    };

    /** Parse a normalization name accepted by the C++ API and DIPL adapter. */
    Norm norm_from_string(const std::string& value);
    /** Return the canonical API name of a normalization mode. */
    std::string_view to_string(Norm norm);

    /** Return the estimate of a single-valued quantity; reject arrays with multiple values. */
    double quantity_estimate(const puq::Quantity& quantity);
    /** Convert a quantity to `unit` and return its scalar estimate. */
    double quantity_value(const puq::Quantity& quantity, std::string_view unit);

    inline constexpr std::string_view MAT_SYMBOL_PLUS = " + ";
    inline constexpr std::string_view MAT_SYMBOL_MULTIPLY = " * ";
    inline constexpr std::string_view MAT_UNIT_ATOMIC_MASS = "u";
    inline constexpr std::string_view MAT_UNIT_MATERIAL_MASS = "g";
    inline constexpr std::string_view MAT_UNIT_NUMBER_DENSITY = "cm-3";
    inline constexpr std::string_view MAT_UNIT_MASS_DENSITY = "g/cm3";
    inline constexpr std::string_view MAT_UNIT_VOLUME = "cm3";

    /**
     * Relative tolerance used when supplied matter quantities are checked
     * against values derived from the remaining inputs.
     *
     * The tolerance allows round-tripping values at MAT's display precision
     * without accepting physically inconsistent inputs.
     */
    inline constexpr double MAT_MATTER_CONSISTENCY_RELATIVE_TOLERANCE = 1e-6;

    // PUQ's constant tables and the NIST CODATA release do not always move in
    // lockstep. Keep these local so a PUQ update cannot quietly shift MAT ion
    // masses by a different electron mass.
    /** Particle rest masses in atomic mass units (CODATA 2022, NIST). */
    inline constexpr double MAT_PROTON_MASS_U = 1.0072764665789;
    inline constexpr double MAT_NEUTRON_MASS_U = 1.00866491606;
    inline constexpr double MAT_ELECTRON_MASS_U = 5.485799090441e-4;
    /** Atomic mass unit energy equivalent, CODATA 2022 (eV per u).
     * https://physics.nist.gov/cgi-bin/cuu/Value?uev
     * Standard uncertainty: 0.29 eV; not propagated by MAT's nominal mass model.
     */
    inline constexpr double MAT_ATOMIC_MASS_ENERGY_EV = 931494103.72;

    namespace Config {
        inline constexpr bool debug_substance_solver = false; ///< Show debugging printouts in substance solver
        inline constexpr bool debug_material_solver = false;  ///< Show debugging printouts in material solver
    } // namespace Config

} // namespace snt::mat

#endif // MAT_SETTINGS_H
