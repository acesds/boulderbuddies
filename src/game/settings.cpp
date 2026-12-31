/*
 * settings.cpp - Loading and saving settings.ini.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "settings.h"

#include <SDL3/SDL.h>
#include <cstdio>
#include <cstring>

namespace {
    constexpr const char* kFileName = "settings.ini";

    void settingsPath(char* out, size_t outSize) {
        snprintf(out, outSize, "%s%s", SDL_GetBasePath(), kFileName);
    }

    int clampVolume(int volume) {
        return SDL_clamp(volume, 0, 100);
    }
}

Settings loadSettings() {
    Settings settings;
    settings.language = systemLanguage();

    char path[512];
    settingsPath(path, sizeof(path));
    FILE* file = fopen(path, "r");
    if (!file) {
        return settings;
    }

    char line[128];
    while (fgets(line, sizeof(line), file)) {
        char key[32];
        char text[32];
        if (line[0] == '#' || sscanf(line, " %31[^= ] = %31s", key, text) != 2) {
            continue;
        }
        if (strcmp(key, "language") == 0) {
            languageFromCode(text, settings.language);
            continue;
        }

        int value = 0;
        if (sscanf(text, "%d", &value) != 1) {
            continue;
        }
        if (strcmp(key, "fullscreen") == 0) {
            settings.fullscreen = value != 0;
        } else if (strcmp(key, "music_volume") == 0) {
            settings.musicVolume = clampVolume(value);
        } else if (strcmp(key, "sound_volume") == 0) {
            settings.soundVolume = clampVolume(value);
        }
    }

    fclose(file);
    return settings;
}

bool saveSettings(const Settings& settings) {
    char path[512];
    settingsPath(path, sizeof(path));
    FILE* file = fopen(path, "w");
    if (!file) {
        SDL_Log("Cannot write '%s'; settings will not be kept", path);
        return false;
    }

    fprintf(file, "# Boulder Buddies settings\n");
    fprintf(file, "fullscreen=%d\n", settings.fullscreen ? 1 : 0);
    fprintf(file, "music_volume=%d\n", settings.musicVolume);
    fprintf(file, "sound_volume=%d\n", settings.soundVolume);
    fprintf(file, "language=%s\n", languageCode(settings.language));
    fclose(file);
    return true;
}
