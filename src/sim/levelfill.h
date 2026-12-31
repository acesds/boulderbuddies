/*
 * levelfill.h - Fills a level with a random cave, so nobody has to start from nothing.
 *
 * What comes out is a start to build on: the players are safe at first, nothing falls
 * before anyone moves, and the exit and enough gems can be reached. Whether the cave can
 * be won, or is any fun, is up to its builder.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <cstdint>
#include "level.h"

enum class FillStyle : uint8_t {
    Classic,  // dirt with little hollows and tunnels
    Caverns,  // winding open caves between dirt and bedrock
};

enum class FillAmount : uint8_t { None, Few, Some, Many };
constexpr int kNumFillAmounts = 4;

// What can be scattered, each in an amount of its own.
enum class FillTiles : uint8_t {
    Gems,
    Boulders,
    Nuts,
    Bombs,  // and dynamite
    Walls,
    Termites,
    Flutters,
    Glimmerbugs,
    Nibblers,
    Moss,
    Lava,
    Dwarfs,  // and a chest
    Count
};
constexpr int kNumFillTiles = static_cast<int>(FillTiles::Count);

struct FillSettings {
    FillStyle style = FillStyle::Classic;
    bool onlyDirt = false;  // fill only what's dirt, and leave all that's been built alone
    uint32_t seed = 1;      // another one makes another cave
    FillAmount amounts[kNumFillTiles] = {
        FillAmount::Some,  // gems
        FillAmount::Some,  // boulders
        FillAmount::Few,   // nuts
        FillAmount::Few,   // bombs
        FillAmount::Few,   // walls
        FillAmount::Few,   // Termites
        FillAmount::Few,   // Flutters
        FillAmount::Few,   // Glimmerbugs
        FillAmount::None,  // Nibblers
        FillAmount::None,  // moss
        FillAmount::None,  // lava
        FillAmount::None,  // dwarfs
    };

    FillAmount& amount(FillTiles tiles) {
        return amounts[static_cast<int>(tiles)];
    }
    FillAmount amount(FillTiles tiles) const {
        return amounts[static_cast<int>(tiles)];
    }
};

// The level, filled. Its size and the players' starts stay as they are. The quota becomes
// about three quarters of the gems in reach. Where moss or Nibblers come in and the level
// doesn't say yet when moss turns to boulders or what a Nibbler leaves, it gets that, too.
Level filledLevel(const Level& level, const FillSettings& settings);

// Whether player 1 can get to an exit just by walking and digging, without pushing or
// blowing up anything or going through a door.
bool exitInReach(const Level& level);
