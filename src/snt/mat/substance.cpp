#include <iomanip>
#include <snt/mat/detail/count.h>
#include <snt/mat/exceptions.h>
#include <snt/mat/substance.h>
#include <sstream>

namespace snt::mat {

    Substance::Substance() : Set<Element, int>(), Part<double>(1.0), Matter() {
        finalize();
    }

    Substance::Substance(const double num) : Set<Element, int>(), Part<double>(num), Matter() {
        finalize();
    }

    Substance::Substance(const ElementMap& comp, const double prop, const bool nat, const MatterSpec& matter)
        : Set<Element, int>(comp, nat, formula_from_map(comp), Norm::NUMBER),
          Part<double>(prop, formula_from_map(comp)), Matter(matter) {
        finalize();
    }

    Substance::Substance(
        const std::initializer_list<ElementMap::value_type> comp,
        const double prop,
        const bool nat,
        const MatterSpec& matter
    )
        : Substance(ElementMap(comp), prop, nat, matter) {}

    Substance::Substance(const std::string& expr, const double prop, const bool nat, const MatterSpec& matter)
        : Set<Element, int>(SubstanceSolver().eval(expr), nat, expr, Norm::NUMBER), Part<double>(prop, expr),
          Matter(matter) {
        finalize();
    }

    void Substance::finalize() {
        set_component_mass(Set<Element, int>::composite_mass);
        const double reference_count = parts.empty() ? 1.0 : Set<Element, int>::reference_count;
        renormalize_matter(Set<Element, int>::composite_mass, reference_count);
    }

    std::string Substance::formula_from_map(const ElementMap& comp) {
        std::stringstream ss;
        for (const auto& [expr, count] : comp) {
            if (count < 0)
                throw mat::SyntaxException(
                    "Negative atom count",
                    "The element `" + expr + "` has a negative atom count.",
                    "Use zero or a positive atom count.",
                    __FILE__,
                    __LINE__
                );
            if (count == 0)
                continue;
            ss << expr;
            if (count != 1)
                ss << count;
        }
        return ss.str();
    }

    void Substance::add(const std::string& expr, const int prop) {
        Substance updated = *this;
        updated.Set<Element, int>::add(expr, prop);
        ElementMap comp;
        for (const auto& [name, element] : updated.parts)
            comp[name] = element.get_proportion();
        const std::string formula = formula_from_map(comp);
        updated.Set<Element, int>::expression = formula;
        updated.Part<double>::set_expression(formula);
        updated.finalize();
        *this = std::move(updated);
    }

    double Substance::protons() const {
        double value = 0;
        for (const auto& [expr, element] : parts)
            value += static_cast<double>(element.get_proportion()) * element.protons();
        return value;
    }

    double Substance::neutrons() const {
        double value = 0;
        for (const auto& [expr, element] : parts)
            value += static_cast<double>(element.get_proportion()) * element.neutrons();
        return value;
    }

    double Substance::electrons() const {
        double value = 0;
        for (const auto& [expr, element] : parts)
            value += static_cast<double>(element.get_proportion()) * element.electrons();
        return value;
    }

    std::string Substance::to_string() const {
        if (parts.empty())
            return "Substance()";
        const CompositeData data = data_composite();
        std::stringstream ss;
        ss << "Substance(mass=" << data.sum.mass.to_string();
        ss << " Z=" << std::setprecision(6) << data.sum.protons;
        ss << " N=" << std::setprecision(6) << data.sum.neutrons;
        ss << " e=" << std::setprecision(6) << data.sum.electrons << ")";
        return ss.str();
    }

    Substance Substance::operator*(const double factor) const {
        Substance result = *this;
        result.set_proportion(get_proportion() * factor);
        return result;
    }

    Substance Substance::operator+(const Substance& other) const {
        if (Set<Element, int>::natural != other.Set<Element, int>::natural)
            throw mat::SyntaxException(
                "Incompatible substances",
                "Substances can only be added when their isotope selection settings agree.",
                "Use the same natural-abundance setting for both substances.",
                __FILE__,
                __LINE__
            );
        ElementMap merged;
        for (const auto& [expr, element] : parts)
            merged[expr] = detail::add_count(merged[expr], element.get_proportion());
        for (const auto& [expr, element] : other.parts)
            merged[expr] = detail::add_count(merged[expr], element.get_proportion());
        return Substance(merged, 1.0, Set<Element, int>::natural);
    }

    void Substance::set_matter(const MatterSpec& spec) {
        Substance updated = *this;
        updated.replace_matter_inputs(spec);
        updated.finalize();
        *this = std::move(updated);
    }

} // namespace snt::mat
