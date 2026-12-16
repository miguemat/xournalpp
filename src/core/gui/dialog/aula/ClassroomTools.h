/*
 * Xournal++
 *
 * Small tools for the classroom, in floating windows that stay above the page:
 * a countdown timer / stopwatch, a random student picker and dice.
 *
 * @license GNU GPLv2 or later
 */

#pragma once

#include <gtk/gtk.h>

class Control;

namespace xoj::aula {

/// Countdown timer (with sound and flashing at the end) and stopwatch
void showTimer(Control* ctrl);
/// Picks a student at random from a list, without repeating until everybody has been chosen
void showStudentPicker(Control* ctrl);
/// Rolls 1 to 6 dice of 4, 6, 8, 10, 12 or 20 faces
void showDice(Control* ctrl);

}  // namespace xoj::aula
