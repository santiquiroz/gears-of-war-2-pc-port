// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
// Gyro aiming input: gamepad and (on Android) phone gyroscope look. See gow2_gyro.cpp.
#pragma once

#include <cstdint>

#include "gow2_gyro_math.h"

namespace rex::glue {

void InitGyro();
gyro::LookAxes TakeGyroLookAxes(double delta_time, const uint8_t* base);

}  // namespace rex::glue
