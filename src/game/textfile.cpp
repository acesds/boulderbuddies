/*
 * textfile.cpp - Reading and safely replacing the small data files next to the exe.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "textfile.h"

#include <cstdio>
#include <filesystem>
#include <system_error>

bool readTextFile(const std::string& path, std::string& text) {
    text.clear();
    FILE* file = fopen(path.c_str(), "rb");
    if (!file) {
        std::error_code error;
        return !std::filesystem::exists(path, error) && !error;
    }
    char part[4096];
    size_t size = 0;
    while ((size = fread(part, 1, sizeof(part), file)) > 0) {
        text.append(part, size);
    }
    const bool ok = ferror(file) == 0;
    fclose(file);
    return ok;
}

bool replaceTextFile(const std::string& path, const std::string& text) {
    const std::string fresh = path + ".new";
    FILE* file = fopen(fresh.c_str(), "wb");
    if (!file) {
        return false;
    }
    const bool written = fwrite(text.data(), 1, text.size(), file) == text.size();
    if (fclose(file) != 0 || !written) {
        return false;
    }
    std::error_code error;
    std::filesystem::rename(fresh, path, error);
    return !error;
}
