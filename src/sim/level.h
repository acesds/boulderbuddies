/*
 * level.h - A level as it comes from its file: the map plus its settings.
 *
 * Level files are plain text: a header of "key = value" lines, then "map:" and one
 * character per tile. The full format and tile legend are in docs/level-format.md.
 *
 * Loading has two steps with different jobs:
 *   parseLevel()    - can the file be read at all? Stops at the first syntax error.
 *   validateLevel() - is it a sound level (border, starts, lift, enough gems)?
 *                     Reports every problem at once, for the editor and levelcheck.
 *   levelWarnings() - things that play fine but don't look right, e.g. a lava pool
 *                     one cell wide. Levelcheck shows them (the editor only a
 *                     missing chest); they never stop a
 *                     level from being played.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>
#include "simconstants.h"
#include "tiles.h"

// One screen (20 x 14 tiles) is the smallest level, so the camera never has to deal
// with a cave smaller than the view.
constexpr int kMinLevelWidth = 20;
constexpr int kMinLevelHeight = 14;
constexpr int kMaxLevelWidth = 256;
constexpr int kMaxLevelHeight = 256;

// In characters, not bytes: the texts are UTF-8.
constexpr int kMaxLevelNameLength = 32;
constexpr int kMaxLevelHintLength = 160;
constexpr int kSurpriseSize = 3;

struct GridPos {
    int x = 0;
    int y = 0;
};

constexpr bool operator==(const GridPos& a, const GridPos& b) {
    return a.x == b.x && a.y == b.y;
}

struct Level {
    std::string name;
    std::string nameDe;                                // the name in German, empty without a translation
    std::string hint;                                  // a line or two for the player, may be empty
    std::string hintDe;                                // the hint in German, empty without a translation
    int quota = 0;                                     // gems needed to open the lift
    int timeLimit = 0;                                 // seconds, 0 = no limit
    uint32_t seed = 1;                                 // for the simulation's random numbers
    int mossMax = 0;                                   // glowmoss size limit before it turns to boulders, 0 = no limit
    bool mossDripsOnly = false;                        // glowmoss spreads only by dripping (moss_grow = drip)
    bool mossDirtOnly = false;                         // glowmoss grows only into dirt, and drips (moss_grow = dirt)
    bool mossEachPatch = false;  // every patch of glowmoss hardens (or overgrows) on its own (moss_harden = each)
    int mossGrowSeconds = kMossGrowOneIn / kTicksPerSecond;  // each moss cell grows on average once in this long; 0: a flood
    int floodTicks = kMossFloodCreepTicks;  // in a flood, how long the moss takes to creep into the next cell
    int dripSeconds = kMossDripOneIn / kTicksPerSecond;      // each moss cell with room drips on average once in this long; 0: never
    int crumbleSeconds = kCrumbleOneIn / kTicksPerSecond;    // each crumble wall with room drops a boulder once in this long
    int lanternSeconds = kLanternSeconds;  // how long a lantern burns
    int lanternRange = kLanternRange;      // how far away it lures bugs, in tiles
    int dwarfAngerSeconds = kDwarfAngerSeconds;  // how long a robbed dwarf is furious; 0: for good
    bool dwarfsAsleep = false;  // the dwarfs sleep until a noise wakes them (dwarfs = asleep)
    int chestGems = 0;          // what's in every chest from the start
    bool termitesSideways = false;  // Termites go left or right first (termites = sideways)
    int prismSeconds = 10;                             // how long a prism wall stays active
    Cell surprise[kSurpriseSize][kSurpriseSize] = {};  // what a crushed Nibbler leaves, [y][x]

    int width = 0;
    int height = 0;
    std::vector<Cell> cells;  // row by row; player start cells are Empty
    GridPos starts[kMaxPlayers];
    int startCount[kMaxPlayers] = {};
    int mapFirstLine = 0;  // file line of the first map row, for messages
    int quotaLine = 0;     // file line of "quota = ...", for messages

    const Cell& at(int x, int y) const {
        return cells[static_cast<size_t>(y) * width + x];
    }
};

// Why a file couldn't be parsed. line is 1-based, 0 if not about a line.
struct LevelError {
    int line = 0;
    std::string message;
};

// Something wrong with an otherwise readable level. x/y are -1 if the problem isn't
// about one cell.
struct LevelProblem {
    enum class Kind { Other, NoExit, QuotaTooHigh, NoChest };

    int line = 0;
    int x = -1;
    int y = -1;
    std::string message;
    Kind kind = Kind::Other;  // those the editor explains in the player's language
};

bool parseLevel(std::string_view text, Level& level, LevelError& error);
bool loadLevelFile(const char* path, Level& level, LevelError& error);

// The level as the text of a level file, which parseLevel() reads back the same.
// Settings at their defaults are left out. With the text the level came from, only what
// has changed is different from it: the comments, the order and the spacing stay.
std::string formatLevel(const Level& level, std::string_view original = {});

// The most gems the level can produce, or -1 if there's no end to them (see
// docs/level-format.md on how they're counted).
int possibleGems(const Level& level);

std::vector<LevelProblem> validateLevel(const Level& level);
std::vector<LevelProblem> levelWarnings(const Level& level);

// The map character for a cell and back. '1' and '2' (player starts) are not cells.
bool cellFromChar(char c, Cell& cell);
char charFromCell(const Cell& cell);
