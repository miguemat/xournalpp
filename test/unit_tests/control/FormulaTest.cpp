#include <gtest/gtest.h>

#include "control/aula/Formula.h"

using xoj::aula::formatFormula;

TEST(Formula, chemistry) {
    EXPECT_EQ(formatFormula("H2SO4"), "H₂SO₄");
    EXPECT_EQ(formatFormula("Ca(OH)2"), "Ca(OH)₂");
    EXPECT_EQ(formatFormula("Fe3+"), "Fe³⁺");
    EXPECT_EQ(formatFormula("Na+ + Cl-"), "Na⁺ + Cl⁻");
    EXPECT_EQ(formatFormula("SO4 2-"), "SO₄²⁻");
    EXPECT_EQ(formatFormula("CuSO4*5H2O"), "CuSO₄·5H₂O");
    EXPECT_EQ(formatFormula("2H2 + O2 -> 2H2O"), "2H₂ + O₂ → 2H₂O");
    EXPECT_EQ(formatFormula("N2 + 3H2 <=> 2NH3"), "N₂ + 3H₂ ⇌ 2NH₃");
    EXPECT_EQ(formatFormula("H2O(l)"), "H₂O(l)");
    EXPECT_EQ(formatFormula("C6H12O6"), "C₆H₁₂O₆");
}

TEST(Formula, physicsAndMaths) {
    EXPECT_EQ(formatFormula("x^2 + y^2"), "x² + y²");
    EXPECT_EQ(formatFormula("10^-19"), "10⁻¹⁹");
    EXPECT_EQ(formatFormula("v_0"), "v₀");
    EXPECT_EQ(formatFormula("m/s^2"), "m/s²");
    EXPECT_EQ(formatFormula("a^(n+1)"), "aⁿ⁺¹");
    EXPECT_EQ(formatFormula("x_(i+1)"), "xᵢ₊₁");
    EXPECT_EQ(formatFormula("a != b"), "a ≠ b");
    EXPECT_EQ(formatFormula("x <= 3"), "x ≤ 3");
    EXPECT_EQ(formatFormula("5 +- 0,1"), "5 ± 0,1");
    EXPECT_EQ(formatFormula("a + b"), "a + b");
    EXPECT_EQ(formatFormula("F = m*a"), "F = m·a");
}
