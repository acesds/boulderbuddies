/*
 * tiles.h - What can be in one cell of the cave.
 *
 * Every cell holds exactly one thing: terrain, an object, or an enemy. Players are not
 * stored in the grid; they live next to it in the World (see world.h). The variant
 * byte carries the little per-cell detail a type needs, e.g. which colour a key is.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <cstdint>

enum class TileType : uint8_t {
    // Terrain
    Empty,
    Dirt,
    Bedrock,
    BrickWall,
    CrumbleWall,
    GhostWall,
    Quicksand,
    Glowmoss,
    PrismWall,
    GooPool,
    Door,  // variant: KeyColor
    Lift,
    Explosion,  // only while the game runs, never in a level file; see World

    // Objects
    Boulder,
    Emerald,
    Diamond,
    Nut,
    Bomb,
    Drop,  // a drop of glowmoss slime: falls, and becomes moss where it lands
    Dynamite,
    Key,  // variant: KeyColor
    Lantern,  // variant: 1 while it burns
    StarOpal, // the toughest gem: no explosion, boulder or Nibbler can harm it
    HardNut,  // variant: 1 once cracked; the second knock opens it, with a star opal inside
    Chest,    // where a dwarf takes his gems; variant: 1 while there are any in it
    Dwarf,    // not an enemy: he collects gems (see World::DwarfInfo)

    // Enemies
    Termite,
    Flutter,
    Glimmerbug,
    Nibbler,
};

enum class KeyColor : uint8_t { Red, Yellow, Green, Blue };
constexpr int kNumKeyColors = 4;

// Glowmoss with this variant only drips: it never grows into the cells next to it,
// whatever the level's moss_grow. The drops it lets fall become ordinary moss.
constexpr uint8_t kDrippingMoss = 1;

// Quicksand with this variant in a level has a boulder hidden in it from the start.
// Only levels have it: in a running world all quicksand is alike, and what's sunk in
// it is part of its state (World::quicksandContent).
constexpr uint8_t kLoadedSand = 1;

// A dwarf with this variant in a level is the king: he wears a crown, that's all. In a
// running world it's in World::DwarfInfo.
constexpr uint8_t kDwarfKing = 1;

struct Cell {
    TileType type = TileType::Empty;
    uint8_t variant = 0;
};

constexpr bool operator==(const Cell& a, const Cell& b) {
    return a.type == b.type && a.variant == b.variant;
}

// Terrain fills its whole cell; objects and enemies sit on an empty background and
// can move (or be collected) later.
constexpr bool isObject(TileType type) {
    return type >= TileType::Boulder && type <= TileType::Dwarf;
}

constexpr bool isEnemy(TileType type) {
    return type >= TileType::Termite;
}

// Heavy objects fall when there is nothing below them, and roll off rounded things.
constexpr bool isHeavy(TileType type) {
    return type == TileType::Boulder || type == TileType::Emerald || type == TileType::Diamond ||
           type == TileType::Nut || type == TileType::Bomb || type == TileType::StarOpal || type == TileType::HardNut;
}

// What a knock opens, with a gem inside.
constexpr bool isNut(TileType type) {
    return type == TileType::Nut || type == TileType::HardNut;
}

// Heavy objects roll off these sideways (a dwarf wears a round helmet). Everything else
// (dirt, bedrock, players, enemies) is flat.
constexpr bool isRounded(TileType type) {
    return isHeavy(type) || type == TileType::BrickWall || type == TileType::CrumbleWall || type == TileType::Dwarf;
}

// What a gem is worth towards the quota; 0 for everything that isn't a gem.
constexpr int gemValue(TileType type) {
    return type == TileType::Emerald ? 1 : type == TileType::Diamond ? 3 : type == TileType::StarOpal ? 5 : 0;
}
