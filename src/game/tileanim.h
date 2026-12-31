/*
 * tileanim.h - Animations of objects and terrain.
 *
 * The animation sheet (assets/graphics/animations.png, drawn by
 * tools/make_placeholder_tiles.py) has one row per animation:
 *
 *   row 0: twinkle   (4 frames, overlay) a glint now and then on gems and keys
 *   row 1: sprinkle  (8 frames, overlay) stars round a door that can be entered:
 *                    a key door whose key the buddies hold, or the open exit
 *   row 2: goo pool  (8 frames) lava: a fine grain, churning slowly. The pattern is
 *                    4 x 4 cells; this is cell 0, the others are further down
 *   row 3: prism wall, active (8 frames) light running through its veins
 *   row 4: exit, open (4 frames) the archway's light pulsing, glitter rising
 *   row 5: bomb      (4 frames) its fuse spark flickering
 *   row 6: lantern, lit (4 frames) its flame flickering
 *   rows 7..10: dug dirt (8 frames, over the cell's own dirt) dug up, right, down,
 *                    left: what has crumbled away, a ragged front moving away from
 *                    the buddy, and crumbs dropping
 *   row 11: burst     (5 frames, overlay) sparkles where something was picked up
 *   row 12: splash    (8 frames, overlay) a moss drop landing, drawn above the new moss
 *   row 13: gulp     (8 frames, overlay) goo swallowing something, in the cell above it
 *   row 14: drop     (8 frames) a moss drop falling (0..3), or hanging (4..7)
 *   row 15: rubble   (6 frames, overlay) a nut cracking, a crumble wall dropping a
 *                    boulder
 *   row 16: harden   (5 frames, overlay) a glowmoss cell turning to an emerald or a
 *                    boulder
 *   row 17: sand     (6 frames, overlay) sand thrown up as something drops into
 *                    quicksand
 *   row 18: ripple   (4 frames, overlay) sand rippling round something sinking
 *   row 19: explosion (8 frames) a flash, a fireball, then smoke thinning out, over
 *                    the cloud's whole life (see kExplosionTicks)
 *   row 20: poof     (6 frames, overlay) a puff of cloud where a buddy was struck
 *   row 21: shatter  (6 frames, overlay) a diamond smashed by a boulder
 *   row 22: creep    (8 frames, overlay) a bud of glowmoss swelling in the middle
 *                    of a cell before the moss takes it (see World::mossCreeping),
 *                    drawn dimmed with the moss
 *   row 23: dug out  (8 frames, over the cell's own dirt) dirt dug by a buddy
 *                    reaching in: a ragged hole bursting open from the middle
 *   row 24: dirt puff (6 frames, overlay) clods and dust thrown up as it goes
 *   row 25: moss grow (6 frames, overlay) the bud bursting out to fill the cell as
 *                    the moss takes it, over what the cell was
 *   rows 26..28: goo pool (8 frames) cells 1..3 of its pattern of 4 x 4, row by row;
 *                    row 2 is cell 0
 *   rows 29, 30: surface (8 frames, overlay) a wave along the top of the lava where
 *                    there's cave above it; two cells wide
 *   rows 31, 32: bubble (8 frames, overlay) in the open cell above the lava: a bubble
 *                    swelling and bursting, and a little spurt
 *   rows 33..44: goo pool (8 frames) cells 4..15
 *   rows 45..48: star opal (32 frames, 8 to a row) its colours running through one
 *                    another, round and round
 *
 * Glowmoss isn't on the sheet: it glows brighter and dimmer as a whole, so its
 * seamless pattern stays seamless.
 *
 * Everything runs on the clock. Terrain that joins up with its neighbours (goo,
 * prism walls, moss) animates in step; glints and sprinkles get a different timing
 * per cell, so a field of gems doesn't flash all at once. Presentation only.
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
#include "tiles.h"
#include "tileset.h"

enum class TileAnim : uint8_t {
    Twinkle,
    Sprinkle,
    GooPool,
    PrismWall,
    Lift,
    Bomb,
    Lantern,
    DugUp,  // + Direction: DugRight, DugDown, DugLeft follow
    DugRight,
    DugDown,
    DugLeft,
    Burst,
    Splash,
    Gulp,
    Drop,
    Rubble,
    Harden,
    SandPuff,
    SandRipple,
    Explosion,
    Poof,
    Shatter,
    Creep,
    DugOut,
    DirtPuff,
    MossGrow,
    GooPoolCell1,  // cells 1..3 of the pool's pattern; GooPool is cell 0
    LavaSurface = GooPoolCell1 + 3,  // + 1 in every other column
    LavaSurfaceB,
    LavaBubble,
    LavaHop,
    GooPoolCell4,  // and cells 4..15
    StarOpal = GooPoolCell4 + 12,  // and three more rows: see drawStarOpal()
};

constexpr int kExplosionFrames = 8;
constexpr int kLavaFrames = 8;
constexpr int kLavaPoolCells = 4;  // the pool's pattern is this many cells wide and high

// The frame (column) of a looping animation at this time, for the cell at (x, y).
int tileAnimFrame(TileAnim anim, int x, int y, uint64_t ms);

// The row of the still lava at (x, y), in a pattern of kLavaPoolCells x kLavaPoolCells.
int lavaPoolRow(int x, int y);

// What bubbles up from the lava below the open cell at (x, y): the frame, and in anim
// which kind of bubble. -1 most of the time.
int lavaBubbleFrame(int x, int y, uint64_t ms, TileAnim& anim);

// The glint on a gem or key at (x, y): its frame, or -1 when it isn't glinting.
int twinkleFrame(int x, int y, uint64_t ms);

// The glints of an active prism wall, kPrismGlints per cell, each at its own time and
// somewhere else every time: the frame of glint k (of TileAnim::Twinkle), or -1 while
// it doesn't show, and how far from the cell's own place it is drawn.
constexpr int kPrismGlints = 2;
int prismGlint(int x, int y, int k, uint64_t ms, float& dx, float& dy);

// The glints of a star opal: as for the prism wall, but more of them and more often, and
// they stay on the stone.
constexpr int kOpalGlints = 3;
int opalGlint(int x, int y, int k, uint64_t ms, float& dx, float& dy);

// Draws a star opal with its colours on the move (anims: the animation sheet). x and y are
// its cell: neighbours are a little out of step, so a shimmer runs over a hoard of them.
void drawStarOpal(SDL_Renderer* renderer, const Tileset& anims, int x, int y, uint64_t ms, float sx, float sy,
                  double angle = 0.0);

// Where on the sprite of this type the glint sits, from the middle of the cell, in
// pixels. False for types that don't glint.
bool twinkleOffset(TileType type, float& dx, float& dy);

// Glowmoss brightness at this time, 0..1, for SDL's colour modulation.
float glowmossBrightness(uint64_t ms);
