// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
#include "gow2_widescreen.h"

#include "gow2_gpu_pick.h"

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_map>
#include <optional>
#include <vector>

#include <SDL3/SDL.h>

#if defined(_WIN32)
#include <windows.h>
#endif

#include <rex/cvar.h>
#include <rex/logging.h>

#include "gow2_dev_guest_calls.h"
#include "gow2_engine_tick.h"
#include "gow2_guest.h"
#include "gow2_widescreen_math.h"

REXCVAR_DEFINE_STRING(gow2_widescreen, "auto", "Display",
                      "Aspect support: auto (uses the active display outside the 16:9 tolerance), off, or an aspect "
                      "such as 21:9, 16:10, 4:3 or 2.39. Wider screens render wider and widen the field of view; "
                      "narrower screens render taller and extend the vertical view. Takes effect on next start. "
                      "Videos and some menus are still 16:9 stretched.")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

REXCVAR_DEFINE_STRING(gow2_native_renderer, "auto", "Display",
                      "Native renderer: render targets are host surfaces and resolves write textures directly (faster, "
                      "any aspect). auto = on for AMD and NVIDIA on Windows and on Android, unless the render target path is set "
                      "(render_target_path_d3d12, or render_target_path_vulkan on Android); on; off.")
    .lifecycle(rex::cvar::Lifecycle::kRequiresRestart);

REXCVAR_DEFINE_BOOL(gow2_ui_projection_fix, true, "Display",
                    "With widescreen on, keep the menus the size they have at 16:9: the game's UI scene client "
                    "builds its canvas-to-screen projection with a distance that grows with the square of the "
                    "width, which shrinks every menu to (1280 / width) squared. The distance is put back at the "
                    "value that gives one canvas pixel one back buffer pixel.");

REXCVAR_DEFINE_BOOL(gow2_ui_widen, true, "Display",
                    "With widescreen on, stretch the full-width UI images (title and pause bars, backdrops), which the "
                    "game authors 1280 pixels wide, to the whole picture.");

REXCVAR_DEFINE_INT32(gow2_fov, 100, "Display",
                     "Gameplay camera field of view in percent of the original (tangent scale; aiming keeps "
                     "its zoom ratio; cinematics keep their framing). Takes effect at once.")
    .range(70, 130);

namespace rex::glue {
namespace {

std::atomic<int> g_site_calls[8];     // how often each FOV site ran
std::atomic<float> g_site_last[8];    // the last FOV (degrees) each saw

double DisplayAspect() {
  SDL_DisplayID display = 0;
  if (SDL_Window* window = SDL_GetKeyboardFocus()) display = SDL_GetDisplayForWindow(window);
  if (display == 0) display = SDL_GetPrimaryDisplay();
  const SDL_DisplayMode* mode = display == 0 ? nullptr : SDL_GetCurrentDisplayMode(display);
  if (mode && mode->w > 0 && mode->h > 0) return double(mode->w) / double(mode->h);
#if defined(_WIN32)
  const int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
  if (w > 0 && h > 0) return double(w) / double(h);
#endif
  return 0.0;
}

constexpr uint32_t kGNames = 0x83136834;
constexpr uint32_t kGObjObjects = 0x83136860;
constexpr uint32_t kObjNameIndex = 44;
constexpr uint32_t kObjNameNumber = 48;
constexpr uint32_t kObjClass = 52;
constexpr uint32_t kNameEntryText = 8;
constexpr uint32_t kNameWideBit = 1;
constexpr uint32_t kMaxObjects = 1u << 22;
constexpr uint32_t kMaxNameLength = 128;

std::string NameText(const uint8_t* base, uint32_t index) {
  const uint32_t names = guest::LoadU32(base, kGNames);
  const uint32_t count = guest::LoadU32(base, kGNames + 4);
  if (names == 0 || index >= count) return "?";
  const uint32_t entry = guest::LoadU32(base, names + 4 * index);
  if (entry == 0) return "?";
  const bool wide = guest::LoadU32(base, entry) & kNameWideBit;
  std::string out;
  for (uint32_t i = 0; i < kMaxNameLength; ++i) {
    const uint32_t at = entry + kNameEntryText + i * (wide ? 2 : 1);
    const uint32_t c = wide ? guest::LoadU16(base, at) : guest::LoadU8(base, at);
    if (c == 0) break;
    out.push_back(c < 128 ? char(c) : '?');
  }
  return out;
}

std::string ClassNameOf(const uint8_t* base, uint32_t object) {
  const uint32_t cls = guest::LoadU32(base, object + kObjClass);
  return cls == 0 ? std::string("?") : NameText(base, guest::LoadU32(base, cls + kObjNameIndex));
}

std::string ObjectName(const uint8_t* base, uint32_t object) {
  return NameText(base, guest::LoadU32(base, object + kObjNameIndex)) + "_" +
         std::to_string(guest::LoadU32(base, object + kObjNameNumber));
}

float LoadFloat(const uint8_t* base, uint32_t addr) {
  const uint32_t bits = guest::LoadU32(base, addr);
  float f;
  std::memcpy(&f, &bits, 4);
  return f;
}

}  // namespace

namespace {

float FloatAt(const uint8_t* base, uint32_t addr) { return LoadFloat(base, addr); }

void StoreFloat(uint8_t* base, uint32_t addr, float v) {
  uint32_t bits;
  std::memcpy(&bits, &v, 4);
  guest::StoreU32(base, addr, bits);
}

// The UI scene client's canvas-to-screen matrix (client + 112): m00 = 1.8182 / aspect and m11 = -1.8182 fix the
// scale, and the translation row (+160 .. +172) ends with the perspective distance D (+172). A canvas pixel is
// one pixel on screen when D = |m11| * height / 2 (640 at 704 lines). The game computes D = (width / 2) / m00,
// which is that only at 1280 wide: at 1680 the whole UI is drawn at 640 / 1102 = 0.58 of its size.
void FixUiProjectionTick(const PPCContext& ctx, uint8_t* base) {
  (void)ctx;
  static uint32_t client = 0;
  static uint32_t counter = 0;
  if (WidescreenBackBufferWidth() <= 0 || !REXCVAR_GET(gow2_ui_projection_fix)) return;
  auto find_client = [&] {
    const uint32_t objects = guest::LoadU32(base, kGObjObjects);
    const uint32_t count = guest::LoadU32(base, kGObjObjects + 4);
    if (objects == 0 || count > kMaxObjects) return;
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t object = guest::LoadU32(base, objects + 4 * i);
      if (object == 0) continue;
      if (ClassNameOf(base, object).find("GameUISceneClient") == std::string::npos) continue;
      if (ObjectName(base, object).rfind("Default__", 0) == 0) continue;
      client = object;
      break;
    }
  };
  if (client == 0) {
    if ((counter++ % 120) != 0) return;
    (void)guest_call::Guarded(find_client);
    if (client == 0) return;
  }
  auto fix = [&] {
    const float m00 = FloatAt(base, client + 112), m11 = FloatAt(base, client + 132);
    const float tz = FloatAt(base, client + 168), tw = FloatAt(base, client + 172);
    if (!(m00 > 0.01f) || !(m11 < -0.01f)) return;
    const float wanted = std::fabs(m11) * 0.5f * float(WidescreenBackBufferHeight());
    if (std::fabs(tw - wanted) < 0.25f) return;
    StoreFloat(base, client + 172, wanted);
    StoreFloat(base, client + 168, tz + (wanted - tw));
    static std::atomic<int> logged{0};
    if (logged.fetch_add(1) < 6)
      REXLOG_INFO("WIDESCREEN UI projection distance {:.1f} -> {:.1f} (m00 {:.4f}, m11 {:.4f})", tw, wanted, m00, m11);
  };
  (void)guest_call::Guarded(fix);
}

// Full-width UI images (title and pause bars, backdrops) are authored 0 .. 1280 pixels wide: Position.Value[2]
// (+68) of the UIImage is 1280. They are widened to the real canvas width. Position.bInvalidated[2] (+82) makes
// the engine resolve the new value.
void WidenUiImagesTick(const PPCContext& ctx, uint8_t* base) {
  (void)ctx;
  static uint32_t counter = 0;
  static std::unordered_map<uint32_t, bool> is_image;  // class pointer -> class is UIImage
  const int width = WidescreenBackBufferWidth();
  if (width <= 1280 || !REXCVAR_GET(gow2_ui_widen)) return;
  // Widgets appear when a scene opens: walk when the object table grew, and now and then for reused slots.
  static uint32_t last_count = 0;
  const uint32_t table = guest::LoadU32(base, kGObjObjects + 4);
  const bool periodic = (counter++ % 120) == 0;
  if (table == last_count && !periodic) return;
  last_count = table;
  auto walk = [&] {
    const uint32_t objects = guest::LoadU32(base, kGObjObjects);
    const uint32_t count = guest::LoadU32(base, kGObjObjects + 4);
    if (objects == 0 || count > kMaxObjects) return;
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t object = guest::LoadU32(base, objects + 4 * i);
      if (object == 0) continue;
      const uint32_t cls = guest::LoadU32(base, object + kObjClass);
      auto it = is_image.find(cls);
      if (it == is_image.end()) it = is_image.emplace(cls, ClassNameOf(base, object) == "UIImage").first;
      if (!it->second || FloatAt(base, object + 68) != 1280.0f ||
          FloatAt(base, object + 60) != 0.0f)
        continue;
      StoreFloat(base, object + 68, float(width));
      guest::StoreU8(base, object + 82, 1);
      static std::atomic<int> logged{0};
      if (logged.fetch_add(1) < 40)
        REXLOG_INFO("WIDESCREEN UI image {} widened: L {:.0f} T {:.0f} R {:.0f}->{} B {:.0f} types {:08X}",
                    ObjectName(base, object), FloatAt(base, object + 60), FloatAt(base, object + 64), 1280.0, width,
                    FloatAt(base, object + 72), guest::LoadU32(base, object + 76));
    }
  };
  (void)guest_call::Guarded(walk);
}

[[maybe_unused]] const bool kUiWidenRegistered = (AddEngineTickListener(&WidenUiImagesTick), true);

[[maybe_unused]] const bool kUiTickRegistered = (AddEngineTickListener(&FixUiProjectionTick), true);

// The render target path rules below are D3D12's; off Windows there is no D3D12 path.
std::string D3d12GpuName() {
#ifdef _WIN32
  return ChooseRenderGpu().name;
#else
  return {};
#endif
}

bool VulkanBackend() {
#if defined(_WIN32)
  return rex::cvar::Query<std::string>("gpu_backend") == "vulkan";
#else
  return true;  // Linux and Android run on Vulkan; "any" there is not Direct3D 12.
#endif
}

double ComputeWidescreenAspect() {
  const std::string mode = REXCVAR_GET(gow2_widescreen);
  const double parsed = widescreen::ParseAspect(mode, DisplayAspect());
  if (mode != "auto" || parsed <= 0.0) {
    // An explicit wider-than-16:9 choice is the player's, on Direct3D 12 too (host targets show artifacts
    // above 1280 wide there). On emulated Vulkan every path wraps tile bases at 2048 (issue #78), so say so
    // instead of letting black characters arrive unexplained.
    if (parsed > widescreen::kOriginalAspect && VulkanBackend() && !NativeRendererActive()) {
      static const bool warned = [&mode] {
        REXLOG_WARN("WIDESCREEN {} on emulated Vulkan: render targets past EDRAM tile 2048 wrap onto tile 0 "
                    "(black or smeared characters, issue #78); Graphics > Renderer > Native or Direct3D 12 "
                    "avoid it",
                    mode);
        return true;
      }();
      (void)warned;
    }
    return parsed;
  }
  if (VulkanBackend()) {
    if (widescreen::AutoWidescreenSafeVulkan(NativeRendererActive())) return parsed;
    REXLOG_INFO("WIDESCREEN auto stays 16:9 on Vulkan without the native renderer (emulated paths wrap tile "
                "bases at 2048, issue #78); set gow2_widescreen = \"21:9\" to try it anyway");
    return 0.0;
  }
  const std::string path = rex::cvar::Query<std::string>("render_target_path_d3d12");
  const std::string gpu = D3d12GpuName();
  const bool native = NativeRendererActive();
  if (widescreen::AutoWidescreenSafe(native, path, gpu)) return parsed;
  if (widescreen::AutoWidescreenSwitchesToRov(native, path, gpu) &&
      rex::cvar::SetFlagByName("render_target_path_d3d12", "rov")) {
    REXLOG_INFO("WIDESCREEN auto on {}: render target path set to 'rov' (host render targets show artifacts above "
                "1280 wide); set render_target_path_d3d12 = \"rtv\" to keep 16:9 on host render targets", gpu);
    return parsed;
  }
  REXLOG_INFO("WIDESCREEN auto stays 16:9 on {} with render target path '{}' (artifacts above 1280 wide); "
              "set gow2_widescreen = \"21:9\" and render_target_path_d3d12 = \"rov\" to try it", gpu, path);
  return 0.0;
}

void PreferHostRenderTargets(double aspect) {
  if (VulkanBackend()) return;  // the rule below only names a Direct3D 12 path
  const bool native = NativeRendererActive();
  const std::string path = rex::cvar::Query<std::string>("render_target_path_d3d12");
  const std::string gpu = D3d12GpuName();
  if (!widescreen::AutoPicksHostRenderTargets(native, path, gpu, aspect)) return;
  if (!rex::cvar::SetFlagByName("render_target_path_d3d12", "rtv")) return;
  REXLOG_INFO("RTPATH {} at 16:9: render target path set to 'rtv' (ROV draws some weapons and heads blue or "
              "white on NVIDIA, issue #44); set render_target_path_d3d12 = \"rov\" in gow2.toml to change", gpu);
}

}  // namespace

double WidescreenAspect() {
  static const double aspect = [] {
    const double chosen = ComputeWidescreenAspect();
    PreferHostRenderTargets(chosen);
    return chosen;
  }();
  return aspect;
}

namespace {

int ComputeBackBufferHeight() {
  const int base_height = rex::cvar::Query<bool>("gow2_ao_upscaling_fix") ? 704 : 720;
  const double aspect = WidescreenAspect();
  const bool native = NativeRendererActive();
  // WidescreenAspect may switch the render path to ROV; use that final path for this height.
  const std::string path = rex::cvar::Query<std::string>("render_target_path_d3d12");
  const bool virtual_edram = VulkanBackend()
                                 ? widescreen::AutoWidescreenSafeVulkan(native)
                                 : widescreen::AutoWidescreenSafe(native, path, D3d12GpuName());
  const int edram_tiles = virtual_edram ? widescreen::kVirtualEdramTiles : widescreen::kConsoleEdramTiles;
  const int height = widescreen::BackBufferHeight(aspect, base_height, edram_tiles);
  const int requested = widescreen::BackBufferHeight(aspect, base_height, widescreen::kVirtualEdramTiles);
  if (height < requested)
    REXLOG_WARN("WIDESCREEN Vert+ aspect {:.4f} needs height {}, clamped to {} (aspect {:.4f}) by the {}-tile EDRAM limit",
                aspect, requested, height, double(widescreen::kOriginalWidth) / height, edram_tiles);
  return height;
}

}  // namespace

int WidescreenBackBufferHeight() {
  static const int height = ComputeBackBufferHeight();
  return height;
}

int WidescreenAspectHeight() {
  return widescreen::IsNarrowerAspect(WidescreenAspect()) ? WidescreenBackBufferHeight() : 720;
}

int WidescreenBackBufferWidth() {
  static const int width = [] {
    return widescreen::BackBufferWidth(WidescreenAspect(), WidescreenBackBufferHeight());
  }();
  return width;
}

void PrepareWidescreen() {
  const int w = WidescreenBackBufferWidth();
  if (w <= 0) return;
  const int h = WidescreenBackBufferHeight();
  // Explicit video mode settings of the player win.
  if (rex::cvar::GetFlagSource("video_mode_width") == rex::cvar::Source::kDefault)
    (void)rex::cvar::SetFlagByName("video_mode_width", std::to_string(w));
  if (rex::cvar::GetFlagSource("video_mode_height") == rex::cvar::Source::kDefault)
    (void)rex::cvar::SetFlagByName("video_mode_height", std::to_string(h));
  REXLOG_INFO("WIDESCREEN gow2_widescreen '{}' -> aspect {:.4f}, back buffer {}x{}", REXCVAR_GET(gow2_widescreen),
              WidescreenAspect(), w, h);
}

int WidescreenMaxShadowResolution() {
  // The game's 800 is only safe at 1280 wide: at 1680 the shadow map overwrote part of the scene and left
  // dark rectangles on characters.
  return widescreen::MaxShadowResolution(WidescreenBackBufferWidth(), WidescreenBackBufferHeight());
}

double WidescreenHalfFov(double half_fov, int site) {
  const int w = WidescreenBackBufferWidth();
  const double widened = w > 0 ? widescreen::WidenHalfFov(half_fov, w) : half_fov;
  // Sites 1 and 2 are the cutscene cameras: they keep the (possibly widened) framing. The rest also
  // apply the live gow2_fov setting, read on every call so it takes effect at once.
  const double scaled = (site == 1 || site == 2)
                            ? widened
                            : widescreen::ScaleHalfFov(widened, REXCVAR_GET(gow2_fov));
  if (site >= 0 && site < 8) {
    g_site_calls[site].fetch_add(1, std::memory_order_relaxed);
    g_site_last[site].store(float(half_fov * 360.0 / 3.14159265358979), std::memory_order_relaxed);
  }
  static std::atomic<int> logged[8];
  if (site >= 0 && site < 8 && logged[site].fetch_add(1) < 3)
    REXLOG_INFO("WIDESCREEN site {} half fov {:.4f} rad ({:.1f} deg) -> {:.4f} rad ({:.1f} deg)", site, half_fov,
                half_fov * 360.0 / 3.14159265358979, scaled, scaled * 360.0 / 3.14159265358979);
  return scaled;
}

uint32_t FindGuestObject(const uint8_t* base, const char* class_name, bool scene_only) {
  uint32_t found = 0;
  auto walk = [&] {
    const uint32_t objects = guest::LoadU32(base, kGObjObjects);
    const uint32_t count = guest::LoadU32(base, kGObjObjects + 4);
    if (objects == 0 || count > kMaxObjects) return;
    for (uint32_t i = 0; i < count && found == 0; ++i) {
      const uint32_t object = guest::LoadU32(base, objects + 4 * i);
      if (object == 0) continue;
      if (ClassNameOf(base, object) != class_name) continue;
      if (ObjectName(base, object).rfind("Default__", 0) == 0) continue;
      if (scene_only && guest::LoadU32(base, object + 424) == 0) continue;
      found = object;
    }
  };
  (void)guest_call::Guarded(walk);
  return found;
}

}  // namespace rex::glue
