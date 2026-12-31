/*
 * highscores.h - The ten best runs of every level: the most gems first, and of the same
 * number, the fastest.
 *
 * Kept in highscores.dat next to the exe: a line for each run, "gems ticks", the name and
 * "pack/file.txt", with tabs between them, all of it scrambled so that nobody can just type
 * themselves to the top. No SDL in here, so the tests can use it too.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

struct HighScore {
    int gems = 0;
    uint64_t ticks = 0;
    std::string name;  // see NameEntry
};

class HighScores {
 public:
    static constexpr int kPlaces = 10;

    // The level's runs, the best one first. pack is the name of the pack's folder, file that
    // of the level file in it.
    const std::vector<HighScore>& find(const std::string& pack, const std::string& file) const;

    // Enters a run if it's among the best. Returns its place, counted from 0, or -1. An
    // equal run that was there before stays ahead.
    int add(const std::string& pack, const std::string& file, const HighScore& score);

    // Changes the name of the run at that place.
    void rename(const std::string& pack, const std::string& file, int place, const std::string& name);

    // The text in highscores.dat before it's scrambled, and back. Lines that make no sense are skipped.
    std::string format() const;
    void parse(const std::string& text);

    // Reads the file. False if it's there but can't be read; without one, the tables are
    // empty. save() returns false if it didn't work. A file in plain text, as the first ones
    // were, is read too.
    bool load(const std::string& path);
    bool save(const std::string& path) const;

 private:
    int addTo(const std::string& level, const HighScore& score);

    std::map<std::string, std::vector<HighScore>> m_tables;  // by "pack/file.txt"
};
