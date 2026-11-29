#include <snt/api/mat_eval.h>
#include <snt/mat/element.h>
#include <snt/mat/material.h>
#include <snt/mat/substance.h>

namespace snt::api {

    MatElementResult evaluate_mat_element(
        const std::string& expression, const bool natural, const mat::MatterSpec& matter
    ) {
        const mat::Element element(expression, 1, natural, matter);
        const mat::ElementData data = element.data();
        return {data, element.data_matter()};
    }

    MatSubstanceResult evaluate_mat_substance(
        const std::string& expression, const bool natural, const mat::MatterSpec& matter
    ) {
        const mat::Substance substance(expression, 1.0, natural, matter);
        return {substance.formula(), substance.data_composite(), substance.data_matter()};
    }

    MatMaterialResult evaluate_mat_material(
        const std::string& expression,
        const std::string& normalization,
        const bool natural,
        const mat::MatterSpec& matter
    ) {
        const mat::Material material(expression, mat::norm_from_string(normalization), natural, matter);
        return {
            material.get_expression(),
            material.normalization(),
            material.get_reference_count(),
            material.data_composite(),
            material.data_matter(),
        };
    }

} // namespace snt::api
