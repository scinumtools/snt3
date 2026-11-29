#ifndef MAT_PART_H
#define MAT_PART_H

#include <cmath>
#include <optional>
#include <snt/mat/exceptions.h>
#include <snt/puq/quantity.h>
#include <stdexcept>
#include <string>

namespace snt::mat {

    /**
     * A part is an individual substance or part that combines with others to form a larger whole
     *
     * @tparam PROPORTION proportion coefficient type (double or integer)
     */
    template <typename PROPORTION> class Part {
      private:
        PROPORTION proportion;                        ///< Proportion of a component in a composite
        std::string expression;                       ///< String representation of a part
        std::optional<puq::Quantity> component_mass_; ///< Mass of one part
      protected:
        /**
         * Create a part
         *
         * @param prop Proportion of this part in a Composite
         * @param expr String representation of a part
         */
        Part(PROPORTION prop, const std::string& expr = "") : proportion{}, expression(expr) { set_proportion(prop); };

        /** Assign a validated component amount internally. */
        void set_proportion(PROPORTION value) {
            if (!std::isfinite(static_cast<double>(value)) || value < PROPORTION{})
                throw mat::SyntaxException(
                    "Invalid component proportion",
                    "A component amount must be finite and non-negative.",
                    "Supply a finite, non-negative amount.",
                    __FILE__,
                    __LINE__
                );
            proportion = value;
        }
        void set_expression(const std::string& value) { expression = value; }
        void set_component_mass(const puq::Quantity& mass) { component_mass_ = mass; }

      public:
        /** Return the component amount used by the containing composite. */
        PROPORTION get_proportion() const { return proportion; };
        /** Return the source expression of this part. */
        const std::string& get_expression() const { return expression; };
        /** Return whether a component mass has been assigned. */
        bool has_component_mass() const { return component_mass_.has_value(); };
        /** Return an independent mass snapshot, or throw when it has not been assigned. */
        puq::Quantity get_component_mass() const;
    };

    template <typename PROPORTION> puq::Quantity Part<PROPORTION>::get_component_mass() const {
        if (!component_mass_)
            throw std::logic_error("MAT part mass has not been initialized");
        return *component_mass_;
    }

} // namespace snt::mat

#endif // MAT_PART_H
