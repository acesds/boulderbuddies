/*
 * levellist.h - The level packs and level files the game can find.
 *
 * Every folder in assets/levels/ is a pack, sorted by folder name ("00-first-steps",
 * "01-down-below"), its name in the pack.ini inside it. Every *.txt file in a pack's
 * folder is one of its levels, sorted by file name.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <string>
#include <vector>

struct LevelEntry {
    std::string path;      // full path to the file
    std::string fileName;  // e.g. "00-01-dig-in.txt"
    std::string label;     // the level's name in the current language, or the file name if it can't be read
    bool readable;         // parses, so the editor can open it
    bool playable;         // parses and passes validation
};

struct PackEntry {
    std::string folder;      // e.g. "C:/Games/BoulderBuddies/assets/levels/00-first-steps"
    std::string folderName;  // e.g. "00-first-steps"
    std::string name;        // from its pack.ini, or the folder name without one
    int levelCount;
};

// Lists the packs in folder.
std::vector<PackEntry> findPacks(const char* folder);

// Where the level editor keeps its levels, next to the game. Not in assets/: that gets
// replaced by a new version of the game (and by every build).
std::string myLevelsFolder();

// The pack of the levels made in the editor; without any, its levelCount is 0.
PackEntry myLevelsPack();

// Lists the levels in folder.
std::vector<LevelEntry> findLevels(const char* folder);
