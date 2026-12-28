// gow2 - ReXGlue Recompiled Project
//
// Mouse look in turrets and vehicles: the plan lives in
// gow2_mouse_turrets_plan.h, the guest wiring here.
#pragma once

#include <cstdint>

namespace rex::glue::mouse_turrets {

// Runs on the game thread before the mouse counts go in; returns what to multiply them by.
double PrepareMouseLook(uint8_t* base, uint32_t client, bool mouse_last);

}  // namespace rex::glue::mouse_turrets
