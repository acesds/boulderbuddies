/*
 * enemyanim.h - Which frame of the enemy sheet shows for an enemy.
 *
 * The enemy sheet (assets/graphics/enemies.png, drawn by
 * tools/make_placeholder_tiles.py) has one row per enemy, in the order of the enemy
 * tile types, and up to eight frames:
 *
 *   Termite     0..3: standing, antennae wiggling; 4..7: walking
 *   Flutter     0..3: wings beating, all the time (a moth, seen from above)
 *   Glimmerbug  0..3: twinkling, standing; 4..7: the same, walking
 *   Nibbler     0..3: chomping, all the time
 *
 * The Glimmerbug and the Flutter are drawn heading up and turned to the way they
 * head (shut in, they scrabble and turn on the spot). Everything runs on the clock; the walkers
 * only step their legs while they slide into a cell.
 * Presentation only, like playeranim.h.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <cstdint>
#include "tileset.h"
#include "world.h"

// The frame for an enemy of the given type. moving: it slid into its cell this tick;
// heading: which way it goes; ms: a clock in milliseconds.
SheetCell enemyFrame(TileType type, bool moving, Direction heading, uint64_t ms);
