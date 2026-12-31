/*
 * levellist.cpp - Finding level files.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "levellist.h"

#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "language.h"
#include "level.h"

namespace {
    constexpr const char* kPackFile = "pack.ini";
    constexpr const char* kMyLevels = "mylevels";

    // The name = ... line of a pack.ini (# starts a comment, as in level files), or the
    // one in the current language (name_de = ...) if there is one.
    std::string readPackName(const std::string& path) {
        FILE* file = fopen(path.c_str(), "rb");
        if (!file) {
            return "";
        }
        const std::string translatedKey = std::string("name_") + languageCode(language());
        std::string name;
        std::string translated;
        char line[256];
        while (fgets(line, sizeof(line), file)) {
            std::string text = line;
            text = text.substr(0, text.find('#'));
            const size_t equals = text.find('=');
            if (equals == std::string::npos) {
                continue;
            }
            auto trim = [](std::string s) {
                const size_t first = s.find_first_not_of(" \t\r\n");
                const size_t last = s.find_last_not_of(" \t\r\n");
                return first == std::string::npos ? std::string() : s.substr(first, last - first + 1);
            };
            const std::string key = trim(text.substr(0, equals));
            if (key == "name") {
                name = trim(text.substr(equals + 1));
            } else if (key == translatedKey) {
                translated = trim(text.substr(equals + 1));
            }
        }
        fclose(file);
        return translated.empty() ? name : translated;
    }

    // Counts the pack's level files.
    void countFiles(const std::string& path, PackEntry& pack) {
        int count = 0;
        char** files = SDL_GlobDirectory(path.c_str(), "*.txt", 0, &count);
        pack.levelCount = files ? count : 0;
        SDL_free(files);
    }
}

std::vector<PackEntry> findPacks(const char* folder) {
    std::vector<PackEntry> packs;

    const std::string directory = folder;
    int count = 0;
    char** names = SDL_GlobDirectory(directory.c_str(), "*", 0, &count);
    if (!names) {
        SDL_Log("Cannot list packs in '%s': %s", directory.c_str(), SDL_GetError());
        return packs;
    }

    for (int i = 0; i < count; i++) {
        SDL_PathInfo info;
        const std::string path = directory + "/" + names[i];
        if (!SDL_GetPathInfo(path.c_str(), &info) || info.type != SDL_PATHTYPE_DIRECTORY) {
            continue;
        }
        PackEntry pack;
        pack.folderName = names[i];
        pack.folder = std::string(folder) + "/" + names[i];
        pack.name = readPackName(path + "/" + kPackFile);
        if (pack.name.empty()) {
            pack.name = pack.folderName;
        }
        countFiles(path, pack);
        packs.push_back(std::move(pack));
    }
    SDL_free(names);

    std::sort(packs.begin(), packs.end(),
              [](const PackEntry& a, const PackEntry& b) { return a.folderName < b.folderName; });
    return packs;
}

std::string myLevelsFolder() {
    return std::string(SDL_GetBasePath()) + kMyLevels;
}

PackEntry myLevelsPack() {
    PackEntry pack;
    pack.folder = myLevelsFolder();
    pack.folderName = kMyLevels;
    pack.name = tr(Str::MyLevels);
    countFiles(pack.folder, pack);
    return pack;
}

std::vector<LevelEntry> findLevels(const char* folder) {
    std::vector<LevelEntry> entries;

    const std::string directory = folder;
    int count = 0;
    char** names = SDL_GlobDirectory(directory.c_str(), "*.txt", 0, &count);
    if (!names) {
        SDL_Log("Cannot list levels in '%s': %s", directory.c_str(), SDL_GetError());
        return entries;
    }

    for (int i = 0; i < count; i++) {
        LevelEntry entry;
        entry.fileName = names[i];
        entry.path = directory + "/" + names[i];

        // Reading every level up front is cheap (a few KB each) and lets the list show
        // real names, and grey out levels that wouldn't load.
        Level level;
        LevelError error;
        entry.readable = loadLevelFile(entry.path.c_str(), level, error);
        if (entry.readable) {
            entry.label = levelName(level);
            entry.playable = validateLevel(level).empty();
        } else {
            entry.label = entry.fileName;
            entry.playable = false;
        }
        if (!entry.playable) {
            entry.label += std::string(" ") + tr(Str::Broken);
        }
        entries.push_back(std::move(entry));
    }
    SDL_free(names);

    std::sort(entries.begin(), entries.end(),
              [](const LevelEntry& a, const LevelEntry& b) { return a.fileName < b.fileName; });
    return entries;
}
