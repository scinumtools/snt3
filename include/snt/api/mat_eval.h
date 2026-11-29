#ifndef SNT_API_MAT_EVAL_H
#define SNT_API_MAT_EVAL_H

#include <snt/mat/data.h>
#include <snt/mat/element.h>
#include <snt/mat/matter.h>
#include <snt/mat/settings.h>
#include <string>
#include <utility>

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

    /** Command object for evaluating one element expression. */
    class MATElement {
      public:
        /** Construct a command for one element expression. */
        explicit MATElement(std::string expression) : expression_(std::move(expression)) {}

        /** Select natural isotope abundances or the deterministic default isotope. */
        void argument_natural(bool natural = true);
        /** Replace all optional matter inputs. */
        void argument_matter(const mat::MatterSpec& matter);
        /** Set the reference-unit number density. */
        void argument_number_density(const puq::Quantity& value);
        /** Set the material mass density. */
        void argument_mass_density(const puq::Quantity& value);
        /** Set the material volume. */
        void argument_volume(const puq::Quantity& value);
        /** Set the total material mass. */
        void argument_mass(const puq::Quantity& value);
        /** Evaluate the configured element command. */
        MatElementResult execute() const;

      private:
        std::string expression_;
        bool natural_ = true;
        mat::MatterSpec matter_;
    };

    /** Command object for evaluating one chemical formula. */
    class MATSubstance {
      public:
        /** Construct a command for one chemical formula. */
        explicit MATSubstance(std::string expression) : expression_(std::move(expression)) {}

        /** Select natural isotope abundances or the deterministic default isotope. */
        void argument_natural(bool natural = true);
        /** Replace all optional matter inputs. */
        void argument_matter(const mat::MatterSpec& matter);
        /** Set the reference-unit number density. */
        void argument_number_density(const puq::Quantity& value);
        /** Set the material mass density. */
        void argument_mass_density(const puq::Quantity& value);
        /** Set the material volume. */
        void argument_volume(const puq::Quantity& value);
        /** Set the total material mass. */
        void argument_mass(const puq::Quantity& value);
        /** Evaluate the configured substance command. */
        MatSubstanceResult execute() const;

      private:
        std::string expression_;
        bool natural_ = true;
        mat::MatterSpec matter_;
    };

    /** Command object for evaluating one material mixture. */
    class MATMaterial {
      public:
        /** Construct a command for one material mixture expression. */
        explicit MATMaterial(std::string expression) : expression_(std::move(expression)) {}

        /** Select natural isotope abundances or the deterministic default isotope. */
        void argument_natural(bool natural = true);
        /** Set the component normalization mode by name. */
        void argument_normalization(const std::string& normalization);
        /** Set the component normalization mode. */
        void argument_normalization(mat::Norm normalization);
        /** Replace all optional matter inputs. */
        void argument_matter(const mat::MatterSpec& matter);
        /** Set the reference-unit number density. */
        void argument_number_density(const puq::Quantity& value);
        /** Set the material mass density. */
        void argument_mass_density(const puq::Quantity& value);
        /** Set the material volume. */
        void argument_volume(const puq::Quantity& value);
        /** Set the total material mass. */
        void argument_mass(const puq::Quantity& value);
        /** Evaluate the configured material command. */
        MatMaterialResult execute() const;

      private:
        std::string expression_;
        bool natural_ = true;
        mat::Norm normalization_ = mat::Norm::NUMBER_FRACTION;
        mat::MatterSpec matter_;
    };

} // namespace snt::api

#endif // SNT_API_MAT_EVAL_H
