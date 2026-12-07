// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
// Host-side test of the gyro aiming math (no game data, no SDK).
#include "gow2_gyro_math.h"

#include <cmath>
#include <cstdio>
#include <string_view>

int g_checks = 0;
int g_failures = 0;
void Expect(bool ok, std::string_view what) {
  ++g_checks;
  if (ok) return;
  ++g_failures;
  std::printf("FAIL: %.*s\n", int(what.size()), what.data());
}

int main() {
  using rex::glue::gyro::GyroMode;
  using rex::glue::gyro::ParseGyroMode;
  Expect(ParseGyroMode("off") == GyroMode::kOff, "off parses to kOff");
  Expect(ParseGyroMode("aim") == GyroMode::kAim, "aim parses to kAim");
  Expect(ParseGyroMode("always") == GyroMode::kAlways, "always parses to kAlways");
  Expect(ParseGyroMode("") == GyroMode::kOff, "empty parses to kOff");
  Expect(ParseGyroMode("ON") == GyroMode::kOff, "uppercase parses to kOff");
  Expect(ParseGyroMode("Aim") == GyroMode::kOff, "capitalized parses to kOff");
  Expect(ParseGyroMode("gyro") == GyroMode::kOff, "junk parses to kOff");

  using rex::glue::gyro::PhoneRatesOnScreen;
  using rex::glue::gyro::ScreenRotation;
  Expect(PhoneRatesOnScreen(1, 0, 0, ScreenRotation::k0).right == 1, "k0 keeps wx on right");
  Expect(PhoneRatesOnScreen(1, 0, 0, ScreenRotation::k0).up == 0, "k0 keeps wx off up");
  Expect(PhoneRatesOnScreen(1, 0, 0, ScreenRotation::k90).up == 1, "k90 moves wx to up");
  Expect(PhoneRatesOnScreen(1, 0, 0, ScreenRotation::k90).right == 0, "k90 moves wx off right");
  Expect(PhoneRatesOnScreen(1, 0, 0, ScreenRotation::k180).right == -1, "k180 negates wx on right");
  Expect(PhoneRatesOnScreen(1, 0, 0, ScreenRotation::k180).up == 0, "k180 keeps wx off up");
  Expect(PhoneRatesOnScreen(1, 0, 0, ScreenRotation::k270).up == -1, "k270 negates wx on up");
  Expect(PhoneRatesOnScreen(1, 0, 0, ScreenRotation::k270).right == 0, "k270 keeps wx off right");
  Expect(PhoneRatesOnScreen(0, 1, 0, ScreenRotation::k0).up == 1, "k0 keeps wy on up");
  Expect(PhoneRatesOnScreen(0, 1, 0, ScreenRotation::k0).right == 0, "k0 keeps wy off right");
  Expect(PhoneRatesOnScreen(0, 1, 0, ScreenRotation::k90).right == -1, "k90 negates wy on right");
  Expect(PhoneRatesOnScreen(0, 1, 0, ScreenRotation::k90).up == 0, "k90 keeps wy off up");
  Expect(PhoneRatesOnScreen(0, 1, 0, ScreenRotation::k180).up == -1, "k180 negates wy on up");
  Expect(PhoneRatesOnScreen(0, 1, 0, ScreenRotation::k180).right == 0, "k180 keeps wy off right");
  Expect(PhoneRatesOnScreen(0, 1, 0, ScreenRotation::k270).right == 1, "k270 moves wy to right");
  Expect(PhoneRatesOnScreen(0, 1, 0, ScreenRotation::k270).up == 0, "k270 keeps wy off up");

  using rex::glue::gyro::AnglesToLookAxes;
  using rex::glue::gyro::GyroAngles;
  Expect(AnglesToLookAxes({1, 0}, 1.0, false, false).x < 0, "turned left looks left");
  Expect(AnglesToLookAxes({0, 1}, 1.0, false, false).y > 0, "top toward player looks up");
  const auto landscape = PhoneRatesOnScreen(1, 0, 0, ScreenRotation::k90);
  Expect(AnglesToLookAxes({landscape.up, landscape.right}, 1.0, false, false).x < 0,
         "landscape wx=+1 looks left on screen");
  Expect(AnglesToLookAxes({1, 0}, 1.0, true, false).x > 0, "invert_x flips left to right");
  Expect(AnglesToLookAxes({0, 1}, 1.0, false, true).y < 0, "invert_y flips up to down");
  Expect(AnglesToLookAxes({1, 0}, 1.0, true, false).x ==
             -AnglesToLookAxes({1, 0}, 1.0, false, false).x,
         "invert_x negates x only");
  Expect(AnglesToLookAxes({0, 1}, 2.0, false, false).y ==
             2 * AnglesToLookAxes({0, 1}, 1.0, false, false).y,
         "sensitivity doubles the output");

  using rex::glue::gyro::ApplyDeadzone;
  Expect(ApplyDeadzone({0.05, 0.2}, 1.0, 0.1).up == 0, "deadzone drops the slow axis");
  Expect(ApplyDeadzone({0.05, 0.2}, 1.0, 0.1).right == 0.2, "deadzone keeps the fast axis");
  Expect(ApplyDeadzone({0.05, 0.05}, 1.0, 0.1).right == 0, "deadzone drops both slow axes");
  Expect(ApplyDeadzone({0.2, 0.2}, 1.0, 0.1).up == 0.2, "deadzone keeps both fast axes");
  Expect(ApplyDeadzone({0.05, 0.05}, 0.0, 0.1).up == 0.05, "deadzone with dt=0 keeps input");
  Expect(ApplyDeadzone({0.05, 0.05}, -1.0, 0.1).up == 0.05, "deadzone with dt<0 keeps input");

  using rex::glue::gyro::GyroAimActive;
  Expect(!GyroAimActive(GyroMode::kOff, 0), "off is inactive at lt 0");
  Expect(!GyroAimActive(GyroMode::kOff, 255), "off is inactive at lt 255");
  Expect(GyroAimActive(GyroMode::kAlways, 0), "always is active at lt 0");
  Expect(GyroAimActive(GyroMode::kAlways, 255), "always is active at lt 255");
  Expect(!GyroAimActive(GyroMode::kAim, 0), "aim is inactive at lt 0");
  Expect(!GyroAimActive(GyroMode::kAim, 29), "aim is inactive at lt 29");
  Expect(GyroAimActive(GyroMode::kAim, 30), "aim is active at lt 30");
  Expect(GyroAimActive(GyroMode::kAim, 255), "aim is active at lt 255");

  using rex::glue::gyro::ClampTickSeconds;
  Expect(ClampTickSeconds(-1.0) == 0, "negative ticks clamp to 0");
  Expect(ClampTickSeconds(0.0) == 0, "zero ticks stay 0");
  Expect(ClampTickSeconds(0.05) == 0.05, "short ticks pass through");
  Expect(ClampTickSeconds(0.1) == 0.1, "0.1 s ticks pass through");
  Expect(ClampTickSeconds(0.2) == 0.1, "long ticks clamp to 0.1");

  std::printf("gyro_math_test: %d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
