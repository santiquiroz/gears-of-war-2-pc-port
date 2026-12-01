// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 the gow2-recomp contributors
#pragma once

#include <string_view>

namespace rex::glue::options {

inline bool CanEditPreloadingOption(std::string_view id, std::string_view enabled) {
  const bool budget = id == "gow2_precache_budget_mb" || id == "gow2_precache_startup_ms";
  return !budget || enabled == "true";
}

}  // namespace rex::glue::options
