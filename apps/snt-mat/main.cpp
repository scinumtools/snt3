#include "../snt/main.h"

#include "../snt/argparser.h"
#include "../snt/help.h"

#include <algorithm>
#include <iomanip>
#include <iostream>
#include <optional>
#include <snt/api/mat_eval.h>
#include <snt/mat/settings.h>
#include <snt/puq/unit_format.h>
#include <snt/puq/util/data_table.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {

    constexpr int OUTPUT_PRECISION = 8;

    struct MatOptions {
        bool natural = true;
        std::string norm = "number_fraction";
        snt::mat::MatterSpec matter;
        std::vector<std::string> fields;
    };

    struct MatField {
        std::string name;
        std::string value;
    };

    using MatFields = std::vector<MatField>;

    std::string help_mat() {
        return snt::cli::format_help(R"(
Module: Materials (MAT)

Usage:
  snt mat <command> <expression> [options]

Description:
  Inspect elements, chemical substances, and material mixtures.

  Isotopes default to natural abundance. Elements without a natural
  abundance require --default-isotopes. Matter options use PUQ quantity
  strings and quote expressions that contain spaces. Charge signs are
  conventional electric charges: C{13+2} is a cation and H{1-1} an anion.

Commands:
  element <expr>
      Show isotope, charge, mass, nucleon, and optional matter values.

  substance <formula>
      Show formula composition and optional matter values.

  material <expression>
      Show a mixture of substances and optional matter values.
      Example expression: "0.2 <H2O> 0.8 <NaCl>".

Options:
  -h, --help
      Show help.
  --natural
      Use natural isotope abundances (the default).
  --default-isotopes
      Use the most abundant isotope, the NIST representative isotope, or the
      first table isotope when NIST specifies no representative for Z >= 95.
  --norm MODE
      Material normalization: number, number_fraction, or mass_fraction.
  --number-density QUANTITY
      Reference-unit number density, for example "1.5e22*cm-3".
  --mass-density QUANTITY
      Material mass density, for example "1.02*g/cm3".
  --volume QUANTITY
      Material volume, for example "1*L".
  --mass QUANTITY
      Total material mass, for example "1*kg".
  --field NAME
      Print only the selected summary field, one value per line. Repeat
      --field to print several fields in the requested order.

Examples:
  snt mat element "C{13+2}"
  snt mat element "H{1+1}"
  snt mat element "B" --natural
  snt mat element "Cm" --default-isotopes

  snt mat substance "H2O"
  snt mat substance "H2O" --field formula_mass
  snt mat substance "H2O" --default-isotopes --mass-density "997*kg/m3" --volume "1*L"
  snt mat substance "B{11}N{14}H{1}6" --number-density "1.5e22*cm-3"

  snt mat material "0.2 <H2O> 0.8 <NaCl>" --norm number_fraction
  snt mat material "0.965 <H2O> 0.035 <NaCl>" --norm mass_fraction \
      --mass-density "1.02*g/cm3" --volume "1*L"

Notes:
  MAT is a stoichiometric and matter-calculation module. It does not model
  reactions, phases, activities, or thermodynamic equilibrium. Particle
  expressions [p], [n], and [e] sum free-particle rest masses and exclude
  nuclear binding energy.
  Positive atomic ion masses include the sum of NIST reference ionization
  energies when every required stage is known. Missing stages and negative
  ions retain an explicit approximation label. Isotope shifts and source
  uncertainties limit accuracy; reported digits are not an accuracy guarantee.
  Matter inputs must each contain a single value.

Fields:
  element   expression, symbol, isotope_selection, declared_isotope,
            effective_isotope_number, charge, mass, ionization_energy_sum,
            protons, neutrons, electrons, mass_correction, mass_approximation
  substance formula, formula_mass, protons, neutrons, electrons,
            mass_correction, mass_approximation, component_count
  material  expression, normalization, reference_count, reference_batch_mass,
            mean_species_mass, protons, neutrons, electrons, mass_correction,
            mass_approximation, component_count
  matter    matter_volume, matter_mass, matter_mass_density,
            matter_number_density, matter_total_number_density
  Optional fields are available only when the corresponding value exists.
)");
    }

    std::string format_number(double value) {
        std::ostringstream output;
        output << std::setprecision(OUTPUT_PRECISION) << value;
        return output.str();
    }

    std::string format_charge(int charge) {
        if (charge > 0)
            return "+" + std::to_string(charge);
        return std::to_string(charge);
    }

    std::string format_quantity(const snt::puq::Quantity& value) {
        const snt::puq::UnitFormat format(snt::puq::Format::Precision{OUTPUT_PRECISION});
        return value.to_string(format);
    }

    std::string format_quantity(const snt::puq::Quantity& value, std::string_view unit) {
        return format_quantity(value.convert(std::string(unit)));
    }

    void print_value(std::string_view label, std::string_view value) {
        std::cout << std::left << std::setw(30) << label << value << '\n';
    }

    void print_optional_quantity(
        std::string_view label, const std::optional<snt::puq::Quantity>& value, std::string_view unit
    ) {
        if (value)
            print_value(label, format_quantity(*value, unit));
    }

    std::string selection_name(snt::mat::IsotopeSelection selection) {
        switch (selection) {
        case snt::mat::IsotopeSelection::EXPLICIT:
            return "explicit";
        case snt::mat::IsotopeSelection::NATURAL:
            return "natural abundance";
        case snt::mat::IsotopeSelection::DEFAULT:
            return "default isotope";
        case snt::mat::IsotopeSelection::PARTICLE:
            return "particle";
        }
        return "unknown";
    }

    void print_composition(const snt::mat::CompositeData& data) {
        snt::puq::DataTable table({
            {"Component", 24},
            {"Count", 10},
            {"Number fraction", 17},
            {"Mass fraction", 15},
            {"Mass", 22},
        });
        for (const auto& row : data.components) {
            table.append({
                row.expression,
                format_number(row.count),
                format_number(row.number_fraction),
                format_number(row.mass_fraction),
                format_quantity(row.mass),
            });
        }
        table.append({
            data.sum.expression,
            format_number(data.sum.count),
            format_number(data.sum.number_fraction),
            format_number(data.sum.mass_fraction),
            format_quantity(data.sum.mass),
        });
        std::cout << "\nComposition:\n" << table.to_string();
    }

    bool has_matter(const snt::mat::MatterData& data) {
        return data.volume || data.mass || data.mass_density || data.number_density || data.total_number_density ||
               !data.components.empty();
    }

    std::string optional_quantity_text(const std::optional<snt::puq::Quantity>& value, std::string_view unit = "") {
        if (!value)
            return "-";
        return unit.empty() ? format_quantity(*value) : format_quantity(*value, unit);
    }

    void print_matter(const snt::mat::MatterData& data) {
        if (!has_matter(data))
            return;

        std::cout << "\nMatter:\n";
        print_optional_quantity("Volume", data.volume, snt::mat::MAT_UNIT_VOLUME);
        print_optional_quantity("Mass", data.mass, snt::mat::MAT_UNIT_MATERIAL_MASS);
        print_optional_quantity("Mass density", data.mass_density, snt::mat::MAT_UNIT_MASS_DENSITY);
        print_optional_quantity("Reference number density", data.number_density, snt::mat::MAT_UNIT_NUMBER_DENSITY);
        print_optional_quantity(
            "Total species number density", data.total_number_density, snt::mat::MAT_UNIT_NUMBER_DENSITY
        );
        if (data.components.empty())
            return;

        snt::puq::DataTable table({
            {"Species", 24},
            {"Number density", 24},
            {"Mass density", 22},
            {"Count", 24},
            {"Mass", 22},
        });
        for (const auto& row : data.components) {
            table.append({
                row.expression,
                optional_quantity_text(row.number_density, snt::mat::MAT_UNIT_NUMBER_DENSITY),
                optional_quantity_text(row.mass_density, snt::mat::MAT_UNIT_MASS_DENSITY),
                optional_quantity_text(row.count),
                optional_quantity_text(row.mass, snt::mat::MAT_UNIT_MATERIAL_MASS),
            });
        }
        table.append({
            data.sum.expression,
            optional_quantity_text(data.sum.number_density, snt::mat::MAT_UNIT_NUMBER_DENSITY),
            optional_quantity_text(data.sum.mass_density, snt::mat::MAT_UNIT_MASS_DENSITY),
            optional_quantity_text(data.sum.count),
            optional_quantity_text(data.sum.mass, snt::mat::MAT_UNIT_MATERIAL_MASS),
        });
        std::cout << '\n' << table.to_string();
    }

    void print_mass_model(bool corrected, bool approximate) {
        if (corrected)
            print_value("Mass correction", "NIST reference ionization energies applied; isotope shifts not included.");
        if (approximate)
            print_value(
                "Mass approximation", "Some ion binding-energy corrections unavailable; digits do not imply accuracy."
            );
    }

    void print_element(const snt::api::MatElementResult& result) {
        const snt::mat::ElementData& data = result.element;
        print_value("Element", data.expression);
        print_value("Symbol", data.element);
        print_value("Isotope selection", selection_name(data.selection));
        if (data.declared_isotope > 0)
            print_value("Declared isotope", std::to_string(data.declared_isotope));
        if (data.selection == snt::mat::IsotopeSelection::NATURAL ||
            data.selection == snt::mat::IsotopeSelection::DEFAULT)
            print_value("Effective isotope number", format_number(data.effective_isotope_number));
        print_value("Charge", format_charge(data.charge));
        print_value("Mass", format_quantity(data.mass));
        print_mass_model(data.ion_mass_correction, data.ion_mass_approximation);
        if (data.applied_ionization_energy_eV)
            print_value(
                "Ionization energy sum", format_quantity(snt::puq::Quantity(*data.applied_ionization_energy_eV, "eV"))
            );
        print_value("Protons", format_number(data.protons));
        print_value("Neutrons", format_number(data.neutrons));
        print_value("Electrons", format_number(data.electrons));
        print_matter(result.matter);
    }

    void print_substance(const snt::api::MatSubstanceResult& result) {
        const snt::mat::CompositeData& composite = result.composite;
        print_value("Substance", result.formula);
        print_value("Formula mass", format_quantity(composite.sum.mass));
        print_mass_model(composite.sum.ion_mass_correction, composite.sum.ion_mass_approximation);
        print_value("Protons per formula unit", format_number(composite.sum.protons));
        print_value("Neutrons per formula unit", format_number(composite.sum.neutrons));
        print_value("Electrons per formula unit", format_number(composite.sum.electrons));
        print_composition(composite);
        print_matter(result.matter);
    }

    void print_material(const snt::api::MatMaterialResult& result) {
        const snt::mat::CompositeData& composite = result.composite;
        print_value("Material", result.expression);
        print_value("Normalization", std::string(snt::mat::to_string(result.normalization)));
        print_value("Reference species count", format_number(result.reference_count));
        // One reference batch is not one species. Keeping both lines visible
        // stops the batch mass from masquerading as a mean species mass.
        print_value("Reference batch mass", format_quantity(composite.sum.mass));
        print_value("Mean species mass", format_quantity(composite.sum.mass / result.reference_count));
        print_mass_model(composite.sum.ion_mass_correction, composite.sum.ion_mass_approximation);
        print_value("Protons per reference batch", format_number(composite.sum.protons));
        print_value("Neutrons per reference batch", format_number(composite.sum.neutrons));
        print_value("Electrons per reference batch", format_number(composite.sum.electrons));
        print_composition(composite);
        print_matter(result.matter);
    }

    std::string format_boolean(bool value) {
        return value ? "true" : "false";
    }

    void append_matter_fields(MatFields& fields, const snt::mat::MatterData& data) {
        if (data.volume)
            fields.push_back({"matter_volume", format_quantity(*data.volume, snt::mat::MAT_UNIT_VOLUME)});
        if (data.mass)
            fields.push_back({"matter_mass", format_quantity(*data.mass, snt::mat::MAT_UNIT_MATERIAL_MASS)});
        if (data.mass_density)
            fields.push_back(
                {"matter_mass_density", format_quantity(*data.mass_density, snt::mat::MAT_UNIT_MASS_DENSITY)}
            );
        if (data.number_density)
            fields.push_back(
                {"matter_number_density", format_quantity(*data.number_density, snt::mat::MAT_UNIT_NUMBER_DENSITY)}
            );
        if (data.total_number_density)
            fields.push_back({
                "matter_total_number_density",
                format_quantity(*data.total_number_density, snt::mat::MAT_UNIT_NUMBER_DENSITY),
            });
    }

    MatFields element_fields(const snt::api::MatElementResult& result) {
        const snt::mat::ElementData& data = result.element;
        MatFields fields{
            {"expression", data.expression},
            {"symbol", data.element},
            {"isotope_selection", selection_name(data.selection)},
            {"effective_isotope_number", format_number(data.effective_isotope_number)},
            {"charge", format_charge(data.charge)},
            {"mass", format_quantity(data.mass)},
            {"protons", format_number(data.protons)},
            {"neutrons", format_number(data.neutrons)},
            {"electrons", format_number(data.electrons)},
            {"mass_correction", format_boolean(data.ion_mass_correction)},
            {"mass_approximation", format_boolean(data.ion_mass_approximation)},
        };
        if (data.declared_isotope > 0)
            fields.push_back({"declared_isotope", std::to_string(data.declared_isotope)});
        if (data.applied_ionization_energy_eV)
            fields.push_back({
                "ionization_energy_sum",
                format_quantity(snt::puq::Quantity(*data.applied_ionization_energy_eV, "eV")),
            });
        append_matter_fields(fields, result.matter);
        return fields;
    }

    MatFields substance_fields(const snt::api::MatSubstanceResult& result) {
        const snt::mat::CompositeData& composite = result.composite;
        MatFields fields{
            {"formula", result.formula},
            {"formula_mass", format_quantity(composite.sum.mass)},
            {"protons", format_number(composite.sum.protons)},
            {"neutrons", format_number(composite.sum.neutrons)},
            {"electrons", format_number(composite.sum.electrons)},
            {"mass_correction", format_boolean(composite.sum.ion_mass_correction)},
            {"mass_approximation", format_boolean(composite.sum.ion_mass_approximation)},
            {"component_count", std::to_string(composite.components.size())},
        };
        append_matter_fields(fields, result.matter);
        return fields;
    }

    MatFields material_fields(const snt::api::MatMaterialResult& result) {
        const snt::mat::CompositeData& composite = result.composite;
        MatFields fields{
            {"expression", result.expression},
            {"normalization", std::string(snt::mat::to_string(result.normalization))},
            {"reference_count", format_number(result.reference_count)},
            {"reference_batch_mass", format_quantity(composite.sum.mass)},
            {"protons", format_number(composite.sum.protons)},
            {"neutrons", format_number(composite.sum.neutrons)},
            {"electrons", format_number(composite.sum.electrons)},
            {"mass_correction", format_boolean(composite.sum.ion_mass_correction)},
            {"mass_approximation", format_boolean(composite.sum.ion_mass_approximation)},
            {"component_count", std::to_string(composite.components.size())},
        };
        if (result.reference_count != 0)
            fields.push_back({"mean_species_mass", format_quantity(composite.sum.mass / result.reference_count)});
        append_matter_fields(fields, result.matter);
        return fields;
    }

    std::vector<std::string> selected_field_values(const MatFields& fields, const std::vector<std::string>& selected) {
        std::vector<std::string> values;
        std::ostringstream available;
        for (std::size_t index = 0; index < fields.size(); ++index) {
            if (index > 0)
                available << ", ";
            available << fields[index].name;
        }
        for (const auto& name : selected) {
            const auto field =
                std::find_if(fields.begin(), fields.end(), [&](const MatField& value) { return value.name == name; });
            if (field == fields.end())
                throw std::invalid_argument(
                    "Field `" + name + "` is not available for this MAT result. Available fields: " + available.str()
                );
            values.push_back(field->value);
        }
        return values;
    }

    void print_selected_fields(const MatFields& fields, const std::vector<std::string>& selected) {
        for (const auto& value : selected_field_values(fields, selected))
            std::cout << value << '\n';
    }

    const KeywordArgument* find_keyword(const ArgParser& argpar, std::string_view name) {
        for (const auto& keyword : argpar.getAllKeywords()) {
            if (keyword.key == name)
                return &keyword;
        }
        return nullptr;
    }

    std::string single_option_value(const ArgParser& argpar, std::string_view name) {
        const KeywordArgument* keyword = find_keyword(argpar, name);
        if (keyword == nullptr)
            throw std::logic_error("internal MAT option lookup failed");
        if (keyword->values.size() != 1)
            throw std::invalid_argument(std::string(name) + " requires exactly one value.");
        return keyword->values.front();
    }

    bool parse_flag(const ArgParser& argpar, std::string_view name) {
        const KeywordArgument* keyword = find_keyword(argpar, name);
        if (keyword == nullptr)
            return false;
        if (!keyword->values.empty())
            throw std::invalid_argument(std::string(name) + " does not take a value.");
        return true;
    }

    snt::puq::Quantity parse_quantity(const ArgParser& argpar, std::string_view name) {
        const std::string value = single_option_value(argpar, name);
        try {
            return snt::puq::Quantity(value);
        } catch (const std::exception& error) {
            throw std::invalid_argument(
                std::string(name) + " has an invalid quantity `" + value + "`: " + error.what()
            );
        }
    }

    MatOptions parse_options(const ArgParser& argpar, std::string_view command) {
        static const std::vector<std::string> value_options{
            "--field",
            "--norm",
            "--number-density",
            "--mass-density",
            "--volume",
            "--mass",
        };
        static const std::vector<std::string> flag_options{
            "-h",
            "--help",
            "--natural",
            "--default-isotopes",
        };
        const auto allowed = [](const std::vector<std::string>& names, const std::string& name) {
            for (const auto& candidate : names) {
                if (candidate == name)
                    return true;
            }
            return false;
        };

        for (const auto& keyword : argpar.getAllKeywords()) {
            if (!allowed(value_options, keyword.key) && !allowed(flag_options, keyword.key))
                throw std::invalid_argument("Unknown option: " + keyword.key);
        }
        for (const auto& name : flag_options)
            parse_flag(argpar, name);

        MatOptions options;
        const bool natural = parse_flag(argpar, "--natural");
        const bool default_isotopes = parse_flag(argpar, "--default-isotopes");
        if (natural && default_isotopes)
            throw std::invalid_argument("--natural and --default-isotopes are mutually exclusive.");
        options.natural = !default_isotopes;

        for (const auto& name : value_options) {
            if (find_keyword(argpar, name) == nullptr)
                continue;
            if (name != "--norm" || command == "material")
                continue;
            throw std::invalid_argument("--norm is only valid for material.");
        }

        if (find_keyword(argpar, "--norm") != nullptr)
            options.norm = single_option_value(argpar, "--norm");
        if (find_keyword(argpar, "--number-density") != nullptr)
            options.matter.number_density = parse_quantity(argpar, "--number-density");
        if (find_keyword(argpar, "--mass-density") != nullptr)
            options.matter.mass_density = parse_quantity(argpar, "--mass-density");
        if (find_keyword(argpar, "--volume") != nullptr)
            options.matter.volume = parse_quantity(argpar, "--volume");
        if (find_keyword(argpar, "--mass") != nullptr)
            options.matter.mass = parse_quantity(argpar, "--mass");
        for (const auto& keyword : argpar.getAllKeywords()) {
            if (keyword.key != "--field")
                continue;
            if (keyword.values.size() != 1)
                throw std::invalid_argument("--field requires exactly one field name.");
            if (keyword.values.front().empty())
                throw std::invalid_argument("--field requires a non-empty field name.");
            options.fields.push_back(keyword.values.front());
        }
        return options;
    }

    int run_mat(const ArgParser& argpar) {
        if (argpar.hasKeyword("-h") || argpar.hasKeyword("--help") || argpar.numPositional() < 2) {
            std::cout << help_mat();
            return 0;
        }

        const std::string command = argpar.getPositionalValue(1);
        if (command != "element" && command != "substance" && command != "material")
            throw std::invalid_argument("Unknown MAT command: " + command + ". Use element, substance, or material.");
        if (argpar.numPositional() < 3)
            throw std::invalid_argument("snt mat " + command + " requires an expression.");
        if (argpar.numPositional() > 3)
            throw std::invalid_argument("Unexpected positional arguments. Quote expressions that contain spaces.");

        const std::string expression = argpar.getPositionalValue(2);
        const MatOptions options = parse_options(argpar, command);
        if (command == "element") {
            snt::api::MATElement command(expression);
            command.argument_natural(options.natural);
            command.argument_matter(options.matter);
            const auto result = command.execute();
            if (options.fields.empty())
                print_element(result);
            else
                print_selected_fields(element_fields(result), options.fields);
        } else if (command == "substance") {
            snt::api::MATSubstance command(expression);
            command.argument_natural(options.natural);
            command.argument_matter(options.matter);
            const auto result = command.execute();
            if (options.fields.empty())
                print_substance(result);
            else
                print_selected_fields(substance_fields(result), options.fields);
        } else {
            snt::api::MATMaterial command(expression);
            command.argument_normalization(options.norm);
            command.argument_natural(options.natural);
            command.argument_matter(options.matter);
            const auto result = command.execute();
            if (options.fields.empty())
                print_material(result);
            else
                print_selected_fields(material_fields(result), options.fields);
        }
        return 0;
    }

} // namespace

int module_mat(ArgParser& argpar) {
    try {
        return run_mat(argpar);
    } catch (const std::exception& error) {
        std::cerr << "snt mat: " << error.what() << '\n';
        return 2;
    }
}
