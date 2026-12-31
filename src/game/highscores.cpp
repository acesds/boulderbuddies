/*
 * highscores.cpp - Sorting runs into the tables, and reading and writing highscores.dat.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "highscores.h"

#include <algorithm>
#include <cinttypes>
#include <cstdio>
#include "nameentry.h"
#include "textfile.h"

namespace {
    bool better(const HighScore& a, const HighScore& b) {
        return a.gems != b.gems ? a.gems > b.gems : a.ticks < b.ticks;
    }

    // What a scrambled file starts with.
    const std::string kMark = "BBHS1";

    // Not real encryption, just enough to keep a text editor out: each byte is XORed with a
    // key and with the scrambled byte before it.
    unsigned char mask(size_t i, unsigned char before) {
        constexpr char kKey[] = "SMASH DESIGNS";
        return static_cast<unsigned char>(kKey[i % (sizeof(kKey) - 1)] + 7 * i) ^ before;
    }

    std::string scramble(const std::string& text) {
        std::string out = kMark;
        unsigned char before = 0xAC;
        for (size_t i = 0; i < text.size(); i++) {
            before = static_cast<unsigned char>(text[i]) ^ mask(i, before);
            out += static_cast<char>(before);
        }
        return out;
    }

    std::string unscramble(const std::string& data) {
        if (data.compare(0, kMark.size(), kMark) != 0) {
            return data;  // plain text
        }
        std::string text;
        unsigned char before = 0xAC;
        for (size_t i = 0; i + kMark.size() < data.size(); i++) {
            const auto byte = static_cast<unsigned char>(data[i + kMark.size()]);
            text += static_cast<char>(byte ^ mask(i, before));
            before = byte;
        }
        return text;
    }
}

const std::vector<HighScore>& HighScores::find(const std::string& pack, const std::string& file) const {
    static const std::vector<HighScore> kNone;
    const auto found = m_tables.find(pack + "/" + file);
    return found == m_tables.end() ? kNone : found->second;
}

int HighScores::add(const std::string& pack, const std::string& file, const HighScore& score) {
    return addTo(pack + "/" + file, score);
}

int HighScores::addTo(const std::string& level, const HighScore& score) {
    std::vector<HighScore>& table = m_tables[level];
    const auto at = std::upper_bound(table.begin(), table.end(), score, better);
    const int place = static_cast<int>(at - table.begin());
    if (place >= kPlaces) {
        return -1;
    }
    table.insert(at, score);
    if (table.size() > static_cast<size_t>(kPlaces)) {
        table.pop_back();
    }
    return place;
}

void HighScores::rename(const std::string& pack, const std::string& file, int place, const std::string& name) {
    const auto found = m_tables.find(pack + "/" + file);
    if (found != m_tables.end() && place >= 0 && place < static_cast<int>(found->second.size())) {
        found->second[static_cast<size_t>(place)].name = name;
    }
}

std::string HighScores::format() const {
    std::string text = "# Boulder Buddies highscores: gems, time in ticks, name, level\n";
    for (const auto& [level, table] : m_tables) {
        for (const HighScore& score : table) {
            text += std::to_string(score.gems) + " " + std::to_string(score.ticks) + "\t" + score.name + "\t" +
                    level + "\n";
        }
    }
    return text;
}

void HighScores::parse(const std::string& text) {
    m_tables.clear();
    size_t start = 0;
    while (start < text.size()) {
        const size_t end = std::min(text.find('\n', start), text.size());
        std::string line = text.substr(start, end - start);
        start = end + 1;
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        const size_t nameAt = line.find('\t');
        const size_t levelAt = nameAt == std::string::npos ? nameAt : line.find('\t', nameAt + 1);
        if (levelAt == std::string::npos) {
            continue;
        }
        HighScore score;
        score.name = NameEntry::clean(line.substr(nameAt + 1, levelAt - nameAt - 1));
        const std::string level = line.substr(levelAt + 1);
        if (sscanf(line.c_str(), "%d %" SCNu64, &score.gems, &score.ticks) == 2 && score.gems >= 0 &&
            !score.name.empty() && level.find('/') != std::string::npos) {
            addTo(level, score);
        }
    }
}

bool HighScores::load(const std::string& path) {
    std::string text;
    const bool ok = readTextFile(path, text);
    parse(unscramble(text));
    return ok;
}

bool HighScores::save(const std::string& path) const {
    return replaceTextFile(path, scramble(format()));
}
