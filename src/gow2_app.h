// gow2 - ReXGlue Recompiled Project
//
// Customize your app by overriding virtual hooks from rex::ReXApp.

#pragma once

#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <random>
#include <string>

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/rex_app.h>
#include <rex/system.h>

#include "gow2_coalesced.h"
#include "gow2_widescreen.h"
#include "gow2_audio_volume.h"
#include "gow2_native_keys.h"
#include "gow2_prompt_swap.h"
#include "gow2_coop_network.h"
#include "gow2_crash_watch.h"
#include "gow2_disc_install.h"
#include "gow2_fps_counter.h"
#include "gow2_frame_stats.h"
#include "gow2_input_activity.h"
#include "gow2_gpu_pick.h"
#include "gow2_launcher.h"
#include "gow2_machine_xuid.h"
#include "gow2_mouse_aim.h"
#include "gow2_options_actions.h"
#include "gow2_options_overlay.h"
#include "gow2_recomplauncher.h"
#include "gow2_save_dir.h"
#include "gow2_sha_table.h"
#include "gow2_texture_pack_builder.h"
#include "gow2_texture_packs.h"
#include "gow2_utf8_guard.h"
#include "gow2_voice_language_setup.h"
#include "gow2_mods.h"
#include "gow2_xam_input_guard.h"
#include "gow2_xex_identity.h"

#if !defined(__ANDROID__)
#include "gow2_user_config.h"
#include "gow2_update_check.h"
#include "gow2_update_install.h"
#endif

#if defined(__ANDROID__)
#include "gow2_android_devices.h"
#include "gow2_android_power.h"
#include "gow2_touch_controls.h"
#endif

#ifdef _WIN32
#include <windows.h>
#include <shobjidl.h>
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "shell32.lib")
#endif

class Gow2App : public rex::ReXApp {
 public:
  using rex::ReXApp::ReXApp;

  static std::unique_ptr<rex::ui::WindowedApp> Create(
      rex::ui::WindowedAppContext& ctx) {
    return std::unique_ptr<Gow2App>(new Gow2App(ctx, "gow2",
        PPCImageConfig));
  }

  static bool IsDiscFolder(const std::filesystem::path& dir) {
    return rex::glue::disc_install::IsDiscFolder(dir);
  }

  static std::filesystem::path WithXex(const std::filesystem::path& dir) {
    std::error_code ec;
    if (dir.empty()) return {};
    if (IsDiscFolder(dir)) return dir;
    for (std::filesystem::directory_iterator it(
             dir, std::filesystem::directory_options::skip_permission_denied, ec);
         !ec && it != std::filesystem::directory_iterator(); ++it) {
      std::error_code e2;
      if (!it->is_directory(e2)) continue;
      if (IsDiscFolder(it->path())) return it->path();
    }
    return {};
  }

  static std::filesystem::path AppHome() {
    if (const auto data = rex::glue::recomplauncher::DataDir(); !data.empty()) return data;
#ifdef _WIN32
    wchar_t buf[MAX_PATH * 2];
    const DWORD n = GetEnvironmentVariableW(L"GOW2_HOME", buf, MAX_PATH * 2);
    if (n && n < MAX_PATH * 2) return std::filesystem::path(buf);
#endif
    return rex::filesystem::GetExecutablePath().parent_path();
  }

  static std::filesystem::path RememberedGamePathFile() {
    if (!user_config_dir_.empty()) return user_config_dir_ / "gow2_game_path.txt";
    return AppHome() / "gow2_game_path.txt";
  }

  // One UTF-8 line with a folder path, or empty when missing/unreadable.
  static std::filesystem::path ReadRememberedGamePath() {
    std::ifstream in(RememberedGamePathFile(), std::ios::binary);
    if (!in) return {};
    std::string line;
    if (!std::getline(in, line)) return {};
    while (!line.empty() &&
           (line.back() == '\n' || line.back() == '\r' || line.back() == ' ' ||
            line.back() == '\t')) {
      line.pop_back();
    }
    const auto first = line.find_first_not_of(" \t");
    if (first == std::string::npos) return {};
    line.erase(0, first);
    if (line.empty()) return {};
#ifdef _WIN32
    int wide = MultiByteToWideChar(CP_UTF8, 0, line.c_str(), -1, nullptr, 0);
    if (wide <= 0) return {};
    std::wstring out(static_cast<size_t>(wide - 1), L'\0');
    if (!MultiByteToWideChar(CP_UTF8, 0, line.c_str(), -1, out.data(), wide)) {
      return {};
    }
    return std::filesystem::path(out);
#else
    return std::filesystem::path(line);
#endif
  }

  static void WriteRememberedGamePath(const std::filesystem::path& dir) {
#ifdef _WIN32
    const std::wstring wide = dir.wstring();
    int utf8 = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, nullptr, 0,
                                   nullptr, nullptr);
    if (utf8 <= 0) return;
    std::string out(static_cast<size_t>(utf8 - 1), '\0');
    if (!WideCharToMultiByte(CP_UTF8, 0, wide.c_str(), -1, out.data(), utf8,
                             nullptr, nullptr)) {
      return;
    }
    std::ofstream(RememberedGamePathFile(),
                  std::ios::binary | std::ios::trunc)
        << out << '\n';
#else
    std::ofstream(RememberedGamePathFile(),
                  std::ios::binary | std::ios::trunc)
        << dir.string() << '\n';
#endif
  }

#ifdef _WIN32
  // Standard Windows file picker. Returns empty when cancelled.
  static std::filesystem::path PickGameDisc() {
    const HRESULT co = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    std::filesystem::path result;
    IFileOpenDialog* dlg = nullptr;
    if (SUCCEEDED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                   IID_PPV_ARGS(&dlg)))) {
      DWORD opts = 0;
      dlg->GetOptions(&opts);
      dlg->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST | FOS_FILEMUSTEXIST);
      const COMDLG_FILTERSPEC types[] = {
          {L"Gears of War 2 disc image or default.xex", L"*.iso;default.xex"},
          {L"All files", L"*.*"},
      };
      dlg->SetFileTypes(2, types);
      dlg->SetTitle(L"Select your Gears of War 2 disc image (.iso), or default.xex in your game folder");
      IShellItem* item = nullptr;
      if (SUCCEEDED(dlg->Show(nullptr)) && SUCCEEDED(dlg->GetResult(&item))) {
        PWSTR path = nullptr;
        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &path))) {
          result = path;
          CoTaskMemFree(path);
        }
        item->Release();
      }
      dlg->Release();
    }
    if (SUCCEEDED(co)) CoUninitialize();
    return result;
  }

  struct GamePick {
    std::filesystem::path game_folder;
    bool error_shown = false;
  };

  static GamePick GameFolderFromPick(const std::filesystem::path& picked) {
    namespace disc = rex::glue::disc_install;
    switch (disc::ClassifyPick(picked)) {
      case disc::PickKind::kGameExecutable:
        return {WithXex(picked.parent_path())};
      case disc::PickKind::kIso: {
        const disc::InstallResult result = disc::InstallFromIso(picked, AppHome());
        if (!result.error.empty()) {
          MessageBoxW(nullptr, result.error.c_str(), L"Gears of War 2", MB_OK | MB_ICONWARNING);
          return {{}, true};
        }
        if (result.cancelled) return {};
        return {WithXex(result.game_folder)};
      }
      case disc::PickKind::kOther:
        break;
    }
    return {};
  }

  // Asks once. On a valid pick the choice is remembered and used; otherwise
  // explains the requirement and returns the fallback for a clean runtime failure.
  static std::filesystem::path PromptAndRememberGameFolder(
      const std::filesystem::path& fallback) {
    const GamePick pick = GameFolderFromPick(PickGameDisc());
    if (const auto& hit = pick.game_folder; !hit.empty()) {
      WriteRememberedGamePath(hit);
      REXLOG_INFO("gow2 content root chosen by the player: {}", PathUtf8(hit));
      return hit;
    }
    if (!pick.error_shown) {
      MessageBoxW(nullptr,
                  L"Gears of War 2 needs your own game files to run.\n\n"
                  L"Choose the .iso of your own retail disc, or default.xex in a folder "
                  L"that also has GearGame.",
                  L"Gears of War 2", MB_OK | MB_ICONWARNING);
    }
    return fallback;
  }
#endif

  static std::filesystem::path ResolveContentRoot(const std::filesystem::path& given) {
    std::error_code ec;
#ifdef _WIN32
    if (std::filesystem::is_regular_file(given, ec) &&
        rex::glue::disc_install::ClassifyPick(given) == rex::glue::disc_install::PickKind::kIso) {
      const GamePick pick = GameFolderFromPick(given);
      if (const auto& hit = pick.game_folder; !hit.empty()) {
        WriteRememberedGamePath(hit);
        REXLOG_INFO("gow2 content root from the disc image {}: {}", PathUtf8(given), PathUtf8(hit));
        return hit;
      }
    }
    ec.clear();
#endif
    if (!given.empty() && std::filesystem::exists(given, ec)) {
      if (auto hit = WithXex(given); !hit.empty()) return hit;
    }
    if (const auto remembered = ReadRememberedGamePath(); !remembered.empty()) {
      ec.clear();
      if (std::filesystem::exists(remembered, ec)) {
        if (auto hit = WithXex(remembered); !hit.empty()) {
          if (hit != given) {
            REXLOG_INFO("gow2 content root from gow2_game_path.txt: {}",
                        PathUtf8(hit));
          }
          return hit;
        }
      }
    }
    std::filesystem::path dir = AppHome();
    for (int depth = 0; !dir.empty(); ++depth) {
      if (auto hit = WithXex(dir); !hit.empty()) {
        if (hit != given) REXLOG_INFO("gow2 found content root {}", PathUtf8(hit));
        return hit;
      }
      if (depth >= 4) break;
      auto parent = dir.parent_path();
      if (parent == dir) break;
      dir = parent;
    }
#ifdef _WIN32
    return PromptAndRememberGameFolder(given);
#else
    return given;
#endif
  }

  static bool IsSetByPlayer(const char* name) {
    return rex::cvar::GetFlagSource(name) != rex::cvar::Source::kDefault;
  }

  static bool SetIfUnset(const char* name, const std::string& value) {
    if (IsSetByPlayer(name)) return false;
    return rex::cvar::SetFlagByName(name, value);
  }

  // An explicit d3d12_adapter in gow2.toml or on the command line wins over gow2_gpu.
  // On Linux ChooseRenderGpu picks a Vulkan device (d3d12_adapter does not exist there, so that SetIfUnset is a no-op); on Android it picks nothing (index -1).
  static void PickRenderGpu() {
    const rex::glue::GpuChoice gpu = rex::glue::ChooseRenderGpu();
    if (gpu.index >= 0 && SetIfUnset("d3d12_adapter", std::to_string(gpu.index))) {
      REXLOG_INFO("gow2 d3d12_adapter -> {} ({}; {})", gpu.index, gpu.name, gpu.reason);
    }
    // Vulkan names its devices like DXGI: the same GPU when gpu_backend is vulkan.
    if (gpu.index >= 0 && SetIfUnset("vulkan_device_name", gpu.name)) {
      REXLOG_INFO("gow2 vulkan_device_name -> '{}' (used when gpu_backend is vulkan)", gpu.name);
    }
    // Internal resolution follows the GPU unless the player set resolution_scale:
    // 720p on an integrated GPU, 1440p on a dedicated one.
    if (gpu.index >= 0 && SetIfUnset("resolution_scale", gpu.integrated ? "1" : "2")) {
      REXLOG_INFO("gow2 resolution_scale -> {} ({}, set resolution_scale in gow2.toml to change)",
                  gpu.integrated ? 1 : 2, gpu.integrated ? "integrated GPU" : "dedicated GPU");
    }
    // Anisotropic filtering follows the GPU unless the player set anisotropic_override:
    // 2x on an integrated GPU, 8x on a dedicated one.
    if (gpu.index >= 0 && SetIfUnset("anisotropic_override", gpu.integrated ? "2" : "4")) {
      REXLOG_INFO("gow2 anisotropic_override -> {} ({}, set anisotropic_override in gow2.toml to change)",
                  gpu.integrated ? 2 : 4, gpu.integrated ? "integrated GPU" : "dedicated GPU");
    }
    // Re-uploading every CPU-written page at each frame end (the SDK's desktop default) is a copy and
    // two buffer barriers per draw that needs one: ~400 a frame in the chapter 2 hospital, half the
    // frame on an RX 7800 XT (122 -> 240 fps unlocked). The memory watches still catch CPU writes;
    // Android and Xenia have it off.
    if (gpu.index >= 0 && SetIfUnset("clear_memory_page_state", "false")) {
      REXLOG_INFO("gow2 clear_memory_page_state -> false (set it in gow2.toml to change)");
    }
  }

  // GearUIScene_Base.UpdateScenePlayerState shows "Too many profile sessions" with more than two signed-in
  // profiles, and its accept handler keeps the box open while they stay signed in: the menus never come back.
  static void ClampLocalUsers() {
    const int limit = rex::cvar::Query<bool>("gow2_split4") ? 4 : 2;
    if (rex::cvar::Query<int32_t>("local_users") <= limit) return;
    rex::cvar::SetFlagByName("local_users", std::to_string(limit));
    REXLOG_INFO("gow2 local_users -> {} (the game's signed-in player limit{}; see gow2_split4)",
                limit, limit == 2 ? " without gow2_split4" : "");
  }

  // Before PrepareWidescreen: the automatic aspect depends on it.
  static void PrepareNativeRenderer() {
    if (!rex::glue::NativeRendererActive()) return;
    SetIfUnset("gpu_native_surfaces", "true");
    SetIfUnset("gpu_native_resolves", "true");
    // A dropped EDRAM ownership transfer leaves a render target with stale or garbage data: black blocks on
    // characters in cinematics (#78). Keeping them all measured no frame rate cost on PC (ch05, 1440p FSR 4);
    // phones keep the default until it is measured on a tiled GPU, where native is on by default.
#if !defined(__ANDROID__)
    SetIfUnset("gpu_native_keep_transfers", "all");
#endif
    REXLOG_INFO("gow2 native renderer on (gow2_native_renderer '{}'; set gow2_native_renderer = \"off\" in gow2.toml "
                "to change)", rex::cvar::Query<std::string>("gow2_native_renderer"));
  }

  // Coalesced tweaks (mouse look, key prompts) work on a cached copy of the player's own bundles.
  // Runs from OnPreSetup: OnConfigurePaths comes before gow2.toml is loaded and before logging,
  // and the overrides must be live before the runtime mounts the game folder.
  void PrepareCoalesced() {
    rex::glue::CoalescedOptions options = rex::glue::CoalescedOptionsFromCvars();
    rex::glue::RememberBakedBindings(options.native_bindings);
    rex::glue::RememberMouseButtonSwap(options.swap_mouse_buttons);
    const rex::glue::CoalescedResult coalesced =
        rex::glue::PrepareCoalescedOverrides(game_data_root_, cache_root_, options);
#ifdef _WIN32
    _putenv_s("GOW2_VFS_OVERRIDES", coalesced.overrides.c_str());
#else
    setenv("GOW2_VFS_OVERRIDES", coalesced.overrides.c_str(), 1);
#endif
    if (!coalesced.summary.empty()) REXLOG_INFO("{}", coalesced.summary);
    coalesced_hashes_ = coalesced.hashes;
  }

  void PrepareLanguage() {
    const auto user_language =
        static_cast<uint32_t>(std::strtoul(rex::cvar::GetFlagByName("user_language").c_str(), nullptr, 10));
    const rex::glue::VoiceLanguageSetup setup = rex::glue::PrepareVoiceLanguage(
        game_data_root_, cache_root_, user_language, rex::cvar::Query<std::string>("gow2_voice_language"));
    if (setup.text_missing) {
      rex::cvar::SetFlagByName("user_language", "1");
      REXLOG_WARN("LANGUAGE user_language {} is not on this disc; English is used for this launch", user_language);
    }
#ifdef _WIN32
    _wputenv_s(L"GOW2_VFS_OVERRIDES_FILE", setup.overrides_file.wstring().c_str());
#else
    if (setup.overrides_file.empty()) {
      unsetenv("GOW2_VFS_OVERRIDES_FILE");
    } else {
      setenv("GOW2_VFS_OVERRIDES_FILE", setup.overrides_file.c_str(), 1);
    }
#endif
    if (setup.failed) {
      REXLOG_WARN("{}", setup.summary);
    } else {
      REXLOG_INFO("{}", setup.summary);
    }
    voice_overrides_file_ = setup.overrides_file;
  }

  void PrepareMods() {
    const std::filesystem::path mods_root = rex::filesystem::GetExecutablePath().parent_path() / "mods";
    mods_setup_ = rex::glue::mods::Prepare(game_data_root_, cache_root_, mods_root, voice_overrides_file_);
    for (const std::string& line : mods_setup_.log_lines) REXLOG_INFO("{}", line);
    for (const std::string& line : mods_setup_.warnings) REXLOG_WARN("{}", line);
    if (!mods_setup_.active) return;
#ifdef _WIN32
    _wputenv_s(L"GOW2_VFS_OVERRIDES_FILE", mods_setup_.overrides_file.wstring().c_str());
#else
    if (mods_setup_.overrides_file.empty()) {
      unsetenv("GOW2_VFS_OVERRIDES_FILE");
    } else {
      setenv("GOW2_VFS_OVERRIDES_FILE", mods_setup_.overrides_file.c_str(), 1);
    }
#endif
    coalesced_hashes_.insert(coalesced_hashes_.end(), mods_setup_.hashes.begin(), mods_setup_.hashes.end());
    mod_texture_folders_ = mods_setup_.texture_folders;
  }

  // The temporal upscalers scale the finished frame to the screen size and skip every frame while
  // it is unknown. GOW2_TARGET_W/H set by the player win.
  static void SetUpscaleTarget() {
#ifdef _WIN32
    DEVMODEW dm{};
    dm.dmSize = sizeof(dm);
    const bool have = EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm) && dm.dmPelsHeight;
    if (!std::getenv("GOW2_TARGET_W"))
      _putenv_s("GOW2_TARGET_W", std::to_string(have ? dm.dmPelsWidth : 1920).c_str());
    if (!std::getenv("GOW2_TARGET_H"))
      _putenv_s("GOW2_TARGET_H", std::to_string(have ? dm.dmPelsHeight : 1080).c_str());
#endif
  }

  // The game hash-checks the Coalesced bundles; the edited copies' hashes go into its table once the
  // XEX is in memory and before any game code runs.
  void OnPostLoadXexImage() override { rex::glue::PatchHashSec(coalesced_hashes_); }

#if defined(__ANDROID__)
  // A device found at launch becomes this launch's default value, so the settings overlay's
  // "Save to config" does not write it to gow2.toml for a later launch without that device.
  static void SetLaunchDefault(const char* name, const std::string& value) {
    if (rex::cvar::GetFlagSource(name) != rex::cvar::Source::kDefault) return;
    if (!rex::cvar::SetFlagByName(name, value)) return;
    for (rex::cvar::FlagEntry& entry : rex::cvar::GetRegistry()) {
      if (entry.name != name) continue;
      entry.default_value = entry.getter();
      entry.source = rex::cvar::Source::kDefault;
      return;
    }
  }

  // On a phone the keyboard/mouse driver runs only when a keyboard or mouse is attached at launch;
  // a mouse also turns the camera (through the native mouse path when gow2_mouse_aim allows it).
  static void UseAttachedKeyboardAndMouse() {
    const bool keyboard = rex::glue::PhysicalKeyboardConnected();
    const bool mouse = rex::glue::ExternalMouseConnected();
    if (keyboard || mouse) SetLaunchDefault("mnk_mode", "true");
    if (mouse) SetLaunchDefault("mnk_mouse", "true");
    REXLOG_INFO("INPUTDEV keyboard {}, mouse {} -> mnk_mode {}, mnk_mouse {}",
                keyboard ? "connected" : "not connected", mouse ? "connected" : "not connected",
                rex::cvar::Query<bool>("mnk_mode") ? "on" : "off",
                rex::cvar::Query<bool>("mnk_mouse") ? "on" : "off");
  }

  void AddTouchControls(rex::RuntimeConfig& config) {
    touch_ = rex::glue::CreateTouchControls(rex::glue::TouchscreenPresent());
    rex::glue::AddTouchDriver(config, touch_);
  }
#endif

  void OnPreSetup(rex::RuntimeConfig& config) override {
    if (!settings_startup_message_.empty()) {
      if (settings_startup_warning_) {
        REXLOG_WARN("gow2 settings: {}", settings_startup_message_);
      } else {
        REXLOG_INFO("gow2 settings: {}", settings_startup_message_);
      }
    }
    rex::glue::options_actions::WaitForPreviousInstance();
#if !defined(__ANDROID__)
    rex::glue::update_install::CleanupAfterUpdate();
    if (rex::cvar::Query<bool>("gow2_update_auto_install")) {
      const auto tag = rex::glue::update_install::ReadyStagedTag();
      if (tag && rex::glue::update::IsNewer(*tag, rex::glue::update::CurrentVersion())) {
        REXLOG_INFO("UPDATEINSTALL applying staged update {} at startup", *tag);
        std::string error;
        if (rex::glue::update_install::ApplyStagedUpdate(&error)) {
          if (!rex::glue::options_actions::RestartGame())
            REXLOG_WARN("UPDATEINSTALL could not restart after applying {}", *tag);
          std::exit(0);
        }
        REXLOG_WARN("UPDATEINSTALL startup apply failed {}: {}", *tag, error);
      }
    }
#endif
#if defined(__ANDROID__)
    UseAttachedKeyboardAndMouse();
    AddTouchControls(config);
    // A windowed SDL window keeps the status bar on screen (issue #40); fullscreen hides the system bars.
    SetLaunchDefault("fullscreen", "true");
    // Uncapped, the GPU runs at 99 % until the phone throttles it to a third of its clock; a 45 fps cap
    // keeps headroom, and the player can still pick 30, 60 or Off.
    SetLaunchDefault("gow2_unlock_fps", "true");
    SetLaunchDefault("gow2_fps_cap", "45");
    SetLaunchDefault("gow2_fps_cap_adaptive", "true");
    // One pass instead of FSR 1's EASU + RCAS.
    SetLaunchDefault("present_effect", "sgsr");
    // Rendering the scene at 75 % cuts GPU work per frame by 14 % on an S25 Ultra.
    SetLaunchDefault("gow2_render_scale", "75");
    const bool unlock_fps = rex::cvar::Query<bool>("gow2_unlock_fps");
    if (unlock_fps) SetLaunchDefault("present_android_frame_rate", "0");
    // Each occlusion query ends the render pass twice; off cut GPU work 6-12 % with no visible change.
    SetIfUnset("occlusion_query_enable", "false");
    // Mali has no fillModeNonSolid (issue #27); without the requirement line and point polygon modes draw filled.
    SetIfUnset("vulkan_require_fill_mode_non_solid", "false");
    REXLOG_INFO("DISPLAY frame rate hint {} Hz (gow2_unlock_fps {})",
                rex::cvar::Query<int32_t>("present_android_frame_rate"), unlock_fps);
#else
    SetIfUnset("mnk_mode", "true");
#endif
    rex::glue::PrepareNativeMouseAim();
    ClampLocalUsers();
    PrepareNativeRenderer();
    rex::glue::PrepareWidescreen();
    PrepareCoalesced();
    PrepareLanguage();
    PrepareMods();
    LogGameExecutableIdentity();
#ifdef _WIN32
    rex::glue::PrepareKeycapPack();
    ApplyTexturePack();
#endif
    PickRenderGpu();
    SetUpscaleTarget();
    rex::glue::EnableSystemLinkForCoop();
    config.gpu_plugin = "xenos";
    // Guest content names are raw bytes; the runtime's UTF-8 decoder throws on a bad lead byte.
    rex::glue::InstallUtf8Guard();
    rex::glue::InstallXamInputGuard();
    rex::glue::InstallDiscErrorSilencer();
    // Last: it installs the unhandled-exception filter; the others only observe first-chance events.
    rex::glue::InstallCrashWatch();
    ConfigurePcOptionsEntry();
  }

#ifdef _WIN32
  // The chosen pack outranks gow2.toml but not the command line (build-keycaps.ps1 passes texture_pack_dir).
  // The GPU plugin usually registers texture_replace and texture_pack_dir after this runs; it then reads
  // REX_* with the same ranking.
  static void SetTextureCvar(const char* name, const char* env, const std::string& value) {
    if (rex::cvar::GetFlagSource(name) == rex::cvar::Source::kCommandLine) {
      REXLOG_WARN("TEXPACK {} from the command line wins over gow2_texture_pack", name);
      return;
    }
    if (rex::cvar::GetFlagInfo(name)) rex::cvar::SetFlagByName(name, value);
    _putenv_s(env, value.c_str());
  }

  // gow2_texture_pack outranks texture_replace / texture_pack_dir; empty leaves them as gow2.toml says.
  // Mod texture folders (later mods first) are prepended so they win over the chosen pack.
  void ApplyTexturePack() {
    const std::string choice = rex::cvar::Query<std::string>("gow2_texture_pack");
    const std::filesystem::path exe_dir = rex::filesystem::GetExecutablePath().parent_path();
    auto pack = rex::glue::texture_packs::ResolvePack(choice, exe_dir);
    // An empty REX_ variable is no variable: the old folder goes in by its full path.
    if (pack.pack_dir && pack.pack_dir->empty()) pack.pack_dir = PathUtf8(exe_dir / "textures");
    // Mod textures load even with the pack set to Off; the last folder takes the dumps.
    // ponytail: a texture_pack_dir set by hand in gow2.toml is replaced while a mod has textures.
    if (!mod_texture_folders_.empty()) {
      pack.replace = true;
      if (!pack.pack_dir) pack.pack_dir = PathUtf8(exe_dir / "textures");
    }
    if (pack.replace) SetTextureCvar("texture_replace", "REX_TEXTURE_REPLACE", *pack.replace ? "true" : "false");
    std::string pack_dir_value;
    for (const std::string& dir : mod_texture_folders_) pack_dir_value += dir + ';';
    if (pack.pack_dir) pack_dir_value += *pack.pack_dir;
    if (!pack_dir_value.empty()) SetTextureCvar("texture_pack_dir", "REX_TEXTURE_PACK_DIR", pack_dir_value);
    REXLOG_INFO("TEXPACK pack '{}' -> replace {} dir '{}'", choice,
                pack.replace ? (*pack.replace ? "on" : "off") : "from gow2.toml",
                pack_dir_value.empty() ? std::string("from gow2.toml") : pack_dir_value);
    WarnDumpIntoPack(choice);
    WarnVulkanSkipsTextures(pack.replace.value_or(false));
  }

  // Dumps land in the active pack root, where Build texture pack does not look. The GPU plugin usually
  // registers texture_dump after ApplyTexturePack, so OnPostSetup asks again once it exists.
  static void WarnDumpIntoPack(const std::string& choice) {
    static bool checked = false;
    if (checked || !rex::cvar::GetFlagInfo("texture_dump")) return;
    checked = true;
    if (choice.empty() || choice == "off" || choice == "textures" ||
        !rex::glue::texture_packs::IsPlainName(choice)) {
      return;
    }
    if (rex::cvar::GetFlagByName("texture_dump") != "true") return;
    REXLOG_WARN("TEXPACK texture_dump writes into texture_packs\\{}\\4D53082D\\dump; set Texture pack to Off "
                "so Build texture pack finds the dumps", choice);
  }

  // Texture replacement lives only in the Direct3D 12 texture cache (issue #46).
  static void WarnVulkanSkipsTextures(bool replace) {
    if (!replace || rex::cvar::Query<std::string>("gpu_backend") != "vulkan") return;
    REXLOG_WARN("TEXPACK texture packs and mod textures load only on Direct3D 12; with gpu_backend 'vulkan' "
                "the game draws its own textures");
  }
#endif

  static void ConfigurePcOptionsEntry() {
    const bool enabled = rex::glue::HostUiHooksAvailable() &&
                         rex::cvar::Query<bool>("gow2_pc_options_entry");
    if (enabled) SetIfUnset("xam_device_selector_ui_command", "gow2_pc_options_modal");
    const bool active = enabled && rex::cvar::GetFlagByName("xam_device_selector_ui_command") ==
                                      "gow2_pc_options_modal";
    REXLOG_INFO("PCOPTIONS Options-menu entry {}", active ? "on" : "off");
  }

  // The folder with user and cache in it: RecompLauncher's data folder, else %LOCALAPPDATA%\GearsOfWar2PC
  // on Windows. Empty keeps the SDK's folders.
  static std::filesystem::path DataHome() {
    if (const auto data = rex::glue::recomplauncher::DataDir(); !data.empty()) return data;
#ifdef _WIN32
    if (wchar_t local[MAX_PATH]{}; GetEnvironmentVariableW(L"LOCALAPPDATA", local, MAX_PATH)) {
      return std::filesystem::path(local) / L"GearsOfWar2PC";
    }
#endif
    return {};
  }

  void OnConfigureLogging(rex::LogConfig& config) override {
    if (const auto data = rex::glue::recomplauncher::DataDir(); !data.empty()) config.log_dir = data / "logs";
  }

  void OnConfigurePaths(rex::PathConfig& paths) override {
#if !defined(__ANDROID__)
    const rex::glue::user_config::ConfigDirInputs config_inputs = MakeConfigDirInputs();
    const std::filesystem::path config_dir = rex::glue::user_config::ChooseConfigDir(config_inputs);
    const rex::glue::user_config::PrepareResult config_result =
        rex::glue::user_config::PrepareConfigFile(
            config_dir, config_inputs.launcher_data.empty() ? config_inputs.exe_dir : config_dir);
    rex::glue::user_config::MigrateGamePathFile(config_dir, AppHome());
    user_config_dir_ = config_dir;
    // Shipped defaults load first; the SDK loads paths.config_path next and the player's values win.
    rex::cvar::LoadConfig(config_inputs.exe_dir / "gow2.default.toml");
    paths.config_path = config_result.config_path;
    settings_startup_warning_ = !config_result.error.empty();
    settings_startup_message_ = SettingsStartupMessage(config_result, config_inputs.exe_dir);
#endif
    if (paths.game_data_root.empty()) {
      const std::string game = rex::cvar::Query<std::string>("game");
      paths.game_data_root = std::filesystem::path(std::u8string(game.begin(), game.end()));
    }
    // Find the disc folder next to the exe so a double-click boots without --game_data_root.
    paths.game_data_root = ResolveContentRoot(paths.game_data_root);
    paths.update_data_root = paths.game_data_root / "$SystemUpdate";
    // An explicit --user_data_root (cache then defaults to its cache folder) or --cache_root wins:
    // one PC can run several instances, each with its own saves, profile and shader cache.
    if (const std::filesystem::path base = DataHome(); !base.empty()) {
      const bool own_user_root = IsSetByPlayer("user_data_root");
      if (!own_user_root) paths.user_data_root = base / "user";
      if (!own_user_root && !IsSetByPlayer("cache_root")) paths.cache_root = base / "cache";
      std::error_code ec;
      std::filesystem::create_directories(paths.cache_root, ec);
      std::filesystem::create_directories(paths.user_data_root, ec);
    }
    game_data_root_ = paths.game_data_root;
    cache_root_ = paths.cache_root;
    options_paths_.config_path = paths.config_path;
  }

  static void ReportSaveDir(const rex::glue::SaveDirChoice& saves) {
    if (saves.summary.empty()) return;
    if (saves.is_warning) {
      REXLOG_WARN("{}", saves.summary);
      rex::ShowSimpleMessageBox(rex::SimpleMessageBoxType::Warning, saves.summary);
      return;
    }
    REXLOG_INFO("{}", saves.summary);
  }

  // The command line outranks gow2.toml: a test instance's --user_data_root keeps its own saves
  // even when gow2.toml points gow2_save_dir at the player's cloud folder. RecompLauncher backs up its own
  // data folder, so the saves stay there.
  static bool UserDataRootOutranksSaveDir() {
    if (!rex::glue::recomplauncher::DataDir().empty()) return true;
    return rex::cvar::GetFlagSource("user_data_root") > rex::cvar::GetFlagSource("gow2_save_dir");
  }

  static void ReportSaveDirOutranked(const std::filesystem::path& user_data_root) {
    if (rex::glue::SaveDirSetting().empty()) return;
    const std::u8string root = user_data_root.u8string();
    REXLOG_INFO("gow2_save_dir ignored: --user_data_root or RecompLauncher keeps saves, profile settings "
                "and achievements in {}",
                std::string(root.begin(), root.end()));
  }

  // gow2.toml is loaded by now (OnConfigurePaths runs before it), and the runtime is not built yet.
  rex::PathConfig FinalizePaths(const rex::PathConfig& defaults) {
    rex::PathConfig paths = defaults;
    if (UserDataRootOutranksSaveDir()) {
      ReportSaveDirOutranked(paths.user_data_root);
      options_paths_ = {paths.config_path, paths.user_data_root};
      rex::glue::options::UpdatePcOptionsPaths(options_paths_);
      return paths;
    }
#if defined(__ANDROID__)
    const std::filesystem::path save_folder = paths.config_path.parent_path();
#else
    const std::filesystem::path save_folder = AppHome();
#endif
    const rex::glue::SaveDirChoice saves = rex::glue::ChooseUserDataRoot(
        rex::glue::SaveDirSetting(), paths.user_data_root, paths.cache_root, save_folder);
    ReportSaveDir(saves);
    PinMachineXuid(paths.user_data_root, saves.user_data_root != paths.user_data_root);
    paths.user_data_root = saves.user_data_root;
    options_paths_ = {paths.config_path, paths.user_data_root};
    rex::glue::options::UpdatePcOptionsPaths(options_paths_);
    return paths;
  }

  std::optional<rex::PathConfig> OnFinalizePaths(const rex::PathConfig& defaults,
                                                 std::function<void(rex::PathConfig)> resume) override {
    const rex::PathConfig paths = FinalizePaths(defaults);
#ifdef _WIN32
    if (OpenLauncher(paths, std::move(resume))) return std::nullopt;
#else
    (void)resume;
#endif
    return paths;
  }

#ifdef _WIN32
  // Play resumes start-up from the event loop, outside the overlay's ImGui frame.
  bool OpenLauncher(const rex::PathConfig& paths, std::function<void(rex::PathConfig)> resume) {
    if (!rex::glue::launcher::ShouldShowLauncher(rex::cvar::Query<bool>("gow2_launcher"),
                                                 rex::cvar::Query<int32_t>("gow2_wait_pid"))) {
      return false;
    }
    auto play = [this, paths, resume] {
      REXLOG_INFO("LAUNCHER continuing into the game");
      app_context().CallInUIThreadDeferred([paths, resume] { resume(paths); });
    };
    auto quit = [this] {
      app_context().CallInUIThreadDeferred([this] {
        if (window()) window()->RequestClose();
      });
    };
    if (!rex::glue::options::OpenPcOptionsLauncher(std::move(play), std::move(quit))) return false;
    REXLOG_INFO("LAUNCHER shown (gow2_launcher=false skips it)");
    return true;
  }
#endif

  static uint64_t RandomXuidBits() {
    std::random_device device;
    return (uint64_t{device()} << 32) | device();
  }

  static std::string PathUtf8(const std::filesystem::path& path) {
    const std::u8string text = path.u8string();
    return std::string(text.begin(), text.end());
  }

  // Patch 0010 keeps the System Link XUID in the user data folder, which gow2_save_dir may point at
  // a folder several PCs sync: the XUID stays in this PC's default folder and reaches 0010 as
  // user_xuid, so two PCs never join one session under the same XUID.
  static void PinMachineXuid(const std::filesystem::path& machine_root, bool user_root_moved) {
    const bool link_active = rex::cvar::GetFlagByName("net_link_active") == "true";
    const bool xuid_set = !rex::cvar::GetFlagByName("user_xuid").empty();
    if (!rex::glue::ShouldPinMachineXuid(user_root_moved, link_active, xuid_set)) return;
    const rex::glue::MachineXuid machine =
        rex::glue::LoadOrCreateMachineXuid(machine_root, RandomXuidBits);
    const std::string file = PathUtf8(machine_root / rex::glue::kMachineXuidFileName);
    if (!rex::cvar::SetFlagByName("user_xuid", machine.xuid)) {
      REXLOG_WARN("Could not set user_xuid to this PC's System Link XUID {} ({})", machine.xuid, file);
      return;
    }
    REXLOG_INFO("System Link XUID {} {} {}: it stays on this PC, gow2_save_dir moves only the saves",
                machine.xuid, machine.created ? "made and kept in" : "read from", file);
    if (!machine.saved) {
      REXLOG_WARN("Could not write {}: the System Link XUID {} lasts this run only", file, machine.xuid);
    }
  }

  // Override virtual hooks for customization:
  // void OnPostInitLogging() override {}
  // void OnLoadXexImage(std::string& xex_image) override {}
  void OnPostSetup() override {
    rex::glue::InstallNativeMouseAim(window());
    rex::glue::InstallNativeKeys(window());
    rex::glue::InstallAudioVolume();
    rex::glue::InstallFrameStats();
#ifdef _WIN32
    WarnDumpIntoPack(rex::cvar::Query<std::string>("gow2_texture_pack"));
    rex::glue::InstallPromptSwap(game_data_root_);
    rex::glue::InstallInputActivityWatch(window());
#endif
#if defined(__ANDROID__)
    rex::glue::ApplySustainedPerformanceMode();
#endif
  }
  void OnConfigureFonts(ImFontAtlas* atlas) override {
    rex::glue::options::MergeOverlayFontGlyphs(atlas);
    rex::glue::options::AddOptionsFonts(atlas);
  }

  void OnCreateDialogs(rex::ui::ImGuiDrawer* drawer) override {
    fps_counter_ = rex::glue::CreateFpsCounter(drawer);
#if defined(__ANDROID__)
    touch_overlay_ = rex::glue::CreateTouchOverlay(drawer, touch_);
    const bool touch_controls = touch_ != nullptr;
#else
    const bool touch_controls = false;
#endif
    options_overlay_ = rex::glue::options::CreateOptionsOverlay(drawer, options_paths_, touch_controls);
  }

  static void CloseHostPortsBeforeExit() {
    auto& host = rex::glue::options_actions::Host();
    if (!rex::cvar::Query<bool>("gow2_host_close_on_exit")) return;
    host.StopBlocking(15000);
  }

  bool OnWindowCloseRequested() override {
    CloseHostPortsBeforeExit();
    return true;
  }

  void OnShutdown() override {
#ifdef _WIN32
    rex::glue::texture_pack_builder::Shutdown();
#endif
    rex::glue::options::ClosePcOptionsForShutdown();
    CloseHostPortsBeforeExit();
    options_overlay_.reset();
    fps_counter_.reset();
#if defined(__ANDROID__)
    touch_overlay_.reset();
#endif
  }
  // std::unique_ptr<rex::ui::ImGuiDialog> CreateAchievementsOverlay() override;
  // std::unique_ptr<rex::ui::AchievementNotificationDialog>
  // CreateAchievementNotificationDialog() override;
  // void OnShutdown() override {}

 private:
#if !defined(__ANDROID__)
#ifdef _WIN32
  static std::filesystem::path ReadWindowsEnvironmentPath(const wchar_t* name) {
    const DWORD size = GetEnvironmentVariableW(name, nullptr, 0);
    if (!size) return {};
    std::wstring value(size, L'\0');
    const DWORD length = GetEnvironmentVariableW(name, value.data(), size);
    if (!length || length >= size) return {};
    value.resize(length);
    return value;
  }
#else
  static std::filesystem::path ReadPosixEnvironmentPath(const char* name) {
    const char* value = std::getenv(name);
    return value && *value ? std::filesystem::path(value) : std::filesystem::path{};
  }
#endif

  static std::string SettingsOrigin(const rex::glue::user_config::PrepareResult& result,
                                    const std::filesystem::path& exe_dir) {
    if (result.migrated) return "moved from " + PathUtf8(exe_dir / "gow2.toml");
    return result.created ? "created" : "existing";
  }

  static std::string SettingsStartupMessage(const rex::glue::user_config::PrepareResult& result,
                                            const std::filesystem::path& exe_dir) {
    std::string message = PathUtf8(result.config_path) + " " + SettingsOrigin(result, exe_dir);
    if (!result.error.empty()) message += " error: " + result.error;
    return message;
  }

  static rex::glue::user_config::ConfigDirInputs MakeConfigDirInputs() {
    rex::glue::user_config::ConfigDirInputs inputs;
    inputs.exe_dir = rex::filesystem::GetExecutablePath().parent_path();
    inputs.launcher_data = rex::glue::recomplauncher::DataDir();
    std::error_code ec;
    inputs.portable = std::filesystem::exists(inputs.exe_dir / "portable.txt", ec) && !ec;
#ifdef _WIN32
    inputs.gow2_home = ReadWindowsEnvironmentPath(L"GOW2_HOME");
    inputs.local_app_data = ReadWindowsEnvironmentPath(L"LOCALAPPDATA");
    inputs.windows = true;
#else
    inputs.gow2_home = ReadPosixEnvironmentPath("GOW2_HOME");
    inputs.xdg_config_home = ReadPosixEnvironmentPath("XDG_CONFIG_HOME");
    inputs.home = ReadPosixEnvironmentPath("HOME");
#endif
    return inputs;
  }
#endif

  // Releases other than the US retail disc this port was recompiled from can crash at random (issue #34).
  void LogGameExecutableIdentity() {
    const auto identity =
        rex::glue::xex_identity::DescribeXex(rex::glue::xex_identity::HashFile(game_data_root_ / "default.xex"));
    if (identity.is_us_retail) {
      REXLOG_INFO("{}", identity.text);
    } else {
      REXLOG_WARN("{}", identity.text);
    }
  }

  rex::glue::options::GamePaths options_paths_;
  std::unique_ptr<rex::ui::ImGuiDialog> options_overlay_;
  std::unique_ptr<rex::ui::ImGuiDialog> fps_counter_;
  std::filesystem::path game_data_root_;
  std::filesystem::path cache_root_;
  std::filesystem::path voice_overrides_file_;
  inline static std::filesystem::path user_config_dir_;
  std::string settings_startup_message_;
  bool settings_startup_warning_ = false;
  rex::glue::mods::Setup mods_setup_;
  std::vector<std::string> mod_texture_folders_;
  std::vector<rex::glue::HashSecEntry> coalesced_hashes_;
#if defined(__ANDROID__)
  std::shared_ptr<rex::glue::TouchControls> touch_;
  std::unique_ptr<rex::ui::ImGuiDialog> touch_overlay_;
#endif
};
