/*
 * menucave.h - The cave chamber behind the menus.
 *
 * The menus sit in an open cavern, drawn from the game's own tiles: rock walls with
 * ragged edges coming in from the sides and the ceiling, a few emeralds glinting in
 * them, two lit lanterns either side of the title, and glowmoss pulsing on the
 * underside of the walls (where the drip dodge's drops come from, see menustage.h).
 * A tunnel runs the full width along the bottom, over the floor the buddies walk on.
 *
 * Everything but the lanterns' flames and the gems is drawn dimmed, so it stays a
 * backdrop and the menu text reads as well as on black.
 *
 * A few dust motes drift up through the air, catching the light near the lanterns.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <SDL3/SDL.h>
#include <cstdint>
#include "tileset.h"

// The whole screen. ms: SDL_GetTicks(), for the moss, glints, flames and dust.
void drawMenuCave(SDL_Renderer* renderer, const Tileset& tiles, const Tileset& anims, uint64_t ms);

// Sparkles glinting now and then at random points round the edge of the title's
// lettering, given as its box (x, y, w, h): along the tops and bottoms of the
// capitals and at either end. Drawn over the title.
void drawTitleSparkles(SDL_Renderer* renderer, const Tileset& anims, const SDL_FRect& title, uint64_t ms);

// The moss patches on the underside of the walls, as the left edge of the cell a
// drop hangs in below each, and how high above the floor that cell is (a little
// higher than the cell below the moss: a hanging drop's tip is in the moss's ragged
// edge, as in the game).
constexpr float kMenuMossX[] = {88, 136, 952, 1144};
constexpr float kMenuDropLift = 104.0f;
