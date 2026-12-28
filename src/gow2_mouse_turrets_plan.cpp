// gow2 - ReXGlue Recompiled Project
//
// Pure mouse-turret planner, host-side and game-agnostic.
#include "gow2_mouse_turrets_plan.h"

#include <cmath>

namespace rex::glue::mouse_turrets {

bool ConsoleClampWanted(bool mouse_last, bool console_turning) {
  return !mouse_last || console_turning;
}

bool RateUsable(float turret_rate) {
  return std::isfinite(turret_rate) && turret_rate >= 0.05f && turret_rate < 1.0f;
}

double CountsScale(bool mouse_last, float turret_rate) {
  if (!mouse_last) return 1.0;
  if (!RateUsable(turret_rate)) return 1.0;
  return 1.0 / double(turret_rate);
}

std::optional<float> FlipSeconds(bool mouse_last, float current) {
  // Exact compare on purpose: any other value means this is not the flip field.
  if (mouse_last && current == kPadFlipSeconds) return kMouseFlipSeconds;
  if (!mouse_last && current == kMouseFlipSeconds) return kPadFlipSeconds;
  return std::nullopt;
}

}  // namespace rex::glue::mouse_turrets
