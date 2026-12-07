// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
// Frame-rate limiter pacing state (pure, no SDK).
#pragma once

#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace rex::glue {

// The retail game runs at 30 fps; its own cap rests on the guest vblank, which vsync = false
// removes, so with the frame rate locked the limiter keeps 30 fps itself.
inline constexpr int kLockedFps = 30;

inline double GuestVblankHz(bool unlocked, bool vsync, double display_hz) {
  if (unlocked && vsync && std::isfinite(display_hz) &&
      display_hz >= 30.0 && display_hz <= 1000.0)
    return display_hz;
  return 0.0;
}

inline int CapFromRefreshRate(double refresh_hz) {
  if (!std::isfinite(refresh_hz) || refresh_hz <= 3.0) return 0;
  return static_cast<int>(std::floor(refresh_hz)) - 3;
}

inline int SnapCapToRefresh(int cap, double refresh_hz) {
  if (cap <= 0 || !std::isfinite(refresh_hz) || refresh_hz < 20.0) return cap;
  const int refresh = static_cast<int>(std::lround(refresh_hz));
  if (cap >= refresh) return cap;
  const int vblanks = (refresh + cap - 1) / cap;
  return refresh / vblanks;
}

inline constexpr int EffectiveFpsCap(bool unlocked, int unlocked_cap, int refresh_cap = 0,
                                     bool frame_generation = false) {
  if (!unlocked) return kLockedFps;
  if (unlocked_cap != -1) return unlocked_cap;
  return frame_generation ? refresh_cap / 2 : refresh_cap;
}

// Rates the adaptive limiter may rest on: the base cap followed by every lower
// rate that divides the display refresh (never below kLockedFps), so each step
// down keeps even pacing. When the base cap itself divides the refresh it heads
// the list; otherwise it is prepended. Unknown refresh degrades to {cap, 30}.
inline std::vector<int> AdaptiveRungs(int cap, double refresh_hz) {
  if (cap <= kLockedFps) return {cap};
  if (std::isfinite(refresh_hz) && refresh_hz >= 20.0) {
    const int refresh = static_cast<int>(std::lround(refresh_hz));
    std::vector<int> rungs;
    int last = 0;
    for (int k = (refresh + cap - 1) / cap;; ++k) {
      const int rung = refresh / k;
      if (rung < kLockedFps) break;
      if (rung == last) continue;
      last = rung;
      rungs.push_back(rung);
    }
    if (rungs.empty() || rungs.front() != cap) rungs.insert(rungs.begin(), cap);
    return rungs;
  }
  return {cap, kLockedFps};
}

// Steps the frame rate limit down through AdaptiveRungs while the current cap
// cannot be held, and probes back up when the dip may be over. Pure logic over
// caller-supplied timestamps; the caller owns the clock and the refresh query.
class AdaptiveFpsCap {
 public:
  // A window covers 2 s of frame end times; a frame misses when it overruns
  // its period by 15 %. A window with at least 10 frames is bad when over 25 %
  // miss; 3 bad windows in a row step one rung down. Samples of 0 or over
  // 250 ms are loads or pauses, not frames. After a step down the next probe
  // up waits the backoff (30 s); a step down within 10 s of a probe doubles it
  // (max 240 s); holding a probed rung 20 s resets it to 30 s.
  static constexpr int64_t kWindowNanos = 2000000000LL;
  static constexpr double kMissFactor = 1.15;
  static constexpr double kBadWindowRatio = 0.25;
  static constexpr int kMinWindowFrames = 10;
  static constexpr int kBadWindowsToStepDown = 3;
  static constexpr int64_t kIgnoreSampleNanos = 250000000LL;
  static constexpr int64_t kInitialBackoffNanos = 30000000000LL;
  static constexpr int64_t kMaxBackoffNanos = 240000000000LL;
  static constexpr int64_t kProbeFailNanos = 10000000000LL;
  static constexpr int64_t kProbeHoldResetNanos = 20000000000LL;

  int Update(int64_t now_ns, int64_t frame_interval_ns, int base_cap, double refresh_hz) {
    if (base_cap <= 0) {
      Reset(base_cap, RoundedRefresh(refresh_hz), AdaptiveRungs(base_cap, refresh_hz));
      return base_cap;
    }
    const int rounded = RoundedRefresh(refresh_hz);
    if (!initialized_ || base_cap != base_cap_ || rounded != refresh_rounded_) {
      Reset(base_cap, rounded, AdaptiveRungs(base_cap, refresh_hz));
    }
    if (rung_ > 0 && now_ns >= next_probe_ns_) {
      --rung_;
      probing_ = true;
      probe_up_ns_ = now_ns;
      next_probe_ns_ = now_ns + backoff_ns_;
      window_frames_ = 0;
      window_misses_ = 0;
      has_window_ = false;
      consecutive_bad_ = 0;
    } else if (probing_ && now_ns - probe_up_ns_ >= kProbeHoldResetNanos) {
      backoff_ns_ = kInitialBackoffNanos;
      probing_ = false;
    }
    const int cap = rungs_[static_cast<size_t>(rung_)];
    if (frame_interval_ns > 0 && frame_interval_ns <= kIgnoreSampleNanos) {
      if (!has_window_) {
        window_start_ns_ = now_ns;
        has_window_ = true;
      }
      ++window_frames_;
      const double period_ns = 1000000000.0 / static_cast<double>(cap);
      if (static_cast<double>(frame_interval_ns) > kMissFactor * period_ns) ++window_misses_;
      if (now_ns - window_start_ns_ >= kWindowNanos) FinishWindow(now_ns);
    }
    return rungs_[static_cast<size_t>(rung_)];
  }

  int MissedPercent() const { return missed_percent_; }

 private:
  static int RoundedRefresh(double refresh_hz) {
    if (!std::isfinite(refresh_hz) || refresh_hz < 20.0) return 0;
    return static_cast<int>(std::lround(refresh_hz));
  }

  void Reset(int base_cap, int rounded, std::vector<int> rungs) {
    base_cap_ = base_cap;
    refresh_rounded_ = rounded;
    rungs_ = std::move(rungs);
    rung_ = 0;
    window_start_ns_ = 0;
    window_frames_ = 0;
    window_misses_ = 0;
    has_window_ = false;
    consecutive_bad_ = 0;
    backoff_ns_ = kInitialBackoffNanos;
    next_probe_ns_ = 0;
    probe_up_ns_ = 0;
    probing_ = false;
    missed_percent_ = 0;
    initialized_ = true;
  }

  void FinishWindow(int64_t now_ns) {
    missed_percent_ =
        window_frames_ > 0 ? static_cast<int>(window_misses_ * 100 / window_frames_) : 0;
    const bool bad = window_frames_ >= kMinWindowFrames &&
                     static_cast<double>(window_misses_) > kBadWindowRatio * window_frames_;
    window_frames_ = 0;
    window_misses_ = 0;
    window_start_ns_ = now_ns;
    if (!bad) {
      consecutive_bad_ = 0;
      return;
    }
    if (++consecutive_bad_ < kBadWindowsToStepDown) return;
    consecutive_bad_ = 0;
    if (rung_ + 1 >= static_cast<int>(rungs_.size())) return;
    ++rung_;
    if (probing_ && now_ns - probe_up_ns_ <= kProbeFailNanos) {
      backoff_ns_ = backoff_ns_ * 2 > kMaxBackoffNanos ? kMaxBackoffNanos : backoff_ns_ * 2;
    }
    probing_ = false;
    next_probe_ns_ = now_ns + backoff_ns_;
  }

  std::vector<int> rungs_;
  int base_cap_ = 0;
  int refresh_rounded_ = 0;
  int rung_ = 0;
  int64_t window_start_ns_ = 0;
  int64_t window_frames_ = 0;
  int64_t window_misses_ = 0;
  bool has_window_ = false;
  int consecutive_bad_ = 0;
  int64_t backoff_ns_ = kInitialBackoffNanos;
  int64_t next_probe_ns_ = 0;
  int64_t probe_up_ns_ = 0;
  bool probing_ = false;
  int missed_percent_ = 0;
  bool initialized_ = false;
};

class FramePacer {
 public:
  int64_t SleepNanos(int64_t now_ns, int cap) {
    if (cap <= 0) {
      has_deadline_ = false;
      last_cap_ = 0;
      return 0;
    }
    const int64_t period = PeriodNanos(cap);
    if (!has_deadline_ || cap != last_cap_) {
      last_cap_ = cap;
      deadline_ = now_ns + period;
      has_deadline_ = true;
      return 0;
    }
    if (now_ns < deadline_) {
      const int64_t sleep = deadline_ - now_ns;
      deadline_ += period;
      return sleep;
    }
    deadline_ = now_ns + period;
    return 0;
  }

  void RecordFrameStart(int64_t now_ns) {
    if (has_deadline_) deadline_ = now_ns + PeriodNanos(last_cap_);
  }

 private:
  static int64_t PeriodNanos(int cap) { return (1000000000LL + cap - 1) / cap; }

  int64_t deadline_ = 0;
  int last_cap_ = 0;
  bool has_deadline_ = false;
};

void BulkSleepNanos(int64_t nanos);

}  // namespace rex::glue
