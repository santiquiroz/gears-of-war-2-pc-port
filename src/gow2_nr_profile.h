// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
#pragma once
#include <array>
#include <string_view>
namespace rex::glue::nr_profile {
struct RowValue { std::string_view row; std::string_view value; };
// Measured on an RX 7800 XT (scripts/perf-variants.ps1 -Set pacing): every variant held the refresh rate, the lighter network costs 6.6 ms vs 12.3, and frame generation added nothing once the game fills the refresh. Rows are Options menu ids (upscaler is the composite row).
inline constexpr std::array<RowValue, 8> kSweetSpot{{
    {"upscaler", "fsr4"},
    {"gow2_frame_generation", "off"},
    {"gow2_nr", "true"},
    {"gow2_nr_small", "true"},
    {"gow2_nr_intensity", "1"},
    {"vsync", "true"},
    {"gow2_unlock_fps", "true"},
    {"gow2_fps_cap", "0"},
}};
}
