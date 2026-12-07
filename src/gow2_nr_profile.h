// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
// Neural filter sweet spot profile: measured on an RX 7800 XT at 1440p.
#pragma once
#include <array>
#include <string_view>
namespace rex::glue::nr_profile {
struct RowValue { std::string_view row; std::string_view value; };
// Measured on an RX 7800 XT at 1440p; rows are Options menu ids (upscaler is the composite row).
inline constexpr std::array<RowValue, 6> kSweetSpot{{
    {"upscaler", "fsr4"},
    {"gow2_render_scale", "75"},
    {"gow2_frame_generation", "fsr3"},
    {"gow2_nr", "true"},
    {"gow2_nr_small", "true"},
    {"gow2_nr_intensity", "1"},
}};
}
