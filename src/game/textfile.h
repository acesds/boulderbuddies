/*
 * textfile.h - Reading and safely replacing the small data files next to the exe.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <string>

// Reads the whole file into text. False if it's there but can't be read; without one,
// text is empty.
bool readTextFile(const std::string& path, std::string& text);

// Writes a new file beside the old one and only then replaces it, so a crash can't leave
// half a file. Returns false if that didn't work.
bool replaceTextFile(const std::string& path, const std::string& text);
