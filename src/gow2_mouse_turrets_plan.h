// gow2 - ReXGlue Recompiled Project
//
// Pure mouse-turret planner: no guest reads, so host tests cover it.
#pragma once

#include <optional>

namespace rex::glue::mouse_turrets {

constexpr float kPadFlipSeconds = 0.2f;
constexpr float kMouseFlipSeconds = 0.08f;

bool ConsoleClampWanted(bool mouse_last, bool console_turning);
double CountsScale(bool mouse_last, float turret_rate);
std::optional<float> FlipSeconds(bool mouse_last, float current);

}  // namespace rex::glue::mouse_turrets
