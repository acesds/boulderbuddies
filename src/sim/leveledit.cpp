/*
 * leveledit.cpp - Changing a level: what the level editor does to one, without the editor.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "leveledit.h"

#include <cstdlib>

namespace {
    constexpr int kNewWidth = 32;
    constexpr int kNewHeight = 18;
    constexpr int kNewQuota = 10;

    bool isInside(const Level& level, int x, int y) {
        return x > 0 && y > 0 && x < level.width - 1 && y < level.height - 1;
    }

    Cell& cellAt(Level& level, int x, int y) {
        return level.cells[static_cast<size_t>(y) * level.width + x];
    }

    // Moves a start that isn't inside the border (or is where the other player starts)
    // to the nearest cell where it can be.
    void placeStart(Level& level, int player) {
        const GridPos wanted = level.starts[player];
        const GridPos other = level.starts[1 - player];
        const bool otherPlaced = level.startCount[1 - player] > 0;
        int nearest = -1;
        for (int y = 1; y < level.height - 1; y++) {
            for (int x = 1; x < level.width - 1; x++) {
                const int distance = std::abs(x - wanted.x) + std::abs(y - wanted.y);
                if ((nearest < 0 || distance < nearest) && !(otherPlaced && other == GridPos{x, y})) {
                    nearest = distance;
                    level.starts[player] = {x, y};
                }
            }
        }
        level.startCount[player] = 1;
        cellAt(level, level.starts[player].x, level.starts[player].y) = {};
    }
}

Level newLevel() {
    Level level;
    level.quota = kNewQuota;
    level.width = kNewWidth;
    level.height = kNewHeight;
    level.cells.assign(static_cast<size_t>(kNewWidth) * kNewHeight, Cell{TileType::Dirt, 0});
    level.starts[0] = {2, 2};
    level.starts[1] = {3, 2};
    level.startCount[0] = level.startCount[1] = 1;
    repairLevel(level);
    cellAt(level, kNewWidth - 3, kNewHeight - 3) = {TileType::Lift, 0};
    return level;
}

bool paintCell(Level& level, int x, int y, char c) {
    if (!isInside(level, x, y)) {
        return false;
    }
    for (const GridPos& start : level.starts) {
        if (start == GridPos{x, y}) {
            return false;
        }
    }
    if (c == '1' || c == '2') {
        level.starts[c - '1'] = {x, y};
        cellAt(level, x, y) = {};
        return true;
    }
    Cell cell;
    if (!cellFromChar(c, cell) || cellAt(level, x, y) == cell) {
        return false;
    }
    cellAt(level, x, y) = cell;
    return true;
}

Level resizedLevel(const Level& level, int width, int height) {
    Level resized = level;
    resized.width = width;
    resized.height = height;
    resized.cells.assign(static_cast<size_t>(width) * height, Cell{TileType::Dirt, 0});
    for (int y = 1; y < height - 1; y++) {
        for (int x = 1; x < width - 1; x++) {
            if (isInside(level, x, y)) {
                cellAt(resized, x, y) = level.at(x, y);
            }
        }
    }
    repairLevel(resized);
    return resized;
}

void repairLevel(Level& level) {
    for (int y = 0; y < level.height; y++) {
        for (int x = 0; x < level.width; x++) {
            if (!isInside(level, x, y)) {
                cellAt(level, x, y) = {TileType::Bedrock, 0};
            }
        }
    }
    for (int player = 0; player < kMaxPlayers; player++) {
        placeStart(level, player);
    }
}

char charAt(const Level& level, int x, int y) {
    for (int player = 0; player < kMaxPlayers; player++) {
        if (level.startCount[player] > 0 && level.starts[player] == GridPos{x, y}) {
            return static_cast<char>('1' + player);
        }
    }
    return charFromCell(level.at(x, y));
}
