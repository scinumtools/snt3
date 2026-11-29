#ifndef MAT_DATA_H
#define MAT_DATA_H

#include <optional>
#include <snt/puq/quantity.h>
#include <string>
#include <vector>

namespace snt::mat {

    /**
     * A component of a chemical formula or material mixture.
     *
     * Dimensional fields describe one unit of the component. `number_fraction`
     * and `mass_fraction` describe its contribution to the whole composite.
     */
    struct ComponentData {
        std::string expression;              ///< Component expression
        double proportion = 0.0;             ///< Amount supplied by the caller
        double count = 0.0;                  ///< Number contribution in one reference batch
        puq::Quantity mass;                  ///< Mass of one component unit
        double protons = 0.0;                ///< Protons per component unit
        double neutrons = 0.0;               ///< Neutrons per component unit
        double electrons = 0.0;              ///< Electrons per component unit
        double number_fraction = 0.0;        ///< Normalized number fraction
        double mass_fraction = 0.0;          ///< Normalized mass fraction
        bool ion_mass_approximation = false; ///< Ion binding-energy corrections are omitted
        bool ion_mass_correction = false;    ///< A component uses NIST reference ionization corrections
    };

    /** One row of a composite composition. Contributions are multiplied by the component count. */
    struct CompositeRow {
        std::string expression;              ///< Component, `sum`, or `avg`
        double count = 0.0;                  ///< Number contribution in one reference batch
        puq::Quantity mass;                  ///< Mass contribution
        double protons = 0.0;                ///< Proton contribution
        double neutrons = 0.0;               ///< Neutron contribution
        double electrons = 0.0;              ///< Electron contribution
        double number_fraction = 0.0;        ///< Normalized number fraction
        double mass_fraction = 0.0;          ///< Normalized mass fraction
        bool ion_mass_approximation = false; ///< A contributing ion omits its binding-energy correction
        bool ion_mass_correction = false;    ///< A contributing ion uses NIST reference ionization corrections
    };

    /**
     * Composition of a formula or mixture.
     *
     * `sum` describes one reference batch. `avg` is a descriptive arithmetic
     * mean of the component rows and is not a physical mixture mean.
     */
    struct CompositeData {
        std::vector<CompositeRow> components; ///< Component contributions
        CompositeRow sum;                     ///< Aggregate contribution
        CompositeRow avg;                     ///< Descriptive arithmetic mean
    };

    /** A species used to derive component matter values. */
    struct MatterSpecies {
        std::string expression;       ///< Species expression
        double number_fraction = 0.0; ///< Normalized number fraction
        puq::Quantity mass;           ///< Mass of one species unit
    };

    /** One row of component matter values. A value is absent when its input is unknown. */
    struct MatterRow {
        std::string expression;                      ///< Component, `sum`, or `avg`
        std::optional<puq::Quantity> number_density; ///< Species number density
        std::optional<puq::Quantity> mass_density;   ///< Species mass density
        std::optional<puq::Quantity> count;          ///< Species count in the volume
        std::optional<puq::Quantity> mass;           ///< Species mass in the volume
    };

    /** Composite matter values and component rows. */
    struct MatterData {
        std::optional<puq::Quantity> volume;               ///< Volume, if supplied or derived
        std::optional<puq::Quantity> mass;                 ///< Material mass, if supplied or derived
        std::optional<puq::Quantity> mass_density;         ///< Material mass density
        std::optional<puq::Quantity> number_density;       ///< Reference-unit number density
        std::optional<puq::Quantity> total_number_density; ///< Sum of species number densities
        std::vector<MatterRow> components;                 ///< Species rows
        MatterRow sum;                                     ///< Aggregate row
        MatterRow avg;                                     ///< Descriptive arithmetic mean
    };

} // namespace snt::mat

#endif // MAT_DATA_H
