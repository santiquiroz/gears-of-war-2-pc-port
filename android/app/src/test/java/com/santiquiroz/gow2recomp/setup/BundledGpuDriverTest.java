// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026 Santiago Quiroz Upegui and the gow2-recomp contributors
package com.santiquiroz.gow2recomp.setup;

import static org.junit.Assert.assertEquals;
import static org.junit.Assert.assertNotNull;
import static org.junit.Assert.assertTrue;

import org.junit.Rule;
import org.junit.Test;
import org.junit.rules.TemporaryFolder;

import java.io.File;
import java.io.FileInputStream;
import java.io.InputStream;

public class BundledGpuDriverTest {
    @Rule
    public TemporaryFolder temp = new TemporaryFolder();

    @Test
    public void bundledDriverInstallsAsTurnip() throws Exception {
        String path = System.getProperty("gow2.bundledGpuDriver");
        assertNotNull("run through Gradle: it sets gow2.bundledGpuDriver", path);
        File files = temp.newFolder("files");
        GpuDriverInstaller.Driver driver;
        try (InputStream stream = new FileInputStream(path)) {
            driver = GpuDriverInstaller.install(stream, files);
        }
        assertEquals("libvulkan_freedreno.so", driver.libraryName);
        assertTrue(driver.label.startsWith("Turnip v27.0.0-R3"));
        assertNotNull(GpuDriverInstaller.installed(files));
    }
}
