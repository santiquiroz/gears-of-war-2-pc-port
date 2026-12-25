// SPDX-License-Identifier: BSD-3-Clause
// Copyright (c) 2026, Santiago Quiroz Upegui and the gow2-recomp contributors
package com.santiquiroz.gow2recomp;

import java.io.File;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;

final class LaunchSettings {
    private LaunchSettings() {}

    static String save(File file, String original, String selected, boolean safeMode)
            throws IOException {
        if (safeMode) {
            return original;
        }
        if (selected.equals(original)) {
            return original;
        }
        write(file, selected);
        return selected;
    }

    private static void write(File file, String updated) throws IOException {
        File directory = file.getParentFile();
        Files.createDirectories(directory.toPath());
        File temporary = File.createTempFile("gow2-settings-", ".tmp", directory);
        try {
            Files.write(temporary.toPath(), updated.getBytes(StandardCharsets.UTF_8));
            Files.move(temporary.toPath(), file.toPath(), StandardCopyOption.REPLACE_EXISTING);
        } finally {
            Files.deleteIfExists(temporary.toPath());
        }
    }
}
