#include "pch_tests.h"

#include <snt/mat/solvers/substance_solver.h>

using namespace snt;

TEST(SubstanceSolver, Preprocess) {

    mat::SubstanceSolver solver;

    // implicit multiplication and addition
    EXPECT_EQ(solver.preprocess("C2B4"), "C * 2 + B * 4");
    EXPECT_EQ(solver.preprocess("C2 B4"), "C * 2 + B * 4");

    // isotopes and charge states
    EXPECT_EQ(solver.preprocess("C{13+2}B{11}H{-}2"), "C{13+2} + B{11} + H{-} * 2");

    // parentheses
    EXPECT_EQ(solver.preprocess("(CB2)2"), "(C + B * 2) * 2");
    EXPECT_EQ(solver.preprocess("((CB2)2Al)3"), "((C + B * 2) * 2 + Al) * 3");
    EXPECT_EQ(solver.preprocess("C{13+2}(B{11}Li2)4 H{-}2 O{+3}"), "C{13+2} + (B{11} + Li * 2) * 4 + H{-} * 2 + O{+3}");
    EXPECT_EQ(solver.preprocess("Mg(NO3)2"), "Mg + (N + O * 3) * 2");

    // preprocessed expressions are constant
    EXPECT_EQ(solver.preprocess("(C + B * 2) * 2"), "(C + B * 2) * 2");
    EXPECT_EQ(solver.preprocess("C{13+2} + (B{11} + Li * 2)4"), "C{13+2} + (B{11} + Li * 2) * 4");
}

TEST(SubstanceSolver, Solver) {

    mat::SubstanceSolver solver;

    EXPECT_EQ(solver.eval("C"), mat::ElementMap({{"C", 1}}));
    EXPECT_EQ(solver.eval("C{13}2"), mat::ElementMap({{"C{13}", 2}}));
    EXPECT_EQ(solver.eval("C2Be3"), mat::ElementMap({{"C", 2}, {"Be", 3}}));
    EXPECT_EQ(solver.eval("Mg(NO3)2"), mat::ElementMap({{"Mg", 1}, {"N", 2}, {"O", 6}}));
    EXPECT_EQ(solver.eval("C{12-2}"), mat::ElementMap({{"C{12-2}", 1}}));
    EXPECT_EQ(solver.eval("O{+2}"), mat::ElementMap({{"O{+2}", 1}}));
}
