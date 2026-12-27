// Tests for the mouse turret planner (src/gow2_mouse_turrets_plan.cpp): pure host-side logic.
#include "gow2_mouse_turrets_plan.h"

#include <cmath>
#include <cstdio>
#include <limits>
#include <string_view>

namespace {

using rex::glue::mouse_turrets::ConsoleClampWanted;
using rex::glue::mouse_turrets::CountsScale;
using rex::glue::mouse_turrets::FlipSeconds;
using rex::glue::mouse_turrets::kMouseFlipSeconds;
using rex::glue::mouse_turrets::kPadFlipSeconds;

int g_checks = 0;
int g_failures = 0;

void Expect(bool ok, std::string_view what) {
  ++g_checks;
  if (ok) return;
  ++g_failures;
  std::printf("FAIL: %.*s\n", int(what.size()), what.data());
}

void TestConsoleClampWanted() {
  Expect(ConsoleClampWanted(false, false), "pad without console turn wants the clamp");
  Expect(ConsoleClampWanted(false, true), "pad with console turn wants the clamp");
  Expect(!ConsoleClampWanted(true, false), "mouse without console turn drops the clamp");
  Expect(ConsoleClampWanted(true, true), "mouse with console turn wants the clamp");
}

void TestCountsScale() {
  Expect(std::fabs(CountsScale(true, 0.3f) - 1.0 / 0.3) < 1e-6, "0.3 rate scales by 1/0.3");
  Expect(std::fabs(CountsScale(true, 0.45f) - 1.0 / 0.45) < 1e-6, "0.45 rate scales by 1/0.45");
  Expect(CountsScale(false, 0.3f) == 1.0, "pad input keeps scale 1");
  Expect(CountsScale(true, 0.0f) == 1.0, "zero rate keeps scale 1");
  Expect(CountsScale(true, 1.0f) == 1.0, "rate 1 keeps scale 1");
  Expect(CountsScale(true, std::numeric_limits<float>::quiet_NaN()) == 1.0, "NaN rate keeps scale 1");
  Expect(CountsScale(true, -0.3f) == 1.0, "negative rate keeps scale 1");
}

void TestFlipSeconds() {
  Expect(FlipSeconds(true, kPadFlipSeconds).value_or(-1.0f) == kMouseFlipSeconds,
         "mouse flips the pad delay to the mouse delay");
  Expect(FlipSeconds(false, kMouseFlipSeconds).value_or(-1.0f) == kPadFlipSeconds,
         "pad flips the mouse delay back to the pad delay");
  Expect(!FlipSeconds(false, kPadFlipSeconds).has_value(), "pad keeps the pad delay");
  Expect(!FlipSeconds(true, 0.5f).has_value(), "mouse keeps an unrelated delay");
  Expect(!FlipSeconds(false, 0.5f).has_value(), "pad keeps an unrelated delay");
  Expect(!FlipSeconds(true, kMouseFlipSeconds).has_value(), "mouse keeps the mouse delay");
}

}  // namespace

int main() {
  TestConsoleClampWanted();
  TestCountsScale();
  TestFlipSeconds();
  std::printf("mouse_turrets_test: %d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
