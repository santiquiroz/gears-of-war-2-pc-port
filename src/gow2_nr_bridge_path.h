// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
// Location of the user-installed neural-filter bridge (never shipped with the port).
#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace rex::glue::options {

inline std::filesystem::path NeuralFilterBridgePath(std::string_view configured_dir,
                                                    std::string_view local_app_data) {
  if (!configured_dir.empty())
    return std::filesystem::path(std::string(configured_dir)) / "acu_nr_bridge.dll";
  if (local_app_data.empty()) return {};
  return std::filesystem::path(std::string(local_app_data)) / "GearsOfWar2PC" / "nr" /
         "acu_nr_bridge.dll";
}

}  // namespace rex::glue::options
