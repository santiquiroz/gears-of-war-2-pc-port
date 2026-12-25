// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026, Santiago Quiroz Upegui and the gow2-recomp contributors
package com.santiquiroz.gow2recomp;

import static org.junit.Assert.assertArrayEquals;
import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertThrows;

import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;

import org.junit.Rule;
import org.junit.Test;
import org.junit.rules.TemporaryFolder;

public class LaunchSettingsTest {
    private static final String SAVED = "# player settings\r\n"
            + "vulkan_sparse_shared_memory = true\r\n"
            + "resolution_scale = 2\r\n"
            + "present_effect = \"fsr\" # keep filter\r\n"
            + "gow2_gfx_light_environment_shadows = \"on\"\r\n"
            + "gow2_unlock_fps = true\r\n[other]\r\nvalue = 7\r\n";

    @Rule
    public TemporaryFolder temporary = new TemporaryFolder();

    @Test
    public void safeLaunchThenRegularLaunchPreservesSavedTomlExactly() throws IOException {
        File file = savedFile();
        assertEquals(SAVED, LaunchSettings.save(file, SAVED, SAVED, true));
        assertArrayEquals(SAVED.getBytes(StandardCharsets.UTF_8), Files.readAllBytes(file.toPath()));
        assertArrayEquals(new String[] {
                "--game_data_root=/data/game",
                "--vulkan_sparse_shared_memory=false",
                "--resolution_scale=1",
                "--present_effect=bilinear",
                "--gow2_gfx_light_environment_shadows=off"
        }, SafeLaunch.buildArguments("/data/game", true));
        assertEquals(SAVED, LaunchSettings.save(file, SAVED, SAVED, false));
        assertArrayEquals(new String[] {"--game_data_root=/data/game"},
                SafeLaunch.buildArguments("/data/game", false));
        assertArrayEquals(SAVED.getBytes(StandardCharsets.UTF_8), Files.readAllBytes(file.toPath()));
    }

    @Test
    public void safeLaunchDoesNotSavePendingDropdownSelections() throws IOException {
        File file = savedFile();
        String selected = TomlRows.set(SAVED, "gow2_unlock_fps", "false");
        assertEquals(SAVED, LaunchSettings.save(file, SAVED, selected, true));
        assertArrayEquals(SAVED.getBytes(StandardCharsets.UTF_8), Files.readAllBytes(file.toPath()));
    }

    @Test
    public void playSavesExplicitSelectionsAndPreservesOtherRows() throws IOException {
        File file = savedFile();
        String selected = TomlRows.set(SAVED, "resolution_scale", "1");
        selected = TomlRows.set(selected, "present_effect", "\"cas\"");
        selected = TomlRows.remove(selected, "gow2_unlock_fps");
        assertEquals(selected, LaunchSettings.save(file, SAVED, selected, false));
        assertArrayEquals(selected.getBytes(StandardCharsets.UTF_8), Files.readAllBytes(file.toPath()));
        assertEquals("true", TomlRows.get(selected, "vulkan_sparse_shared_memory"));
        assertEquals("\"on\"", TomlRows.get(selected, "gow2_gfx_light_environment_shadows"));
    }

    @Test
    public void safeLaunchDoesNotCreateMissingToml() throws IOException {
        File file = new File(temporary.getRoot(), "missing/gow2.toml");
        assertEquals("", LaunchSettings.save(file, "", "resolution_scale = 2\n", true));
        assertFalse(file.exists());
        assertFalse(file.getParentFile().exists());
    }

    @Test
    public void playPropagatesWriteFailure() throws IOException {
        File file = temporary.newFolder("directory-instead-of-toml");
        Files.write(new File(file, "keep").toPath(), "occupied".getBytes(StandardCharsets.UTF_8));
        assertThrows(IOException.class, () -> LaunchSettings.save(file, "", SAVED, false));
    }

    private File savedFile() throws IOException {
        File file = temporary.newFile("gow2.toml");
        Files.write(file.toPath(), SAVED.getBytes(StandardCharsets.UTF_8));
        return file;
    }
}
