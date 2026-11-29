#include <snt/api/mat_eval.h>
#include <snt/api/exceptions.h>
#include <snt/mat/element.h>
#include <snt/mat/material.h>
#include <snt/mat/substance.h>

namespace snt::api {

    void MATElement::argument_natural(const bool natural) {
        natural_ = natural;
    }

    void MATElement::argument_matter(const mat::MatterSpec& matter) {
        matter_ = matter;
    }

    void MATElement::argument_number_density(const puq::Quantity& value) {
        matter_.number_density = value;
    }

    void MATElement::argument_mass_density(const puq::Quantity& value) {
        matter_.mass_density = value;
    }

    void MATElement::argument_volume(const puq::Quantity& value) {
        matter_.volume = value;
    }

    void MATElement::argument_mass(const puq::Quantity& value) {
        matter_.mass = value;
    }

    MatElementResult MATElement::execute() const {
        const mat::Element element(expression_, 1, natural_, matter_);
        const mat::ElementData data = element.data();
        return {data, element.data_matter()};
    }

    void MATSubstance::argument_natural(const bool natural) {
        natural_ = natural;
    }

    void MATSubstance::argument_matter(const mat::MatterSpec& matter) {
        matter_ = matter;
    }

    void MATSubstance::argument_number_density(const puq::Quantity& value) {
        matter_.number_density = value;
    }

    void MATSubstance::argument_mass_density(const puq::Quantity& value) {
        matter_.mass_density = value;
    }

    void MATSubstance::argument_volume(const puq::Quantity& value) {
        matter_.volume = value;
    }

    void MATSubstance::argument_mass(const puq::Quantity& value) {
        matter_.mass = value;
    }

    MatSubstanceResult MATSubstance::execute() const {
        const mat::Substance substance(expression_, 1.0, natural_, matter_);
        return {substance.formula(), substance.data_composite(), substance.data_matter()};
    }

    void MATMaterial::argument_natural(const bool natural) {
        natural_ = natural;
    }

    void MATMaterial::argument_normalization(const std::string& normalization) {
        try {
            normalization_ = mat::norm_from_string(normalization);
        } catch (const core::Exception&) {
            throw api::ArgumentException(
                "Unknown material normalization",
                "The normalization mode `" + normalization + "` is not supported.",
                "Use `number`, `number_fraction`, or `mass_fraction`.",
                __FILE__,
                __LINE__
            );
        }
    }

    void MATMaterial::argument_normalization(const mat::Norm normalization) {
        normalization_ = normalization;
    }

    void MATMaterial::argument_matter(const mat::MatterSpec& matter) {
        matter_ = matter;
    }

    void MATMaterial::argument_number_density(const puq::Quantity& value) {
        matter_.number_density = value;
    }

    void MATMaterial::argument_mass_density(const puq::Quantity& value) {
        matter_.mass_density = value;
    }

    void MATMaterial::argument_volume(const puq::Quantity& value) {
        matter_.volume = value;
    }

    void MATMaterial::argument_mass(const puq::Quantity& value) {
        matter_.mass = value;
    }

    MatMaterialResult MATMaterial::execute() const {
        const mat::Material material(expression_, normalization_, natural_, matter_);
        return {
            material.get_expression(),
            material.normalization(),
            material.get_reference_count(),
            material.data_composite(),
            material.data_matter(),
        };
    }

} // namespace snt::api
