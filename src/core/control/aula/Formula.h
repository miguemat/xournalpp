/*
 * Xournal++
 *
 * Quick typing of chemical and physical formulas without LaTeX:
 *   H2SO4 → H₂SO₄      Fe3+ → Fe³⁺      SO4 2- → SO₄²⁻      CuSO4*5H2O → CuSO₄·5H₂O
 *   2H2 + O2 -> 2H2O → 2H₂ + O₂ → 2H₂O      N2 + 3H2 <=> 2NH3 → N₂ + 3H₂ ⇌ 2NH₃
 *   x^2 → x²    10^-19 → 10⁻¹⁹    v_0 → v₀    m/s^2 → m/s²    a^(n+1) → aⁿ⁺¹
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <string>  // for string

namespace xoj::aula {

/// Convert the typed text into a formula with subscripts, superscripts and arrows (UTF-8)
auto formatFormula(const std::string& text) -> std::string;

/// Superscript / subscript of a single character, or "" if there is none
auto superscriptOf(char c) -> std::string;
auto subscriptOf(char c) -> std::string;

}  // namespace xoj::aula
