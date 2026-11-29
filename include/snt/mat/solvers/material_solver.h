#ifndef MAT_MATERIAL_SOLVER_H
#define MAT_MATERIAL_SOLVER_H

#include <snt/exs/solver.h>
#include <snt/mat/solvers/material_atom.h>

namespace snt::mat {

    /**
     * This class solves material expressions
     */
    class MaterialSolver {
      public:
        static exs::Solver<MaterialAtom> solver; ///< EXS solver for material expressions

        /**
         * Constructor of this class
         */
        MaterialSolver() = default;

        /** Convert a material expression to the EXS operator syntax. */
        std::string preprocess(const std::string& expr);

        /** Evaluate a material expression into substance amounts. */
        SubstanceMap eval(const std::string& expr);
    };

} // namespace snt::mat

#endif // MAT_MATERIAL_SOLVER_H
