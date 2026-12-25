// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
// What RecompLauncher (https://recomplauncher.com) tells a game it starts. Without its environment
// variables nothing here changes how the game behaves.
#pragma once

#include <cstdlib>
#include <filesystem>
#include <string_view>

namespace rex::glue::recomplauncher {

constexpr bool IsLauncherValue(std::string_view value) { return value == "1"; }

// RECOMPLAUNCHER=1: the launcher installs and updates the game, so the game must not update itself.
inline bool Active() {
  const char* value = std::getenv("RECOMPLAUNCHER");
  return value && IsLauncherValue(value);
}

// RECOMPLAUNCHER_DATA: the one folder for everything the game writes. Empty outside the launcher.
inline std::filesystem::path DataDir() {
#ifdef _WIN32
  const wchar_t* value = _wgetenv(L"RECOMPLAUNCHER_DATA");
#else
  const char* value = std::getenv("RECOMPLAUNCHER_DATA");
#endif
  return value ? std::filesystem::path(value) : std::filesystem::path{};
}

}  // namespace rex::glue::recomplauncher
