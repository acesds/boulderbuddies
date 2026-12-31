/*
 * enemyanim.cpp - Frames for the enemies.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "enemyanim.h"


namespace {

    constexpr int kFrames = 4;
    constexpr int kWalkColumn = 4;  // Termite and Glimmerbug: the walking frames

    // Milliseconds per frame of the things that run on the clock.
    constexpr uint64_t kFlapMs = 105;  // the moth's wings: a quick, fluttering beat
    constexpr uint64_t kChompMs = 130;
    constexpr uint64_t kTwinkleMs = 280;
    constexpr uint64_t kBeetleStepMs = 45;                      // Glimmerbug's legs, walking: a frantic scuttle
    constexpr uint64_t kWiggleMs = 150;                         // Termite's antennae, standing
    constexpr uint64_t kScuttleMs = 55;                         // Termite's legs, walking

}  // namespace

SheetCell enemyFrame(TileType type, bool moving, Direction heading, uint64_t ms) {
    SheetCell cell;
    cell.row = static_cast<int>(type) - static_cast<int>(TileType::Termite);
    switch (type) {
        case TileType::Termite:
            cell.column = moving ? kWalkColumn + static_cast<int>(ms / kScuttleMs % kFrames)
                                 : static_cast<int>(ms / kWiggleMs % kFrames);
            break;
        case TileType::Flutter:
            cell.column = static_cast<int>(ms / kFlapMs % kFrames);
            cell.angle = 90.0 * static_cast<int>(heading);  // seen from above, like the beetle
            break;
        case TileType::Glimmerbug:
            cell.column = static_cast<int>(ms / kTwinkleMs % kFrames);
            if (moving) {
                cell.column = kWalkColumn + static_cast<int>(ms / kBeetleStepMs % kFrames);
            }
            cell.angle = 90.0 * static_cast<int>(heading);  // Up, Right, Down, Left
            break;
        case TileType::Nibbler:
            cell.column = static_cast<int>(ms / kChompMs % kFrames);
            break;
        default:
            break;
    }
    return cell;
}
