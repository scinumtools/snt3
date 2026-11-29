#ifndef SNT_API_MAT_EVAL_H
#define SNT_API_MAT_EVAL_H

#include <snt/mat/data.h>
#include <snt/mat/element.h>
#include <snt/mat/matter.h>
#include <snt/mat/settings.h>
#include <string>

namespace snt::api {

    /** Element facts and optional matter values returned by the MAT facade. */
    struct MatElementResult {
        mat::ElementData element; ///< Element composition and physical facts
        mat::MatterData matter;   ///< Matter values for one atom or particle
    };

    /** Formula composition and optional matter values returned by the MAT facade. */
    struct MatSubstanceResult {
        std::string formula;          ///< Formula expression
        mat::CompositeData composite; ///< Formula composition
        mat::MatterData matter;       ///< Formula matter values
    };

    /** Mixture composition and optional matter values returned by the MAT facade. */
    struct MatMaterialResult {
        std::string expression;       ///< Source material expression
        mat::Norm normalization;      ///< Material normalization mode
        double reference_count = 0.0; ///< Species count in one reference batch
        mat::CompositeData composite; ///< Mixture composition
        mat::MatterData matter;       ///< Mixture matter values
    };

    /** Evaluate one element expression through the MAT library. */
    MatElementResult evaluate_mat_element(
        const std::string& expression, bool natural = true, const mat::MatterSpec& matter = {}
    );

    /** Evaluate one substance formula through the MAT library. */
    MatSubstanceResult evaluate_mat_substance(
        const std::string& expression, bool natural = true, const mat::MatterSpec& matter = {}
    );

    /** Evaluate one material expression through the MAT library. */
    MatMaterialResult evaluate_mat_material(
        const std::string& expression,
        const std::string& normalization,
        bool natural = true,
        const mat::MatterSpec& matter = {}
    );

} // namespace snt::api

#endif // SNT_API_MAT_EVAL_H
