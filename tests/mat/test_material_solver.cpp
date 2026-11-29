#include "pch_tests.h"

#include <snt/mat/exceptions.h>
#include <snt/mat/solvers/material_solver.h>

using namespace snt;

TEST(MaterialSolver, Preprocess) {

    mat::MaterialSolver solver;
    EXPECT_EQ(solver.preprocess("1.0 <H2O>"), "1.0 * <H2O>");
    EXPECT_EQ(solver.preprocess("0.5 <H2O> 0.5 <NaCl>"), "0.5 * <H2O> + 0.5 * <NaCl>");
    EXPECT_EQ(solver.preprocess("<H2O>"), "<H2O>");
    EXPECT_EQ(solver.preprocess("<H2O> <NaCl>"), "<H2O> + <NaCl>");
    EXPECT_EQ(solver.preprocess("1e-3 <Ar> + 0.999 <N2>"), "1e-3 * <Ar> + 0.999 * <N2>");

    EXPECT_THROW(solver.preprocess(""), mat::SyntaxException);
    EXPECT_THROW(solver.preprocess("<H2O"), mat::SyntaxException);
    EXPECT_THROW(solver.preprocess("<H2O> <>"), mat::SyntaxException);
    EXPECT_THROW(solver.preprocess("0.2 H2O"), mat::SyntaxException);
}

TEST(MaterialSolver, Eval) {

    mat::MaterialSolver solver;
    EXPECT_EQ(solver.eval("<H2O>"), mat::SubstanceMap({{"H2O", 1.0}}));
    EXPECT_EQ(solver.eval("0.5 <H2O>"), mat::SubstanceMap({{"H2O", 0.5}}));
    EXPECT_EQ(solver.eval("0.2 <H2O> 0.8 <NaCl>"), mat::SubstanceMap({{"H2O", 0.2}, {"NaCl", 0.8}}));
    EXPECT_EQ(
        solver.eval("0.7808 <N2> 0.2095 <O2> 0.0093 <Ar> 0.0004 <CO2>"),
        mat::SubstanceMap({{"N2", 0.7808}, {"O2", 0.2095}, {"Ar", 0.0093}, {"CO2", 0.0004}})
    );

    EXPECT_THROW(solver.eval("0.5"), mat::SyntaxException);
    EXPECT_THROW(solver.eval("0 <H2O>"), mat::SyntaxException);
}
