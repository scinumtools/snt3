#ifndef MAT_SUBSTANCE_SOLVER_H
#define MAT_SUBSTANCE_SOLVER_H

#include <cstdint>
#include <snt/exs/solver.h>
#include <snt/mat/element.h>
#include <snt/mat/solvers/substance_atom.h>

namespace snt::mat {

    class Substance;

    /**
     * This class solves substance expressions
     */
    class SubstanceSolver {

        /**
         * Parser state flags
         */
        enum class ParserState : std::uint8_t { START, ELEMENT, STATE, PARTICLE, COUNT, END, OPERATION, ERROR };

      public:
        static exs::Solver<SubstanceAtom> solver; ///< Pointer to the EXS solver object

        /**
         * Constructor of this class
         */
        SubstanceSolver() = default;

        /**
         * Preprocess expression for the solver
         *
         * @param expr Substance expression
         */
        std::string preprocess(const std::string& expr);

        /**
         * Solve expression using expression solver
         *
         * @param expr Substance expression
         * @return Map of elements and their proportions
         */
        ElementMap eval(const std::string& expr);
    };

} // namespace snt::mat

#endif // MAT_SUBSTANCE_SOLVER_H
