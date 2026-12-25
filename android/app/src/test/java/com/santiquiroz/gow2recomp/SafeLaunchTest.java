// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026, Santiago Quiroz Upegui and the gow2-recomp contributors
package com.santiquiroz.gow2recomp;

import static org.junit.Assert.assertArrayEquals;
import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertTrue;

import org.junit.Test;

public class SafeLaunchTest {
    @Test
    public void safeModePassesBaselineGraphicsFlags() {
        String[] flags = SafeLaunch.safeModeFlags();
        assertArrayEquals(new String[] {
                "--vulkan_sparse_shared_memory=false",
                "--resolution_scale=1",
                "--present_effect=bilinear",
                "--gow2_gfx_light_environment_shadows=off"
        }, flags);
    }

    @Test
    public void regularLaunchPassesNoneOfTheSafeFlags() {
        String[] args = SafeLaunch.buildArguments("/data/game", false);
        assertEquals(1, args.length);
        assertEquals("--game_data_root=/data/game", args[0]);
        for (String arg : args) {
            assertFalse(arg.contains("vulkan_sparse_shared_memory"));
            assertFalse(arg.contains("resolution_scale"));
            assertFalse(arg.contains("present_effect"));
            assertFalse(arg.contains("gow2_gfx_light_environment_shadows"));
        }
    }

    @Test
    public void safeLaunchKeepsGameDataRootFirst() {
        String[] args = SafeLaunch.buildArguments("/data/game", true);
        assertTrue(args.length > 1);
        assertEquals("--game_data_root=/data/game", args[0]);
        assertEquals(SafeLaunch.safeModeFlags().length + 1, args.length);
    }
}
