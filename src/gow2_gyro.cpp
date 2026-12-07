// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
// Gyro aiming: drains the gamepad gyro every input tick and turns it into look axes.
#include "gow2_gyro.h"

#include <chrono>
#include <cmath>
#include <cstdint>

#include <rex/cvar.h>
#include <rex/logging.h>

#include "gow2_dev_commands.h"
#include "gow2_guest.h"
#include "gow2_host_ui.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <dlfcn.h>
#endif

#ifdef __ANDROID__
#include <SDL3/SDL.h>
#endif

REXCVAR_DEFINE_STRING(gow2_gyro, "off", "input",
                      "Gyro aiming: off, aim (only while aiming with the left trigger) or always. "
                      "Uses the controller's gyroscope (DualSense, DualShock 4, Switch Pro and "
                      "others) or, on Android, the phone's.")
    .allowed({"off", "aim", "always"});
REXCVAR_DEFINE_DOUBLE(gow2_gyro_sensitivity, 1.0, "input", "Gyro aiming sensitivity multiplier.")
    .range(0.1, 5.0);
REXCVAR_DEFINE_BOOL(gow2_gyro_invert_x, false, "input", "Invert gyro aiming horizontally.");
REXCVAR_DEFINE_BOOL(gow2_gyro_invert_y, false, "input", "Invert gyro aiming vertically.");
REXCVAR_DEFINE_DOUBLE(gow2_gyro_deadzone, 1.0, "input",
                      "Gyro aiming dead zone in degrees per second: slower turns are ignored.");
REXCVAR_DEFINE_BOOL(gow2_gyro_log, false, "input", "Log gyro aiming stats once per second.");
REXCVAR_DEFINE_DOUBLE(gow2_gyro_test_yaw_deg, 0.0, "input",
                      "Debug: inject this many degrees of gyro yaw once, then reset to 0 "
                      "(calibration with gow2_gyro_log).");

namespace rex::glue {
namespace {

constexpr double kPi = 3.14159265358979323846;

using TakeGyroFn = int (*)(float*, float*);

TakeGyroFn g_pad_fn = nullptr;

TakeGyroFn ResolvePadExport() {
#ifdef _WIN32
  HMODULE module = GetModuleHandleA("rexruntime.dll");
  if (!module) return nullptr;
  return reinterpret_cast<TakeGyroFn>(GetProcAddress(module, "rex_input_take_gamepad_gyro"));
#else
  void* handle = dlopen("librexruntime.so", RTLD_NOW | RTLD_NOLOAD);
  if (handle != nullptr) {
    auto* fn = reinterpret_cast<TakeGyroFn>(dlsym(handle, "rex_input_take_gamepad_gyro"));
    if (fn != nullptr) return fn;
  }
  return reinterpret_cast<TakeGyroFn>(dlsym(RTLD_DEFAULT, "rex_input_take_gamepad_gyro"));
#endif
}

gyro::GyroAngles DrainPad() {
  gyro::GyroAngles out;
  if (g_pad_fn == nullptr) return out;
  float pitch = 0;
  float yaw = 0;
  g_pad_fn(&pitch, &yaw);
  out.up = yaw;
  out.right = pitch;
  return out;
}

#ifdef __ANDROID__
SDL_Sensor* g_phone_sensor = nullptr;

gyro::ScreenRotation CurrentScreenRotation() {
  switch (SDL_GetCurrentDisplayOrientation(SDL_GetPrimaryDisplay())) {
    case SDL_ORIENTATION_LANDSCAPE:
      return gyro::ScreenRotation::k90;
    case SDL_ORIENTATION_LANDSCAPE_FLIPPED:
      return gyro::ScreenRotation::k270;
    case SDL_ORIENTATION_PORTRAIT_FLIPPED:
      return gyro::ScreenRotation::k180;
    case SDL_ORIENTATION_PORTRAIT:
    default:
      return gyro::ScreenRotation::k0;
  }
}

void MaybeOpenPhoneSensor() {
  static bool tried = false;
  if (tried) return;
  tried = true;
  if (!SDL_InitSubSystem(SDL_INIT_SENSOR)) {
    REXLOG_INFO("GYRO phone sensor none ({})", SDL_GetError());
    return;
  }
  int count = 0;
  SDL_SensorID* ids = SDL_GetSensors(&count);
  SDL_SensorID gyro_id = 0;
  for (int i = 0; ids != nullptr && i < count; ++i) {
    if (SDL_GetSensorTypeForID(ids[i]) == SDL_SENSOR_GYRO) {
      gyro_id = ids[i];
      break;
    }
  }
  if (gyro_id != 0) g_phone_sensor = SDL_OpenSensor(gyro_id);
  if (g_phone_sensor != nullptr) {
    REXLOG_INFO("GYRO phone sensor {} opened", SDL_GetSensorName(g_phone_sensor));
  } else {
    REXLOG_INFO("GYRO phone sensor none ({})", SDL_GetError());
  }
  SDL_free(ids);
}

gyro::GyroAngles ReadPhoneAngles(double dt) {
  gyro::GyroAngles out;
  if (g_phone_sensor == nullptr) return out;
  float data[3] = {};
  if (!SDL_GetSensorData(g_phone_sensor, data, 3)) return out;
  const gyro::ScreenRates rates =
      gyro::PhoneRatesOnScreen(data[0], data[1], data[2], CurrentScreenRotation());
  out.up = rates.up * dt;
  out.right = rates.right * dt;
  return out;
}
#endif

bool FindLocalPcRotation(const uint8_t* base, uint32_t* yaw, uint32_t* pitch) {
  if (base == nullptr) return false;
  const uint32_t world = dev_commands::WorldInfoOf(base, dev_commands::kGameGlobals);
  if (world == 0) return false;
  for (uint32_t pc :
       dev_commands::PlayerControllers(base, dev_commands::kGameGlobals, world)) {
    if (!dev_commands::ClassChainHas(base, dev_commands::kGameGlobals, pc, "PlayerController"))
      continue;
    if (guest::LoadU32(base, pc + dev_commands::layout::kPcPlayer) == 0) continue;
    *pitch = guest::LoadU32(base, pc + 96);
    *yaw = guest::LoadU32(base, pc + 100);
    return true;
  }
  return false;
}

int64_t SteadyTicksNow() {
  return static_cast<int64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
}

void MaybeLogGyro(const char* src, const char* mode_text, bool active, gyro::LookAxes sent,
                  const uint8_t* base) {
  if (!REXCVAR_GET(gow2_gyro_log)) return;
  static double acc_x = 0;
  static double acc_y = 0;
  static int64_t window_start = 0;
  acc_x += sent.x;
  acc_y += sent.y;
  const int64_t now = SteadyTicksNow();
  if (window_start == 0) window_start = now;
  const int64_t window_ticks = std::chrono::steady_clock::duration(std::chrono::seconds(1)).count();
  if (now - window_start < window_ticks) return;
  int yaw = -1;
  int pitch = -1;
  uint32_t raw_yaw = 0;
  uint32_t raw_pitch = 0;
  if (FindLocalPcRotation(base, &raw_yaw, &raw_pitch)) {
    yaw = int(raw_yaw & 0xFFFF);
    pitch = int(raw_pitch & 0xFFFF);
  }
  REXLOG_INFO("GYRO src={} mode={} active={} sent_x={:.1f} sent_y={:.1f} pc_yaw={} pc_pitch={}",
              src, mode_text, active ? 1 : 0, acc_x, acc_y, yaw, pitch);
  acc_x = 0;
  acc_y = 0;
  window_start = now;
}

const char* ModeText(gyro::GyroMode mode) {
  switch (mode) {
    case gyro::GyroMode::kAim:
      return "aim";
    case gyro::GyroMode::kAlways:
      return "always";
    case gyro::GyroMode::kOff:
    default:
      return "off";
  }
}

const char* SourceText() {
  const bool pad = g_pad_fn != nullptr;
#ifdef __ANDROID__
  const bool phone = g_phone_sensor != nullptr;
#else
  const bool phone = false;
#endif
  if (pad && phone) return "pad+phone";
  if (pad) return "pad";
  if (phone) return "phone";
  return "none";
}

}  // namespace

void InitGyro() {
  static bool done = false;
  if (done) return;
  done = true;
  g_pad_fn = ResolvePadExport();
  REXLOG_INFO("GYRO pad export {}", g_pad_fn != nullptr ? "found" : "missing");
}

gyro::LookAxes TakeGyroLookAxes(double delta_time, const uint8_t* base) {
  const double dt = gyro::ClampTickSeconds(delta_time);
  const gyro::GyroAngles pad = DrainPad();
  const gyro::GyroMode mode = gyro::ParseGyroMode(REXCVAR_GET(gow2_gyro));
#ifdef __ANDROID__
  gyro::GyroAngles phone;
  if (mode != gyro::GyroMode::kOff) {
    MaybeOpenPhoneSensor();
    phone = ReadPhoneAngles(dt);
  }
#else
  const gyro::GyroAngles phone;
#endif
  gyro::LookAxes sent;
  if (mode == gyro::GyroMode::kOff) {
    MaybeLogGyro(SourceText(), ModeText(mode), false, sent, base);
    return sent;
  }
  gyro::GyroAngles real{pad.up + phone.up, pad.right + phone.right};
  double injected = 0;
  const double test_deg = REXCVAR_GET(gow2_gyro_test_yaw_deg);
  if (test_deg != 0) {
    injected = test_deg * kPi / 180.0;
    (void)rex::cvar::SetFlagByName("gow2_gyro_test_yaw_deg", "0");
  }
  uint8_t lt = 0;
  if (mode == gyro::GyroMode::kAim) lt = ReadHostPad().lt;
  const bool active = !HostUiOpen() && gyro::GyroAimActive(mode, lt);
  if (!active) real = {};
  const double deadzone_rad_s = REXCVAR_GET(gow2_gyro_deadzone) * kPi / 180.0;
  real = gyro::ApplyDeadzone(real, dt, deadzone_rad_s);
  const gyro::GyroAngles total{real.up + injected, real.right};
  sent = gyro::AnglesToLookAxes(total, REXCVAR_GET(gow2_gyro_sensitivity),
                                REXCVAR_GET(gow2_gyro_invert_x), REXCVAR_GET(gow2_gyro_invert_y));
  MaybeLogGyro(SourceText(), ModeText(mode), active, sent, base);
  return sent;
}

}  // namespace rex::glue
