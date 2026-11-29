#include <iomanip>
#include <snt/mat/exceptions.h>
#include <snt/mat/material.h>
#include <sstream>

namespace snt::mat {

    Material::Material() : Set<Substance, double>(), Matter() {
        finalize();
    }

    Material::Material(const SubstanceMap& comp, const Norm norm, const bool natural, const MatterSpec& matter)
        : Set<Substance, double>(comp, natural, expression_from_map(comp), norm), Matter(matter) {
        finalize();
    }

    Material::Material(
        const std::initializer_list<SubstanceMap::value_type> comp,
        const Norm norm,
        const bool natural,
        const MatterSpec& matter
    )
        : Material(SubstanceMap(comp), norm, natural, matter) {}

    Material::Material(const SubstanceMap& comp, const Norm norm, const MatterSpec& matter, const bool natural)
        : Material(comp, norm, natural, matter) {}

    Material::Material(const std::string& expr, const Norm norm, const bool natural, const MatterSpec& matter)
        : Set<Substance, double>(MaterialSolver().eval(expr), natural, expr, norm), Matter(matter) {
        finalize();
    }

    Material::Material(const std::string& expr, const Norm norm, const MatterSpec& matter, const bool natural)
        : Material(expr, norm, natural, matter) {}

    Material::Material(const std::string& expr, const bool natural, const Norm norm, const MatterSpec& matter)
        : Material(expr, norm, natural, matter) {}

    void Material::finalize() {
        const double reference_count = parts.empty() ? 1.0 : Set<Substance, double>::reference_count;
        renormalize_matter(Set<Substance, double>::composite_mass, reference_count);
    }

    void Material::add(const std::string& expr, const double prop) {
        Material updated = *this;
        updated.Set<Substance, double>::add(expr, prop);
        SubstanceMap comp;
        for (const auto& [name, substance] : updated.parts)
            comp[name] = substance.get_proportion();
        updated.expression = expression_from_map(comp);
        updated.finalize();
        *this = std::move(updated);
    }

    std::string Material::expression_from_map(const SubstanceMap& comp) {
        std::stringstream ss;
        bool first = true;
        for (const auto& [expr, amount] : comp) {
            if (!first)
                ss << " + ";
            first = false;
            ss << amount << " <" << expr << ">";
        }
        return ss.str();
    }

    double Material::protons() const {
        double value = 0;
        for (const auto& [expr, substance] : parts)
            value += reference_count_of(substance) * substance.protons();
        return value;
    }

    double Material::neutrons() const {
        double value = 0;
        for (const auto& [expr, substance] : parts)
            value += reference_count_of(substance) * substance.neutrons();
        return value;
    }

    double Material::electrons() const {
        double value = 0;
        for (const auto& [expr, substance] : parts)
            value += reference_count_of(substance) * substance.electrons();
        return value;
    }

    std::string Material::to_string() const {
        if (parts.empty())
            return "Material()";
        std::stringstream ss;
        ss << "Material(";
        bool first = true;
        for (const auto& [expr, substance] : parts) {
            if (!first)
                ss << "; ";
            first = false;
            ss << substance.get_proportion() << " " << expr;
        }
        ss << ")";
        return ss.str();
    }

    Material Material::operator*(const double factor) const {
        SubstanceMap amounts;
        for (const auto& [expr, substance] : parts)
            amounts[expr] = substance.get_proportion() * factor;
        return Material(amounts, normalization(), natural);
    }

    Material Material::operator+(const Material& other) const {
        if (normalization() != other.normalization() || natural != other.natural)
            throw mat::SyntaxException(
                "Incompatible materials",
                "Materials can only be added when their normalization and isotope selection agree.",
                "Use the same normalization mode and natural-abundance setting.",
                __FILE__,
                __LINE__
            );
        SubstanceMap amounts;
        for (const auto& [expr, substance] : parts)
            amounts[expr] += substance.get_proportion();
        for (const auto& [expr, substance] : other.parts)
            amounts[expr] += substance.get_proportion();
        return Material(amounts, normalization(), natural);
    }

    void Material::set_matter(const MatterSpec& spec) {
        Material updated = *this;
        updated.replace_matter_inputs(spec);
        updated.finalize();
        *this = std::move(updated);
    }

} // namespace snt::mat
