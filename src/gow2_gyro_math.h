// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
// Gyro aiming math shared with host tests: no SDL or runtime includes.
#pragma once

#include <cmath>
#include <cstdint>
#include <string_view>

namespace rex::glue::gyro {

enum class GyroMode { kOff, kAim, kAlways };

inline GyroMode ParseGyroMode(std::string_view text) {
  if (text == "aim") return GyroMode::kAim;
  if (text == "always") return GyroMode::kAlways;
  return GyroMode::kOff;
}

enum class ScreenRotation { k0, k90, k180, k270 };

struct ScreenRates {
  double up = 0;
  double right = 0;
};

inline ScreenRates PhoneRatesOnScreen(double wx, double wy, double wz, ScreenRotation r) {
  (void)wz;
  switch (r) {
    case ScreenRotation::k90:
      return {wx, -wy};
    case ScreenRotation::k180:
      return {-wy, -wx};
    case ScreenRotation::k270:
      return {-wx, wy};
    case ScreenRotation::k0:
    default:
      return {wy, wx};
  }
}

struct GyroAngles {
  double up = 0;
  double right = 0;
};

inline GyroAngles ApplyDeadzone(GyroAngles a, double dt, double deadzone_rad_s) {
  if (dt <= 0) return a;
  const double limit = deadzone_rad_s * dt;
  if (std::fabs(a.up) < limit) a.up = 0;
  if (std::fabs(a.right) < limit) a.right = 0;
  return a;
}

struct LookAxes {
  double x = 0;
  double y = 0;
};

// Measured with gow2_gyro_test_yaw_deg: 40 yaw units (65536 a turn) per count at hip fire, linear, so
// 65536 / (2 pi) / 40 makes sensitivity 1 turn the camera as far as the device turned.
constexpr double kCountsPerRadian = 260.8;

inline LookAxes AnglesToLookAxes(GyroAngles a, double sensitivity, bool invert_x, bool invert_y) {
  LookAxes out{-a.up * kCountsPerRadian * sensitivity, a.right * kCountsPerRadian * sensitivity};
  if (invert_x) out.x = -out.x;
  if (invert_y) out.y = -out.y;
  return out;
}

constexpr uint8_t kAimTriggerThreshold = 30;

inline bool GyroAimActive(GyroMode mode, uint8_t left_trigger) {
  switch (mode) {
    case GyroMode::kAim:
      return left_trigger >= kAimTriggerThreshold;
    case GyroMode::kAlways:
      return true;
    case GyroMode::kOff:
    default:
      return false;
  }
}

inline double ClampTickSeconds(double dt) {
  if (dt < 0) return 0;
  if (dt > 0.1) return 0.1;
  return dt;
}

}  // namespace rex::glue::gyro
