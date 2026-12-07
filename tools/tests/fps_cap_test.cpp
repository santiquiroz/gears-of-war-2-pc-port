// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
// Host-side test of FramePacer (no SDK).
#include "gow2_fps_cap.h"

#include <cstdint>
#include <cstdio>
#include <limits>
#include <string_view>
#include <vector>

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

void TestAdaptiveRungs() {
  using rex::glue::AdaptiveRungs;
  Expect(AdaptiveRungs(40, 120.0) == std::vector<int>{40, 30}, "rungs (40, 120) step to 30");
  Expect(AdaptiveRungs(45, 90.0) == std::vector<int>{45, 30}, "rungs (45, 90) step to 30");
  Expect(AdaptiveRungs(30, 60.0) == std::vector<int>{30}, "rungs (30, 60) hold 30");
  Expect(AdaptiveRungs(36, 144.0) == std::vector<int>{36}, "rungs (36, 144) hold 36");
  Expect(AdaptiveRungs(60, 120.0) == std::vector<int>{60, 40, 30}, "rungs (60, 120) step down");
  Expect(AdaptiveRungs(45, 0.0) == std::vector<int>{45, 30}, "rungs (45, unknown) fall back to 30");
  Expect(AdaptiveRungs(50, 120.0) == std::vector<int>{50, 40, 30}, "rungs (50, 120) lead with the cap");
}

void TestAdaptiveSteady() {
  rex::glue::AdaptiveFpsCap adaptive;
  int64_t now = 1000000000LL;
  const int64_t exact = 1000000000LL / 40;
  bool held = true;
  for (const int64_t end = now + 60000000000LL; now < end;) {
    now += exact;
    if (adaptive.Update(now, exact, 40, 120.0) != 40) held = false;
  }
  Expect(held, "steady frames at the cap never step down");
}

void TestAdaptiveStepDown() {
  rex::glue::AdaptiveFpsCap adaptive;
  int64_t now = 1000000000LL;
  const int64_t slow = 1000000000LL / 40 * 13 / 10;
  int cap = 40;
  for (const int64_t end = now + 2500000000LL; now < end;) {
    now += slow;
    cap = adaptive.Update(now, slow, 40, 120.0);
  }
  Expect(cap == 40, "one bad window does not step down");
  for (const int64_t end = now + 6000000000LL; now < end;) {
    now += slow;
    cap = adaptive.Update(now, slow, 40, 120.0);
  }
  Expect(cap == 30, "slow frames step 40 -> 30");
}

void TestAdaptiveSingleBadWindow() {
  rex::glue::AdaptiveFpsCap adaptive;
  int64_t now = 1000000000LL;
  const int64_t slow = 1000000000LL / 40 * 13 / 10;
  const int64_t exact = 1000000000LL / 40;
  bool held = true;
  for (const int64_t end = now + 2000000000LL; now < end;) {
    now += slow;
    if (adaptive.Update(now, slow, 40, 120.0) != 40) held = false;
  }
  for (const int64_t end = now + 8000000000LL; now < end;) {
    now += exact;
    if (adaptive.Update(now, exact, 40, 120.0) != 40) held = false;
  }
  Expect(held, "a single bad window followed by normal frames does not step down");
}

void TestAdaptiveProbeAndBackoff() {
  rex::glue::AdaptiveFpsCap adaptive;
  int64_t now = 1000000000LL;
  const auto period = [](int c) { return 1000000000LL / c; };
  int cap = 40;
  while (cap != 30) {
    const int64_t interval = period(cap) * 13 / 10;
    now += interval;
    cap = adaptive.Update(now, interval, 40, 120.0);
    if (now > 1000000000LL + 30000000000LL) break;
  }
  Expect(cap == 30, "slow frames step 40 -> 30 before the probe test");
  Expect(adaptive.MissedPercent() == 100, "the step down reports 100% late");
  const int64_t stepped_down = now;
  int probed = 30;
  int64_t probe_time = 0;
  while (now < stepped_down + 32000000000LL) {
    now += period(cap);
    cap = adaptive.Update(now, period(cap), 40, 120.0);
    if (cap != 30) {
      probed = cap;
      probe_time = now;
      break;
    }
  }
  Expect(probed == 40, "the cap probes back up to 40");
  Expect(probe_time >= stepped_down + 30000000000LL, "the probe waits the 30 s backoff");
  Expect(probe_time < stepped_down + 31000000000LL, "the probe comes promptly after 30 s");
  int failed = 40;
  int64_t fail_time = 0;
  while (now < probe_time + 11000000000LL) {
    const int64_t interval = period(cap) * 13 / 10;
    now += interval;
    failed = adaptive.Update(now, interval, 40, 120.0);
    if (failed == 30) {
      fail_time = now;
      break;
    }
  }
  Expect(failed == 30, "slow frames fail the probe back to 30");
  Expect(fail_time > probe_time && fail_time <= probe_time + 10000000000LL,
         "the failed probe steps down within 10 s");
  int probed_again = 30;
  int64_t probe2_time = 0;
  while (now < fail_time + 62000000000LL) {
    const int64_t interval = period(cap) * 13 / 10;
    now += interval;
    probed_again = adaptive.Update(now, interval, 40, 120.0);
    if (probed_again == 40) {
      probe2_time = now;
      break;
    }
  }
  Expect(probed_again == 40, "a second probe comes after the doubled backoff");
  Expect(probe2_time >= fail_time + 60000000000LL, "the failed probe doubles the backoff to 60 s");
  Expect(probe2_time < fail_time + 61000000000LL, "the doubled probe comes promptly after 60 s");
}

void TestAdaptiveIgnoresPauses() {
  rex::glue::AdaptiveFpsCap adaptive;
  Expect(adaptive.MissedPercent() == 0, "no finished window reports 0% late");
  int64_t now = 1000000000LL;
  bool held = true;
  for (const int64_t end = now + 10000000000LL; now < end;) {
    now += 300000000LL;
    if (adaptive.Update(now, 300000000LL, 40, 120.0) != 40) held = false;
  }
  Expect(held, "300 ms pauses are ignored");
  Expect(adaptive.MissedPercent() == 0, "ignored pauses leave 0% late");
}

void TestAdaptiveBaseChangeResets() {
  rex::glue::AdaptiveFpsCap adaptive;
  int64_t now = 1000000000LL;
  const int64_t slow = 1000000000LL / 40 * 13 / 10;
  int cap = 40;
  for (const int64_t end = now + 8000000000LL; now < end;) {
    now += slow;
    cap = adaptive.Update(now, slow, 40, 120.0);
  }
  Expect(cap == 30, "setup steps 40 -> 30");
  now += slow;
  Expect(adaptive.Update(now, slow, 60, 120.0) == 60, "a new base cap resets to the top rung");
  now += slow;
  Expect(adaptive.Update(now, slow, 0, 120.0) == 0, "base cap 0 returns 0");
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
  TestAdaptiveRungs();
  TestAdaptiveSteady();
  TestAdaptiveStepDown();
  TestAdaptiveSingleBadWindow();
  TestAdaptiveProbeAndBackoff();
  TestAdaptiveIgnoresPauses();
  TestAdaptiveBaseChangeResets();

  std::printf("fps_cap_test: %d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
