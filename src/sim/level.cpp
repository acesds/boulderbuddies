/*
 * level.cpp - Level file parsing and validation.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "level.h"

#include <charconv>
#include <cstdarg>
#include <cstdio>

namespace {
    struct CharMapping {
        char c;
        TileType type;
        uint8_t variant;
    };

    // The tile legend (docs/level-format.md). Characters are picked to look a bit like
    // the thing where possible, and to stay readable in a plain text editor.
    constexpr CharMapping kCharMap[] = {
        {' ', TileType::Empty, 0},
        {'.', TileType::Dirt, 0},
        {'#', TileType::Bedrock, 0},
        {'=', TileType::BrickWall, 0},
        {'%', TileType::CrumbleWall, 0},
        {'?', TileType::GhostWall, 0},
        {':', TileType::Quicksand, 0},
        {'O', TileType::Quicksand, kLoadedSand},
        {'m', TileType::Glowmoss, 0},
        {';', TileType::Glowmoss, kDrippingMoss},
        {',', TileType::Drop, 0},
        {'$', TileType::PrismWall, 0},
        {'~', TileType::GooPool, 0},
        {'X', TileType::Lift, 0},
        {'o', TileType::Boulder, 0},
        {'*', TileType::Emerald, 0},
        {'d', TileType::Diamond, 0},
        {'n', TileType::Nut, 0},
        {'@', TileType::Bomb, 0},
        {'!', TileType::Dynamite, 0},
        {'r', TileType::Key, static_cast<uint8_t>(KeyColor::Red)},
        {'y', TileType::Key, static_cast<uint8_t>(KeyColor::Yellow)},
        {'g', TileType::Key, static_cast<uint8_t>(KeyColor::Green)},
        {'b', TileType::Key, static_cast<uint8_t>(KeyColor::Blue)},
        {'R', TileType::Door, static_cast<uint8_t>(KeyColor::Red)},
        {'Y', TileType::Door, static_cast<uint8_t>(KeyColor::Yellow)},
        {'G', TileType::Door, static_cast<uint8_t>(KeyColor::Green)},
        {'B', TileType::Door, static_cast<uint8_t>(KeyColor::Blue)},
        {'i', TileType::Lantern, 0},
        {'u', TileType::StarOpal, 0},
        {'h', TileType::HardNut, 0},
        {'C', TileType::Chest, 0},
        {'D', TileType::Dwarf, 0},
        {'K', TileType::Dwarf, kDwarfKing},
        {'T', TileType::Termite, 0},
        {'F', TileType::Flutter, 0},
        {'L', TileType::Glimmerbug, 0},
        {'N', TileType::Nibbler, 0},
    };

    // Gems a crushed Glimmerbug leaves: 8 emeralds around a diamond.
    constexpr int kGlimmerbugGemValue = 8 + 3;

    std::string format(const char* fmt, ...) {
        char buffer[256];
        va_list args;
        va_start(args, fmt);
        vsnprintf(buffer, sizeof(buffer), fmt, args);
        va_end(args);
        return buffer;
    }

    std::string_view trim(std::string_view s) {
        while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) {
            s.remove_prefix(1);
        }
        while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) {
            s.remove_suffix(1);
        }
        return s;
    }

    bool parseInt(std::string_view s, int minValue, int maxValue, int& out) {
        int value = 0;
        const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), value);
        if (ec != std::errc() || end != s.data() + s.size() || value < minValue || value > maxValue) {
            return false;
        }
        out = value;
        return true;
    }

    // How many characters a UTF-8 text has: every byte but those that continue one.
    int utf8Length(std::string_view s) {
        int length = 0;
        for (const char c : s) {
            length += (static_cast<unsigned char>(c) & 0xc0) != 0x80;
        }
        return length;
    }

    int possibleGemValue(const Cell& cell) {
        switch (cell.type) {
            case TileType::Emerald:
            case TileType::Nut:  // cracks open into an emerald
                return 1;
            case TileType::Diamond:
                return 3;
            case TileType::StarOpal:
            case TileType::HardNut:  // has a star opal in it
                return 5;
            default:
                return 0;
        }
    }

    // Header keys, in the order they usually appear.
    enum HeaderKey {
        kKeyName,
        kKeyNameDe,
        kKeyHint,
        kKeyHintDe,
        kKeyQuota,
        kKeyTime,
        kKeySeed,
        kKeyMossMax,
        kKeyMossGrow,
        kKeyMossHarden,
        kKeyMossTime,
        kKeyFloodTicks,
        kKeyDripTime,
        kKeyCrumbleTime,
        kKeyPrism,
        kKeyLanternTime,
        kKeyLanternRange,
        kKeyDwarfAnger,
        kKeyTermites,
        kKeyDwarfs,
        kKeyChestGems,
        kKeySurprise,
        kNumKeys
    };
    constexpr const char* kKeyNames[kNumKeys] = {"name",         "name_de",   "hint",      "hint_de",
                                                 "quota",        "time",
                                                 "seed",         "moss_max",  "moss_grow", "moss_harden",
                                                 "moss_time",    "flood_ticks", "drip_time", "crumble_time", "prism",
                                                 "lantern_time", "lantern_range", "dwarf_anger", "termites",
                                                 "dwarfs",       "chest_gems",
                                                 "surprise"};

    // Parses one "key = value" header line into level. Returns an error message, or an
    // empty string on success.
    std::string parseHeaderValue(HeaderKey key, std::string_view value, Level& level) {
        int number = 0;
        switch (key) {
            case kKeyName:
            case kKeyNameDe:
                if (value.empty() || utf8Length(value) > kMaxLevelNameLength) {
                    return format("%s must be 1 to %d characters long", kKeyNames[key], kMaxLevelNameLength);
                }
                (key == kKeyName ? level.name : level.nameDe) = std::string(value);
                return {};

            case kKeyHint:
            case kKeyHintDe:
                if (value.empty() || utf8Length(value) > kMaxLevelHintLength) {
                    return format("%s must be 1 to %d characters long", kKeyNames[key], kMaxLevelHintLength);
                }
                (key == kKeyHint ? level.hint : level.hintDe) = std::string(value);
                return {};

            case kKeyQuota:
                if (!parseInt(value, 0, 9999, level.quota)) {
                    return "quota must be a whole number from 0 to 9999";
                }
                return {};

            case kKeyTime:
                if (!parseInt(value, 0, 5999, level.timeLimit)) {
                    return "time must be a whole number of seconds from 0 (no limit) to 5999";
                }
                return {};

            case kKeySeed:
                if (!parseInt(value, 0, 2147483647, number)) {
                    return "seed must be a whole number from 0 to 2147483647";
                }
                level.seed = static_cast<uint32_t>(number);
                return {};

            case kKeyMossMax:
                if (!parseInt(value, 0, kMaxLevelWidth * kMaxLevelHeight, level.mossMax)) {
                    return format("moss_max must be a whole number from 0 (no limit) to %d",
                                  kMaxLevelWidth * kMaxLevelHeight);
                }
                return {};

            case kKeyMossGrow:
                if (value == "spread") {
                    level.mossDripsOnly = false;
                    level.mossDirtOnly = false;
                } else if (value == "drip") {
                    level.mossDripsOnly = true;
                    level.mossDirtOnly = false;
                } else if (value == "dirt") {
                    level.mossDripsOnly = false;
                    level.mossDirtOnly = true;
                } else {
                    return "moss_grow must be spread (grows into cave and dirt, and drips), dirt (grows only into "
                           "dirt, and drips) or drip (only drips)";
                }
                return {};

            case kKeyMossHarden:
                if (value == "all") {
                    level.mossEachPatch = false;
                } else if (value == "each") {
                    level.mossEachPatch = true;
                } else {
                    return "moss_harden must be all (all the moss hardens together, once none of it can grow) or "
                           "each (every patch on its own)";
                }
                return {};

            case kKeyMossTime:
                if (!parseInt(value, 0, 999, level.mossGrowSeconds)) {
                    return "moss_time must be a whole number of seconds from 1 to 999, or 0 for a flood";
                }
                return {};

            case kKeyFloodTicks:
                if (!parseInt(value, 1, 60, level.floodTicks)) {
                    return "flood_ticks must be a whole number of ticks from 1 to 60";
                }
                return {};

            case kKeyDripTime:
                if (!parseInt(value, 0, 999, level.dripSeconds)) {
                    return "drip_time must be a whole number of seconds from 1 to 999, or 0 for never";
                }
                return {};

            case kKeyCrumbleTime:
                if (!parseInt(value, 1, 999, level.crumbleSeconds)) {
                    return "crumble_time must be a whole number of seconds from 1 to 999";
                }
                return {};

            case kKeyPrism:
                if (!parseInt(value, 0, 999, level.prismSeconds)) {
                    return "prism must be a whole number of seconds from 0 to 999";
                }
                return {};

            case kKeyLanternTime:
                if (!parseInt(value, 1, 999, level.lanternSeconds)) {
                    return "lantern_time must be a whole number of seconds from 1 to 999";
                }
                return {};

            case kKeyDwarfAnger:
                if (!parseInt(value, 0, 999, level.dwarfAngerSeconds)) {
                    return "dwarf_anger must be a whole number of seconds from 0 to 999";
                }
                return {};

            case kKeyTermites:
                if (value == "direct") {
                    level.termitesSideways = false;
                } else if (value == "sideways") {
                    level.termitesSideways = true;
                } else {
                    return "termites must be direct (they go the way that's farther first) or sideways (left or right "
                           "first)";
                }
                return {};

            case kKeyDwarfs:
                if (value != "awake" && value != "asleep") {
                    return "dwarfs must be awake or asleep (until a noise wakes them)";
                }
                level.dwarfsAsleep = value == "asleep";
                return {};

            case kKeyChestGems:
                if (!parseInt(value, 0, 999, level.chestGems)) {
                    return "chest_gems must be a whole number from 0 to 999";
                }
                return {};

            case kKeyLanternRange:
                if (!parseInt(value, 1, 99, level.lanternRange)) {
                    return "lantern_range must be a whole number of tiles from 1 to 99";
                }
                return {};

            case kKeySurprise: {
                // Three rows of three tiles, separated by '/': "*.*/.d./*.*"
                std::string_view rest = value;
                for (int y = 0; y < kSurpriseSize; y++) {
                    const size_t slash = rest.find('/');
                    std::string row(rest.substr(0, slash));
                    // Empty cells at the very start or end were trimmed off with the
                    // spaces around the value.
                    if (row.size() < kSurpriseSize && y == 0) {
                        row.insert(0, kSurpriseSize - row.size(), ' ');
                    } else if (row.size() < kSurpriseSize && y == kSurpriseSize - 1) {
                        row.resize(kSurpriseSize, ' ');
                    }
                    if (row.size() != kSurpriseSize || (y < kSurpriseSize - 1) == (slash == std::string_view::npos)) {
                        return "surprise must be three rows of three tiles separated by '/', e.g. *.*/.d./*.*";
                    }
                    for (int x = 0; x < kSurpriseSize; x++) {
                        if (!cellFromChar(row[x], level.surprise[y][x])) {
                            return format("surprise has an unknown tile '%c'", row[x]);
                        }
                    }
                    rest = slash == std::string_view::npos ? std::string_view() : rest.substr(slash + 1);
                }
                return {};
            }

            default:
                return {};
        }
    }

    // The opposite: the setting's value as text.
    std::string headerValue(HeaderKey key, const Level& level) {
        switch (key) {
            case kKeyName:
                return level.name;
            case kKeyNameDe:
                return level.nameDe;
            case kKeyHint:
                return level.hint;
            case kKeyHintDe:
                return level.hintDe;
            case kKeyQuota:
                return std::to_string(level.quota);
            case kKeyTime:
                return std::to_string(level.timeLimit);
            case kKeySeed:
                return std::to_string(level.seed);
            case kKeyMossMax:
                return std::to_string(level.mossMax);
            case kKeyMossGrow:
                return level.mossDripsOnly ? "drip" : (level.mossDirtOnly ? "dirt" : "spread");
            case kKeyMossHarden:
                return level.mossEachPatch ? "each" : "all";
            case kKeyMossTime:
                return std::to_string(level.mossGrowSeconds);
            case kKeyFloodTicks:
                return std::to_string(level.floodTicks);
            case kKeyDripTime:
                return std::to_string(level.dripSeconds);
            case kKeyCrumbleTime:
                return std::to_string(level.crumbleSeconds);
            case kKeyPrism:
                return std::to_string(level.prismSeconds);
            case kKeyLanternTime:
                return std::to_string(level.lanternSeconds);
            case kKeyLanternRange:
                return std::to_string(level.lanternRange);
            case kKeyDwarfAnger:
                return std::to_string(level.dwarfAngerSeconds);
            case kKeyTermites:
                return level.termitesSideways ? "sideways" : "direct";
            case kKeyDwarfs:
                return level.dwarfsAsleep ? "asleep" : "awake";
            case kKeyChestGems:
                return std::to_string(level.chestGems);
            case kKeySurprise: {
                std::string surprise;
                for (int y = 0; y < kSurpriseSize; y++) {
                    surprise += y > 0 ? "/" : "";
                    for (const Cell& cell : level.surprise[y]) {
                        surprise += charFromCell(cell);
                    }
                }
                return surprise;
            }
            default:
                return {};
        }
    }

    // Which setting a header line sets, or kNumKeys if none (a comment, a blank line).
    int keyOfLine(std::string_view line) {
        const std::string_view content = line.substr(0, line.find('#'));
        const std::string_view name = trim(content.substr(0, content.find('=')));
        int key = 0;
        while (key < kNumKeys && name != kKeyNames[key]) {
            key++;
        }
        return key;
    }

    bool fail(LevelError& error, int line, std::string message) {
        error.line = line;
        error.message = std::move(message);
        return false;
    }
}

bool cellFromChar(char c, Cell& cell) {
    for (const CharMapping& mapping : kCharMap) {
        if (mapping.c == c) {
            cell = {mapping.type, mapping.variant};
            return true;
        }
    }
    return false;
}

char charFromCell(const Cell& cell) {
    for (const CharMapping& mapping : kCharMap) {
        if (mapping.type == cell.type && mapping.variant == cell.variant) {
            return mapping.c;
        }
    }
    // Changed while playing (a full chest, a cracked nut, a burning lantern): as in the level.
    for (const CharMapping& mapping : kCharMap) {
        if (mapping.type == cell.type) {
            return mapping.c;
        }
    }
    return ' ';
}

bool parseLevel(std::string_view text, Level& level, LevelError& error) {
    level = Level{};

    bool seen[kNumKeys] = {};
    bool inMap = false;
    std::vector<std::string_view> rows;
    int lineNumber = 0;

    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string_view::npos) {
            end = text.size();
        }
        std::string_view line = text.substr(pos, end - pos);
        pos = end + 1;
        lineNumber++;

        // Git on Windows may check level files out with CRLF line endings.
        if (!line.empty() && line.back() == '\r') {
            line.remove_suffix(1);
        }

        if (inMap) {
            rows.push_back(line);
            continue;
        }

        // In the header, '#' starts a comment. (In the map it is bedrock.)
        const size_t hash = line.find('#');
        const std::string_view content = trim(line.substr(0, hash));
        if (content.empty()) {
            continue;
        }

        if (content == "map:") {
            inMap = true;
            level.mapFirstLine = lineNumber + 1;
            continue;
        }

        const size_t equals = content.find('=');
        if (equals == std::string_view::npos) {
            return fail(error, lineNumber, "expected 'key = value' or 'map:'");
        }

        const std::string_view keyText = trim(content.substr(0, equals));
        const std::string_view value = trim(content.substr(equals + 1));

        int key = 0;
        while (key < kNumKeys && keyText != kKeyNames[key]) {
            key++;
        }
        if (key == kNumKeys) {
            return fail(error, lineNumber,
                        format("unknown setting '%.*s'", static_cast<int>(keyText.size()), keyText.data()));
        }
        if (seen[key]) {
            return fail(error, lineNumber, format("'%s' is set twice", kKeyNames[key]));
        }
        seen[key] = true;

        if (key == kKeyQuota) {
            level.quotaLine = lineNumber;
        }

        std::string message = parseHeaderValue(static_cast<HeaderKey>(key), value, level);
        if (!message.empty()) {
            return fail(error, lineNumber, std::move(message));
        }
    }

    if (!seen[kKeyName]) {
        return fail(error, 0, "missing 'name = ...'");
    }
    if (!seen[kKeyQuota]) {
        return fail(error, 0, "missing 'quota = ...'");
    }
    if (!inMap) {
        return fail(error, 0, "missing 'map:' line");
    }

    // Blank lines after the map (e.g. a final newline) don't count as rows.
    while (!rows.empty() && rows.back().empty()) {
        rows.pop_back();
    }
    if (rows.empty()) {
        return fail(error, level.mapFirstLine, "the map is empty");
    }

    level.width = static_cast<int>(rows[0].size());
    level.height = static_cast<int>(rows.size());
    level.cells.resize(static_cast<size_t>(level.width) * level.height);

    for (int y = 0; y < level.height; y++) {
        const std::string_view row = rows[y];
        const int line = level.mapFirstLine + y;
        if (static_cast<int>(row.size()) != level.width) {
            return fail(
                error, line,
                format("map row is %d tiles wide, the first row is %d", static_cast<int>(row.size()), level.width));
        }

        for (int x = 0; x < level.width; x++) {
            const char c = row[x];
            Cell& cell = level.cells[static_cast<size_t>(y) * level.width + x];

            if (c == '1' || c == '2') {
                const int player = c - '1';
                level.starts[player] = {x, y};
                level.startCount[player]++;
                cell = {};
            } else if (!cellFromChar(c, cell)) {
                return fail(error, line, format("unknown tile '%c' in column %d", c, x + 1));
            }
        }
    }

    return true;
}

bool loadLevelFile(const char* path, Level& level, LevelError& error) {
    FILE* file = fopen(path, "rb");
    if (!file) {
        return fail(error, 0, "cannot open the file");
    }

    std::string text;
    char buffer[4096];
    size_t read = 0;
    while ((read = fread(buffer, 1, sizeof(buffer), file)) > 0) {
        text.append(buffer, read);
    }
    fclose(file);

    return parseLevel(text, level, error);
}

std::string formatLevel(const Level& level, std::string_view original) {
    const Level defaults;
    Level before;
    LevelError error;
    const bool update = !original.empty() && parseLevel(original, before, error);
    const std::string newline = update && original.find("\r\n") != std::string_view::npos ? "\r\n" : "\n";

    // The header's lines so far, without line endings.
    std::vector<std::string> lines;
    bool written[kNumKeys] = {};
    size_t equalsColumn = 13;  // where the "=" goes in lines that are added
    if (update) {
        size_t pos = 0;
        for (int number = 1; number < before.mapFirstLine - 1; number++) {
            const size_t end = original.find('\n', pos);
            std::string line(original.substr(pos, end - pos));
            pos = end + 1;
            if (!line.empty() && line.back() == '\r') {
                line.pop_back();
            }

            const int key = keyOfLine(line);
            if (key < kNumKeys) {
                const std::string value = headerValue(static_cast<HeaderKey>(key), level);
                written[key] = true;
                equalsColumn = line.find('=');
                if (value.empty()) {
                    continue;  // a text that was cleared
                }
                if (value != headerValue(static_cast<HeaderKey>(key), before)) {
                    const size_t hash = line.find('#');
                    const std::string comment = hash == std::string::npos ? "" : "  " + line.substr(hash);
                    line = line.substr(0, equalsColumn + 1) + " " + value + comment;
                }
            }
            lines.push_back(line);
        }
    }

    // Settings that aren't in there yet, before the blank lines above the map.
    size_t end = lines.size();
    while (end > 0 && trim(lines[end - 1]).empty()) {
        end--;
    }
    for (int i = 0; i < kNumKeys; i++) {
        const HeaderKey key = static_cast<HeaderKey>(i);
        const std::string value = headerValue(key, level);
        const bool required = key == kKeyName || key == kKeyQuota;
        if (!written[i] && (required || value != headerValue(key, defaults))) {
            std::string name = kKeyNames[i];
            name.resize(name.size() < equalsColumn ? equalsColumn : name.size() + 1, ' ');
            lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(end), name + "= " + value);
            end++;
        }
    }
    if (!update) {
        lines.push_back("");
    }

    lines.push_back("map:");
    for (int y = 0; y < level.height; y++) {
        std::string row;
        for (int x = 0; x < level.width; x++) {
            char c = charFromCell(level.at(x, y));
            for (int player = 0; player < kMaxPlayers; player++) {
                if (level.startCount[player] > 0 && level.starts[player] == GridPos{x, y}) {
                    c = static_cast<char>('1' + player);
                }
            }
            row += c;
        }
        lines.push_back(row);
    }

    std::string text;
    for (const std::string& line : lines) {
        text += line + newline;
    }
    return text;
}

int possibleGems(const Level& level) {
    int gems = 0;
    int glimmerbugs = 0;
    int nibblers = 0;
    int chests = 0;
    int prismGems = 0;  // the same, if every boulder, nut and emerald became a diamond
    bool hasMoss = false;
    bool hasPrism = false;
    bool hasCrumble = false;
    for (const Cell& cell : level.cells) {
        gems += possibleGemValue(cell);
        const bool heavy = cell.type == TileType::Boulder || cell.type == TileType::Nut ||
                           cell.type == TileType::Emerald || cell.type == TileType::Diamond ||
                           (cell.type == TileType::Quicksand && cell.variant == kLoadedSand);
        prismGems += heavy ? possibleGemValue({TileType::Diamond, 0}) : possibleGemValue(cell);
        hasPrism = hasPrism || cell.type == TileType::PrismWall;
        hasCrumble = hasCrumble || cell.type == TileType::CrumbleWall;
        glimmerbugs += cell.type == TileType::Glimmerbug;
        nibblers += cell.type == TileType::Nibbler;
        hasMoss = hasMoss || cell.type == TileType::Glowmoss || cell.type == TileType::Drop;
        chests += cell.type == TileType::Chest;
    }

    // Glowmoss (and a drop, which becomes moss) can turn into any number of emeralds,
    // so a level with moss is never short. Through a prism wall (twice, if need be) a
    // boulder (also one hidden in quicksand), nut or emerald can become a diamond, so
    // with a prism wall each of them counts as a diamond. Crumble walls drop boulders without end, so with a prism
    // wall too, a level is never short either.
    if (hasMoss || (hasPrism && hasCrumble)) {
        return -1;
    }
    int surpriseGems = 0;
    for (const auto& row : level.surprise) {
        for (const Cell& cell : row) {
            surpriseGems += possibleGemValue(cell);
        }
    }
    return (hasPrism ? prismGems : gems) + glimmerbugs * kGlimmerbugGemValue + nibblers * surpriseGems +
           chests * level.chestGems;
}

std::vector<LevelProblem> validateLevel(const Level& level) {
    std::vector<LevelProblem> problems;

    if (level.width < kMinLevelWidth || level.width > kMaxLevelWidth || level.height < kMinLevelHeight ||
        level.height > kMaxLevelHeight) {
        problems.push_back({level.mapFirstLine, -1, -1,
                            format("the map is %d x %d tiles; levels must be %d x %d to %d x %d", level.width,
                                   level.height, kMinLevelWidth, kMinLevelHeight, kMaxLevelWidth, kMaxLevelHeight)});
    }

    // Bedrock all around keeps everything inside the cave, so the simulation never has
    // to check the map edges. (A player start on the border shows up here too: start
    // cells are stored as Empty.)
    for (int y = 0; y < level.height; y++) {
        for (int x = 0; x < level.width; x++) {
            const bool border = x == 0 || y == 0 || x == level.width - 1 || y == level.height - 1;
            if (border && level.at(x, y).type != TileType::Bedrock) {
                problems.push_back({level.mapFirstLine + y, x, y, "the border must be bedrock ('#')"});
            }
        }
    }

    for (int player = 0; player < kMaxPlayers; player++) {
        if (level.startCount[player] != 1) {
            problems.push_back({level.mapFirstLine, -1, -1,
                                format("needs exactly one start for Player %d ('%c'), found %d", player + 1,
                                       '1' + player, level.startCount[player])});
        }
    }

    int lifts = 0;
    for (const Cell& cell : level.cells) {
        lifts += cell.type == TileType::Lift;
    }
    if (lifts == 0) {
        problems.push_back(
            {level.mapFirstLine, -1, -1, "needs at least one lift ('X')", LevelProblem::Kind::NoExit});
    }

    const int gems = possibleGems(level);
    if (gems >= 0 && gems < level.quota) {
        problems.push_back({level.quotaLine, -1, -1,
                            format("quota is %d, but the level can produce at most %d gems", level.quota, gems),
                            LevelProblem::Kind::QuotaTooHigh});
    }

    return problems;
}

std::vector<LevelProblem> levelWarnings(const Level& level) {
    std::vector<LevelProblem> warnings;

    // Pools of lava are set in bedrock: it's drawn right up to the rock, so beside or
    // above anything else it looks unfinished. Each row of a pool is reported once.
    const auto typeAt = [&level](int x, int y) {
        const bool inside = x >= 0 && y >= 0 && x < level.width && y < level.height;
        return inside ? level.at(x, y).type : TileType::Bedrock;
    };
    const auto holds = [&typeAt](int x, int y) {
        return typeAt(x, y) == TileType::GooPool || typeAt(x, y) == TileType::Bedrock;
    };
    for (int y = 0; y < level.height; y++) {
        bool reported = false;
        for (int x = 0; x < level.width; x++) {
            if (typeAt(x, y) != TileType::GooPool) {
                reported = false;
            } else if (!reported && (!holds(x - 1, y) || !holds(x + 1, y) || !holds(x, y + 1))) {
                warnings.push_back({level.mapFirstLine + y, x, y,
                                    "lava ('~') needs bedrock beside and under it"});
                reported = true;
            }
        }
    }

    // A dwarf without a chest stops collecting once his sack is full.
    bool chest = false;
    for (const Cell& cell : level.cells) {
        chest = chest || cell.type == TileType::Chest;
    }
    for (int y = 0; y < level.height && !chest; y++) {
        for (int x = 0; x < level.width; x++) {
            if (level.at(x, y).type == TileType::Dwarf) {
                warnings.push_back({level.mapFirstLine + y, x, y, "a dwarf ('D') needs a chest ('C') in the level",
                                    LevelProblem::Kind::NoChest});
            }
        }
    }

    return warnings;
}
