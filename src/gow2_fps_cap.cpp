// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
// Frame-rate limiter engine tick listener.
#include "gow2_fps_cap.h"

#include "gow2_engine_tick.h"

#ifdef _WIN32
#include <windows.h>
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
#else
#include <time.h>
#endif

#include <chrono>
#include <cstdint>
#include <string>

#include <SDL3/SDL.h>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ppc.h>
#include <rex/runtime.h>
#include <rex/ui/window.h>

REXCVAR_DEFINE_INT32(gow2_fps_cap, 0, "Display",
                     "Frame rate limit while the frame rate is unlocked (gow2_unlock_fps); -1 = monitor "
                     "refresh rate minus 3 for VRR (half of it with frame generation), 0 = no "
                     "limit. Takes effect at once.")
    .range(-1, 1000);

REXCVAR_DEFINE_BOOL(gow2_fps_cap_adaptive, false, "Display",
                     "When the frame rate limit cannot be held, step it down to the next rate that "
                     "divides the display refresh (not below 30), and try the higher rate again later. "
                     "On by default on Android. Takes effect at once.");

namespace rex::glue {

void BulkSleepNanos(int64_t nanos) {
#ifdef _WIN32
  thread_local HANDLE timer = nullptr;
  thread_local bool tried = false;
  if (!tried) {
    tried = true;
    timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                   TIMER_ALL_ACCESS);
  }
  if (timer != nullptr) {
    LARGE_INTEGER due;
    due.QuadPart = -(nanos / 100);
    if (due.QuadPart == 0) return;
    if (SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE) &&
        WaitForSingleObject(timer, INFINITE) == WAIT_OBJECT_0) return;
  }
  const DWORD ms = static_cast<DWORD>(nanos / 1000000);
  if (ms > 0) Sleep(ms);
#else
  struct timespec req;
  req.tv_sec = nanos / 1000000000;
  req.tv_nsec = nanos % 1000000000;
  clock_nanosleep(CLOCK_MONOTONIC, 0, &req, nullptr);
#endif
}

namespace {

constexpr int64_t kRefreshRetryNanos = 1000000000;

#ifdef _WIN32
int MonitorRefreshRate(const void* native_handle) {
  HMONITOR monitor = native_handle
                         ? MonitorFromWindow(static_cast<HWND>(const_cast<void*>(native_handle)),
                                             MONITOR_DEFAULTTOPRIMARY)
                         : MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
  MONITORINFOEXW info = {};
  info.cbSize = sizeof(info);
  if (!GetMonitorInfoW(monitor, &info)) return 0;
  DEVMODEW mode = {};
  mode.dmSize = sizeof(mode);
  if (!EnumDisplaySettingsW(info.szDevice, ENUM_CURRENT_SETTINGS, &mode)) return 0;
  // 0 and 1 mean "the hardware default", not a rate.
  return mode.dmDisplayFrequency > 1 ? static_cast<int>(mode.dmDisplayFrequency) : 0;
}
#endif

double DisplayRefreshHz() {
  SDL_DisplayID display = 0;
#ifdef _WIN32
  auto* runtime = rex::Runtime::instance();
  auto* game_window = runtime ? runtime->display_window() : nullptr;
  const void* native_handle = game_window ? game_window->GetNativeWindowHandle() : nullptr;
  if (native_handle) {
    int count = 0;
    SDL_Window** windows = SDL_GetWindows(&count);
    for (int i = 0; windows && i < count; ++i) {
      const auto properties = SDL_GetWindowProperties(windows[i]);
      if (SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr) != native_handle)
        continue;
      display = SDL_GetDisplayForWindow(windows[i]);
      break;
    }
    SDL_free(windows);
  }
#endif
  if (display == 0) {
    if (SDL_Window* window = SDL_GetKeyboardFocus()) display = SDL_GetDisplayForWindow(window);
  }
  if (display == 0) display = SDL_GetPrimaryDisplay();
  const SDL_DisplayMode* mode = display == 0 ? nullptr : SDL_GetCurrentDisplayMode(display);
  if (mode && CapFromRefreshRate(mode->refresh_rate) != 0) return mode->refresh_rate;
#ifdef _WIN32
  // The first engine ticks can run before SDL video is up; Windows always knows the rate.
  return static_cast<double>(MonitorRefreshRate(native_handle));
#else
  return 0.0;
#endif
}

int DisplayRefreshCap() { return CapFromRefreshRate(DisplayRefreshHz()); }

bool FrameGenerationEnabled() {
  return rex::cvar::Query<std::string>("gow2_frame_generation") == "fsr3" &&
         rex::cvar::Query<std::string>("gow2_upscaler") != "off";
}

int64_t SteadyNowNanos() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(
             std::chrono::steady_clock::now().time_since_epoch())
      .count();
}

#if defined(_WIN32)
void SyncGuestVblank(bool unlocked) {
  const auto source = rex::cvar::GetFlagSource("vsync_refresh_hz");
  if (source != rex::cvar::Source::kDefault &&
      source != rex::cvar::Source::kRuntime)
    return;

  static double applied_hz = -1.0;
  static double display_hz = 0.0;
  static int64_t next_query = 0;
  const bool vsync = rex::cvar::Query<bool>("vsync");
  if (unlocked && vsync && SteadyNowNanos() >= next_query) {
    next_query = SteadyNowNanos() + kRefreshRetryNanos;
    display_hz = DisplayRefreshHz();
  }
  const double desired = GuestVblankHz(unlocked, vsync, display_hz);
  if (std::fabs(desired - applied_hz) <= 0.01) return;
  applied_hz = desired;
  rex::cvar::SetFlagByName("vsync_refresh_hz", std::to_string(desired));
  if (desired > 0)
    REXLOG_INFO("VSYNC guest vblank {:.2f} Hz (monitor refresh)", desired);
  else
    REXLOG_INFO("VSYNC guest vblank follows the video mode");
}
#endif

#if defined(__ANDROID__)
int SnapCapToDisplay(int cap, double* refresh_hz) {
  static double display_hz = 0.0;
  static int64_t next_hz_query = 0;
  if (cap > 0 && SteadyNowNanos() >= next_hz_query) {
    next_hz_query = SteadyNowNanos() + kRefreshRetryNanos;
    display_hz = DisplayRefreshHz();
  }
  *refresh_hz = display_hz;
  return SnapCapToRefresh(cap, display_hz);
}
#endif

void PreciseSleepNanos(int64_t nanos) {
  if (nanos <= 0) return;
  constexpr int64_t kSpin = 500000;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::nanoseconds(nanos);
  if (nanos > kSpin) BulkSleepNanos(nanos - kSpin);
  while (std::chrono::steady_clock::now() < deadline) {
  }
}

void FpsCapTick(const PPCContext& ctx, uint8_t* base) {
  (void)ctx;
  (void)base;
  static FramePacer pacer;
  static int logged_cap = 0;
  static int selected_cap = 0;
  static int refresh_cap = 0;
  static bool frame_generation = false;
  static bool refresh_initialized = false;
  static bool unknown_refresh_logged = false;
  static int64_t next_refresh_query = 0;
  static AdaptiveFpsCap adaptive;
  static int last_adaptive_cap = 0;
  static bool adaptive_started = false;
  static int64_t previous_frame_start = 0;
  static bool has_previous_frame_start = false;
  const int selected = REXCVAR_GET(gow2_fps_cap);
  if (!refresh_initialized || selected != selected_cap) {
    selected_cap = selected;
    refresh_initialized = true;
    frame_generation = selected == -1 && FrameGenerationEnabled();
    refresh_cap = 0;
    next_refresh_query = 0;
  }
  if (selected_cap == -1 && refresh_cap == 0 && SteadyNowNanos() >= next_refresh_query) {
    next_refresh_query = SteadyNowNanos() + kRefreshRetryNanos;
    refresh_cap = DisplayRefreshCap();
    if (refresh_cap == 0 && !unknown_refresh_logged) {
      REXLOG_WARN("FPSCAP monitor refresh rate is unknown yet; the VRR cap waits for it");
      unknown_refresh_logged = true;
    }
  }
  const bool unlocked = rex::cvar::Query<bool>("gow2_unlock_fps");
#if defined(_WIN32)
  // Only Direct3D 12 queues vsync presents; desktop Vulkan presents IMMEDIATE, where frames at the
  // display rate would collide with the vblank.
  static const bool d3d12 = rex::cvar::Query<std::string>("gpu_backend") != "vulkan";
  SyncGuestVblank(unlocked && d3d12);
#endif
  int cap = EffectiveFpsCap(unlocked, selected_cap, refresh_cap, frame_generation);
#if defined(__ANDROID__)
  const int requested = cap;
  double refresh_hz = 0.0;
  if (unlocked) cap = SnapCapToDisplay(cap, &refresh_hz);
#endif
  bool adaptive_changed = false;
  if (unlocked && REXCVAR_GET(gow2_fps_cap_adaptive) && cap > 0) {
#if defined(__ANDROID__)
    const double adaptive_hz = refresh_hz;
#else
    static double adaptive_hz_cached = 0.0;
    static int64_t adaptive_hz_next = 0;
    if (SteadyNowNanos() >= adaptive_hz_next) {
      adaptive_hz_next = SteadyNowNanos() + kRefreshRetryNanos;
      adaptive_hz_cached = DisplayRefreshHz();
    }
    const double adaptive_hz = adaptive_hz_cached;
#endif
    const int64_t now = SteadyNowNanos();
    const int64_t interval = has_previous_frame_start ? now - previous_frame_start : 0;
    const int adapted = adaptive.Update(now, interval, cap, adaptive_hz);
    if (!adaptive_started) {
      adaptive_started = true;
      last_adaptive_cap = adapted;
    } else if (adapted != last_adaptive_cap) {
      REXLOG_INFO("FPSCAP adaptive limit {} fps (was {}, {}% of frames late)", adapted,
                  last_adaptive_cap, adaptive.MissedPercent());
      last_adaptive_cap = adapted;
      adaptive_changed = true;
    }
    cap = adapted;
  }
  if (cap <= 0) {
    if (logged_cap != 0) {
      pacer.SleepNanos(0, 0);
      logged_cap = 0;
      REXLOG_INFO("FPSCAP off");
    }
    return;
  }
  if (cap != logged_cap) {
    logged_cap = cap;
    if (adaptive_changed)
      ;  // already logged as an adaptive change
    else if (unlocked && selected_cap == -1 && frame_generation)
      REXLOG_INFO("FPSCAP limit {} fps (frame generation)", cap);
#if defined(__ANDROID__)
    else if (cap != requested)
      REXLOG_INFO("FPSCAP limit {} fps ({} snapped to the {:.0f} Hz display)", cap, requested, refresh_hz);
#endif
    else
      REXLOG_INFO("FPSCAP limit {} fps", cap);
  }
  PreciseSleepNanos(pacer.SleepNanos(SteadyNowNanos(), cap));
  const int64_t frame_start = SteadyNowNanos();
  pacer.RecordFrameStart(frame_start);
  previous_frame_start = frame_start;
  has_previous_frame_start = true;
}

[[maybe_unused]] const bool kFpsCapRegistered = (AddEngineTickListener(&FpsCapTick), true);

}  // namespace
}  // namespace rex::glue
