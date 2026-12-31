/*
 * leveledit.h - Changing a level: what the level editor does to one, without the editor.
 *
 * Every level that comes out of these is sound where it matters for playing it: a
 * bedrock border all around, and exactly one start for each player inside it.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include "level.h"

// A fresh level to build on: a small cave full of dirt, with both starts and an exit.
Level newLevel();

// Puts the tile with map character c at (x, y). '1' and '2' move that player's start
// there. The border and the cells the players start on can't be painted over. Returns
// whether anything changed.
bool paintCell(Level& level, int x, int y, char c);

// The level made larger or smaller at its right and bottom sides. New cells are dirt;
// starts that would be cut off move to the nearest cell that's left.
Level resizedLevel(const Level& level, int width, int height);

// Mends the border and the starts of a level from a file.
void repairLevel(Level& level);

// The map character at (x, y), including the starts.
char charAt(const Level& level, int x, int y);
