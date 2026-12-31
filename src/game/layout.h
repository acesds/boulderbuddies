/*
 * layout.h - Where things go on the 320x240 logical screen.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include "video.h"

constexpr int kTileSize = 48;

// The HUD is one tile row at the top; the playfield fills the rest: 26 2/3 x 14
// tiles. Caves narrower than the playfield are drawn centred.
constexpr int kHudHeight = kTileSize;
constexpr int kPlayfieldWidth = kLogicalWidth;                 // 1280
constexpr int kPlayfieldHeight = kLogicalHeight - kHudHeight;  // 672
