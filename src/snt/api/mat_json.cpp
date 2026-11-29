#include <iomanip>
#include <locale>
#include <optional>
#include <snt/api/mat_json.h>
#include <snt/mat/data.h>
#include <snt/mat/element.h>
#include <snt/mat/settings.h>
#include <sstream>
#include <string_view>

namespace snt::api {

    namespace {

        void append_escaped(std::string& out, const std::string_view value) {
            out += '"';
            for (const unsigned char ch : value) {
                switch (ch) {
                case '"':
                    out += "\\\"";
                    break;
                case '\\':
                    out += "\\\\";
                    break;
                case '\b':
                    out += "\\b";
                    break;
                case '\f':
                    out += "\\f";
                    break;
                case '\n':
                    out += "\\n";
                    break;
                case '\r':
                    out += "\\r";
                    break;
                case '\t':
                    out += "\\t";
                    break;
                default:
                    if (ch < 0x20) {
                        constexpr char hex[] = "0123456789abcdef";
                        out += "\\u00";
                        out += hex[(ch >> 4) & 0x0f];
                        out += hex[ch & 0x0f];
                    } else {
                        out += static_cast<char>(ch);
                    }
                }
            }
            out += '"';
        }

        void append_number(std::string& out, const double value) {
            std::ostringstream stream;
            stream.imbue(std::locale::classic());
            stream << std::setprecision(17) << value;
            out += stream.str();
        }

        std::string_view isotope_selection_name(const mat::IsotopeSelection value) {
            switch (value) {
            case mat::IsotopeSelection::EXPLICIT:
                return "explicit";
            case mat::IsotopeSelection::NATURAL:
                return "natural";
            case mat::IsotopeSelection::DEFAULT:
                return "default";
            case mat::IsotopeSelection::PARTICLE:
                return "particle";
            }
            return "unknown";
        }

        void append_quantity(std::string& out, const puq::Quantity& value) {
            out += "{\"value\":";
            append_number(out, mat::quantity_estimate(value));
            out += ",\"units\":";
            append_escaped(out, value.measurement.baseunits.to_string());
            out += ",\"text\":";
            append_escaped(out, value.to_string());
            out += '}';
        }

        void append_optional_quantity(std::string& out, const std::optional<puq::Quantity>& value) {
            if (value)
                append_quantity(out, *value);
            else
                out += "null";
        }

        void append_component(std::string& out, const mat::ComponentData& value) {
            out += "{\"expression\":";
            append_escaped(out, value.expression);
            out += ",\"proportion\":";
            append_number(out, value.proportion);
            out += ",\"count\":";
            append_number(out, value.count);
            out += ",\"mass\":";
            append_quantity(out, value.mass);
            out += ",\"protons\":";
            append_number(out, value.protons);
            out += ",\"neutrons\":";
            append_number(out, value.neutrons);
            out += ",\"electrons\":";
            append_number(out, value.electrons);
            out += ",\"number_fraction\":";
            append_number(out, value.number_fraction);
            out += ",\"mass_fraction\":";
            append_number(out, value.mass_fraction);
            out += ",\"ion_mass_approximation\":";
            out += value.ion_mass_approximation ? "true" : "false";
            out += ",\"ion_mass_correction\":";
            out += value.ion_mass_correction ? "true" : "false";
            out += '}';
        }

        void append_composite_row(std::string& out, const mat::CompositeRow& value) {
            out += "{\"expression\":";
            append_escaped(out, value.expression);
            out += ",\"count\":";
            append_number(out, value.count);
            out += ",\"mass\":";
            append_quantity(out, value.mass);
            out += ",\"protons\":";
            append_number(out, value.protons);
            out += ",\"neutrons\":";
            append_number(out, value.neutrons);
            out += ",\"electrons\":";
            append_number(out, value.electrons);
            out += ",\"number_fraction\":";
            append_number(out, value.number_fraction);
            out += ",\"mass_fraction\":";
            append_number(out, value.mass_fraction);
            out += ",\"ion_mass_approximation\":";
            out += value.ion_mass_approximation ? "true" : "false";
            out += ",\"ion_mass_correction\":";
            out += value.ion_mass_correction ? "true" : "false";
            out += '}';
        }

        void append_composite(std::string& out, const mat::CompositeData& value) {
            out += "{\"components\":[";
            for (std::size_t index = 0; index < value.components.size(); ++index) {
                if (index)
                    out += ',';
                append_composite_row(out, value.components[index]);
            }
            out += "],\"sum\":";
            append_composite_row(out, value.sum);
            out += ",\"avg\":";
            append_composite_row(out, value.avg);
            out += '}';
        }

        void append_matter_row(std::string& out, const mat::MatterRow& value) {
            out += "{\"expression\":";
            append_escaped(out, value.expression);
            out += ",\"number_density\":";
            append_optional_quantity(out, value.number_density);
            out += ",\"mass_density\":";
            append_optional_quantity(out, value.mass_density);
            out += ",\"count\":";
            append_optional_quantity(out, value.count);
            out += ",\"mass\":";
            append_optional_quantity(out, value.mass);
            out += '}';
        }

        void append_matter(std::string& out, const mat::MatterData& value) {
            out += "{\"volume\":";
            append_optional_quantity(out, value.volume);
            out += ",\"mass\":";
            append_optional_quantity(out, value.mass);
            out += ",\"mass_density\":";
            append_optional_quantity(out, value.mass_density);
            out += ",\"number_density\":";
            append_optional_quantity(out, value.number_density);
            out += ",\"total_number_density\":";
            append_optional_quantity(out, value.total_number_density);
            out += ",\"components\":[";
            for (std::size_t index = 0; index < value.components.size(); ++index) {
                if (index)
                    out += ',';
                append_matter_row(out, value.components[index]);
            }
            out += "],\"sum\":";
            append_matter_row(out, value.sum);
            out += ",\"avg\":";
            append_matter_row(out, value.avg);
            out += '}';
        }

        void append_element(std::string& out, const mat::ElementData& value) {
            out += "{\"expression\":";
            append_escaped(out, value.expression);
            out += ",\"element\":";
            append_escaped(out, value.element);
            out += ",\"declared_isotope\":";
            out += std::to_string(value.declared_isotope);
            out += ",\"effective_isotope_number\":";
            append_number(out, value.effective_isotope_number);
            out += ",\"charge\":";
            out += std::to_string(value.charge);
            out += ",\"mass\":";
            append_quantity(out, value.mass);
            out += ",\"protons\":";
            append_number(out, value.protons);
            out += ",\"neutrons\":";
            append_number(out, value.neutrons);
            out += ",\"electrons\":";
            append_number(out, value.electrons);
            out += ",\"selection\":";
            append_escaped(out, isotope_selection_name(value.selection));
            out += ",\"natural\":";
            out += value.natural ? "true" : "false";
            out += ",\"ion_mass_approximation\":";
            out += value.ion_mass_approximation ? "true" : "false";
            out += ",\"ion_mass_correction\":";
            out += value.ion_mass_correction ? "true" : "false";
            out += ",\"applied_ionization_energy_eV\":";
            if (value.applied_ionization_energy_eV)
                append_number(out, *value.applied_ionization_energy_eV);
            else
                out += "null";
            out += '}';
        }

    } // namespace

    std::string mat_element_json(const MatElementResult& result) {
        std::string out = "{\"kind\":\"element\",\"element\":";
        append_element(out, result.element);
        out += ",\"matter\":";
        append_matter(out, result.matter);
        out += '}';
        return out;
    }

    std::string mat_substance_json(const MatSubstanceResult& result) {
        std::string out = "{\"kind\":\"substance\",\"formula\":";
        append_escaped(out, result.formula);
        out += ",\"composite\":";
        append_composite(out, result.composite);
        out += ",\"matter\":";
        append_matter(out, result.matter);
        out += '}';
        return out;
    }

    std::string mat_material_json(const MatMaterialResult& result) {
        std::string out = "{\"kind\":\"material\",\"expression\":";
        append_escaped(out, result.expression);
        out += ",\"normalization\":";
        append_escaped(out, mat::to_string(result.normalization));
        out += ",\"reference_count\":";
        append_number(out, result.reference_count);
        out += ",\"composite\":";
        append_composite(out, result.composite);
        out += ",\"matter\":";
        append_matter(out, result.matter);
        out += '}';
        return out;
    }

} // namespace snt::api
