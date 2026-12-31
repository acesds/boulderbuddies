/*
 * settings.h - Player settings, kept in settings.ini next to the exe.
 *
 * The game is a portable folder, so its settings live with it rather than in the
 * user's profile. The file is plain "key=value" text that can be edited by hand;
 * unknown keys are ignored and missing ones keep their defaults.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include "language.h"

struct Settings {
    bool fullscreen = false;
    int musicVolume = 70;  // percent
    int soundVolume = 80;  // percent
    Language language = Language::English;
};

// Reads settings.ini. Returns the defaults if there is no file yet; without a language
// in it, that's the system's.
Settings loadSettings();

// Writes settings.ini. Logs and returns false if the folder isn't writable.
bool saveSettings(const Settings& settings);
