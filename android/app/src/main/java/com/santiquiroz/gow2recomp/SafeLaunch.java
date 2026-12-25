// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026, Santiago Quiroz Upegui and the gow2-recomp contributors
package com.santiquiroz.gow2recomp;

final class SafeLaunch {
    private SafeLaunch() {
    }

    static String[] safeModeFlags() {
        return new String[] {
                "--vulkan_sparse_shared_memory=false",
                "--resolution_scale=1",
                "--present_effect=bilinear",
                "--gow2_gfx_light_environment_shadows=off"
        };
    }

    static String[] buildArguments(String gameDir, boolean safeMode) {
        String root = "--game_data_root=" + gameDir;
        if (!safeMode) {
            return new String[] {root};
        }
        String[] safe = safeModeFlags();
        String[] args = new String[1 + safe.length];
        args[0] = root;
        System.arraycopy(safe, 0, args, 1, safe.length);
        return args;
    }
}
