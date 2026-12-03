// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
// Host-side test of FramePacer (no SDK).
#include "gow2_fps_cap.h"

#include <cstdint>
#include <cstdio>
#include <limits>
#include <string_view>

int g_checks = 0;
int g_failures = 0;
void Expect(bool ok, std::string_view what) { ++g_checks; if (ok) return; ++g_failures; std::printf("FAIL: %.*s\n", int(what.size()), what.data()); }

constexpr int64_t kPeriod60 = 16666667;
constexpr int64_t kPeriod30 = 33333334;

void TestFirstFrame() {
  rex::glue::FramePacer p;
  Expect(p.SleepNanos(0, 60) == 0, "first call returns 0");
}

void TestSteadyFrames() {
  rex::glue::FramePacer p;
  int64_t now = 1000000000LL;
  Expect(p.SleepNanos(now, 60) == 0, "steady first returns 0");
  for (int i = 0; i < 5; ++i) {
    const int64_t sleep = p.SleepNanos(now, 60);
    Expect(sleep == kPeriod60, "steady 60fps sleeps a full rounded-up period");
    now += sleep;
    p.RecordFrameStart(now);
  }
}

void TestSlightlyLateFrame() {
  rex::glue::FramePacer p;
  Expect(p.SleepNanos(0, 60) == 0, "late setup returns 0");
  Expect(p.SleepNanos(kPeriod60 + 1000, 60) == 0, "late frame returns 0");
  Expect(p.SleepNanos(kPeriod60 + 1000, 60) == kPeriod60,
         "slightly late frame starts a full new period");
}

void TestExactDeadline() {
  rex::glue::FramePacer p;
  p.SleepNanos(0, 60);
  Expect(p.SleepNanos(kPeriod60, 60) == 0, "exact deadline returns 0");
  Expect(p.SleepNanos(kPeriod60, 60) == kPeriod60,
         "exact deadline starts a full new period");
}

void TestVeryLateFrame() {
  rex::glue::FramePacer p;
  Expect(p.SleepNanos(0, 60) == 0, "resync setup first returns 0");
  Expect(p.SleepNanos(0, 60) == kPeriod60, "resync setup sleeps one period");
  Expect(p.SleepNanos(4 * kPeriod60, 60) == 0, "two periods late returns 0");
  const int64_t sleep = p.SleepNanos(4 * kPeriod60 + 1000, 60);
  Expect(sleep == kPeriod60 - 1000, "resync next sleep follows the late frame");
}

void TestJitterDoesNotCauseCatchUp() {
  rex::glue::FramePacer p;
  int64_t frame_start = 0;
  p.SleepNanos(frame_start, 60);
  constexpr int64_t work_times[] = {
      kPeriod60 + 1000, 1000, 3 * kPeriod60, kPeriod60 - 1, kPeriod60, 0};
  for (const int64_t work : work_times) {
    const int64_t now = frame_start + work;
    const int64_t sleep = p.SleepNanos(now, 60);
    const int64_t expected = work < kPeriod60 ? kPeriod60 - work : 0;
    Expect(sleep == expected, "jitter sleep depends only on the previous frame start");
    const int64_t next_start = now + sleep;
    Expect(next_start - frame_start >= kPeriod60,
           "slow and jittery frames never cause a catch-up interval");
    frame_start = next_start;
    p.RecordFrameStart(frame_start);
  }
}

void TestOversleepStartsANewPeriod() {
  rex::glue::FramePacer p;
  p.SleepNanos(0, 60);
  Expect(p.SleepNanos(1000, 60) == kPeriod60 - 1000,
         "oversleep setup sleeps until deadline");
  const int64_t wake = kPeriod60 + 2000000;
  p.RecordFrameStart(wake);
  Expect(p.SleepNanos(wake + 1000, 60) == kPeriod60 - 1000,
         "OS oversleep cannot shorten the following frame interval");
}

void TestOneFpsAndRounding() {
  rex::glue::FramePacer p;
  p.SleepNanos(0, 1);
  Expect(p.SleepNanos(0, 1) == 1000000000LL, "one fps sleeps a full second");
  p.SleepNanos(0, 144);
  Expect(p.SleepNanos(0, 144) == 6944445, "144 fps period rounds upward");
}

void TestCapChange() {
  rex::glue::FramePacer p;
  Expect(p.SleepNanos(0, 60) == 0, "cap change setup returns 0");
  Expect(p.SleepNanos(0, 60) == kPeriod60, "cap change setup sleeps one period");
  Expect(p.SleepNanos(1000, 30) == 0, "cap change returns 0");
  p.RecordFrameStart(2000);
  Expect(p.SleepNanos(2000, 30) == kPeriod30, "cap change resets deadline and wake period");
}

void TestDisabledCap() {
  rex::glue::FramePacer p;
  Expect(p.SleepNanos(0, 60) == 0, "cap 0 setup returns 0");
  Expect(p.SleepNanos(1000, 0) == 0, "cap 0 returns 0");
  Expect(p.SleepNanos(1000, -5) == 0, "negative cap returns 0");
  p.RecordFrameStart(1500);
  Expect(p.SleepNanos(2000, 60) == 0, "cap 0 forgets the deadline");
  Expect(p.SleepNanos(2000, 60) == kPeriod60, "after cap 0 next sleep is a full period");
}

void TestEffectiveCap() {
  Expect(rex::glue::EffectiveFpsCap(false, 0) == 30, "locked frame rate keeps 30 fps without vsync");
  Expect(rex::glue::EffectiveFpsCap(false, 144) == 30, "locked frame rate ignores the unlocked limit");
  Expect(rex::glue::EffectiveFpsCap(true, 0) == 0, "unlocked with no limit runs free");
  Expect(rex::glue::EffectiveFpsCap(true, 60) == 60, "unlocked uses the chosen limit");
  Expect(rex::glue::CapFromRefreshRate(60.0) == 57, "60 Hz refresh cap is 57 fps");
  Expect(rex::glue::CapFromRefreshRate(144.0) == 141, "144 Hz refresh cap is 141 fps");
  Expect(rex::glue::CapFromRefreshRate(59.94) == 56, "59.94 Hz refresh cap is 56 fps");
  Expect(rex::glue::CapFromRefreshRate(0.0) == 0, "unknown refresh has no cap");
  Expect(rex::glue::EffectiveFpsCap(true, -1, 57) == 57, "unlocked VRR uses the derived refresh cap");
  Expect(rex::glue::EffectiveFpsCap(true, -1, 141, true) == 70,
         "unlocked VRR halves the derived refresh cap with frame generation");
  Expect(rex::glue::EffectiveFpsCap(true, -1, 141, false) == 141,
         "unlocked VRR keeps the derived refresh cap without frame generation");
  Expect(rex::glue::EffectiveFpsCap(false, -1, 141, true) == 30,
         "locked frame rate stays at 30 fps with frame generation");
  Expect(rex::glue::EffectiveFpsCap(true, 90, 141, true) == 90,
         "numeric frame rate cap is not halved with frame generation");
  Expect(rex::glue::EffectiveFpsCap(true, -1, 0) == 0, "unknown VRR refresh leaves FPS uncapped");
  Expect(rex::glue::EffectiveFpsCap(false, -1, 57) == 30, "locked FPS ignores the VRR cap");
}

void TestSnapCapToRefresh() {
  using rex::glue::SnapCapToRefresh;
  const double nan = std::numeric_limits<double>::quiet_NaN();
  Expect(SnapCapToRefresh(45, 120.00001) == 40, "45 fps snaps to 40 at 120 Hz");
  Expect(SnapCapToRefresh(45, 90.0) == 45, "45 fps already divides 90 Hz");
  Expect(SnapCapToRefresh(45, 60.0) == 30, "45 fps snaps to 30 at 60 Hz");
  Expect(SnapCapToRefresh(40, 120.0) == 40, "40 fps already divides 120 Hz");
  Expect(SnapCapToRefresh(30, 120.0) == 30, "30 fps already divides 120 Hz");
  Expect(SnapCapToRefresh(60, 120.0) == 60, "60 fps already divides 120 Hz");
  Expect(SnapCapToRefresh(45, 144.0) == 36, "45 fps snaps to 36 at 144 Hz");
  Expect(SnapCapToRefresh(45, 59.94) == 30, "45 fps snaps to 30 at 59.94 Hz");
  Expect(SnapCapToRefresh(120, 120.0) == 120, "cap at the refresh stays");
  Expect(SnapCapToRefresh(200, 120.0) == 200, "cap above the refresh stays");
  Expect(SnapCapToRefresh(0, 120.0) == 0, "no cap stays uncapped");
  Expect(SnapCapToRefresh(-1, 120.0) == -1, "negative cap stays");
  Expect(SnapCapToRefresh(45, 0.0) == 45, "unknown refresh keeps the cap");
  Expect(SnapCapToRefresh(45, nan) == 45, "NaN refresh keeps the cap");
  Expect(SnapCapToRefresh(45, 10.0) == 45, "tiny refresh keeps the cap");
}

void TestGuestVblankHz() {
  const double nan = std::numeric_limits<double>::quiet_NaN();
  Expect(rex::glue::GuestVblankHz(true, true, 75.0) == 75.0,
         "unlocked VSync uses 75 Hz");
  Expect(rex::glue::GuestVblankHz(true, true, 144.0) == 144.0,
         "unlocked VSync uses 144 Hz");
  Expect(rex::glue::GuestVblankHz(false, true, 144.0) == 0.0,
         "locked frame rate follows the video mode");
  Expect(rex::glue::GuestVblankHz(true, false, 144.0) == 0.0,
         "VSync off follows the video mode");
  Expect(rex::glue::GuestVblankHz(true, true, 0.0) == 0.0,
         "unknown refresh follows the video mode");
  Expect(rex::glue::GuestVblankHz(true, true, 29.9) == 0.0,
         "refresh below 30 Hz follows the video mode");
  Expect(rex::glue::GuestVblankHz(true, true, 1001.0) == 0.0,
         "refresh above 1000 Hz follows the video mode");
  Expect(rex::glue::GuestVblankHz(true, true, nan) == 0.0,
         "NaN refresh follows the video mode");
}

int main() {
  TestEffectiveCap();
  TestSnapCapToRefresh();
  TestGuestVblankHz();
  TestFirstFrame();
  TestSteadyFrames();
  TestSlightlyLateFrame();
  TestExactDeadline();
  TestVeryLateFrame();
  TestJitterDoesNotCauseCatchUp();
  TestOversleepStartsANewPeriod();
  TestOneFpsAndRounding();
  TestCapChange();
  TestDisabledCap();

  std::printf("fps_cap_test: %d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
