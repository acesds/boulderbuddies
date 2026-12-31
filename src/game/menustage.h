/*
 * menustage.h - Franka and Tilda on the strip of cave floor under the menus.
 *
 * Between scenes each buddy stands in their corner and now and then plays their
 * idle routine, at their own random times, never both at once. Every 15 to 25 seconds a short scene
 * plays, and both end up back in their corners:
 *
 *   - Boulder push: Franka walks off and comes back pushing a boulder, which sticks
 *     halfway. She strains; Tilda comes over to help, and together they get it
 *     rolling away. Ta-da, and home again.
 *   - Nibbler chase: a Nibbler peeks in, munching. Franka jumps and runs, Tilda
 *     jumps and runs, the Nibbler goes after them and off. They come back from the
 *     other side, a little sheepish.
 *   - Gem race: an emerald sparkles into being. Both race for it; one wins, picks
 *     it up and cheers, and the other one is a bit put out.
 *   - Copycat: one sneaks up behind the other and copies everything she does, a
 *     moment late, until she turns round in the middle of it. They laugh it off.
 *   (These two come both ways round: a scene mirrored, with the buddies swapped.)
 *   - Moth visit: a moth flutters in and hovers. Tilda reaches up after it, just
 *     too short; it flits off over her head and swoops so low that Franka ducks.
 *   - Drip dodge: moss drops form at the top of the screen and fall. Franka hops
 *     aside and back; Tilda ends up boxed in between two splashes. Phew.
 *
 * The scenes come in a shuffled order: each once before any comes again.
 *
 * A scene is a list of steps for each actor (the two buddies and a prop): how long,
 * where to by the end of it, and what they're doing meanwhile. Everything runs on
 * the clock and is presentation only.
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
#include <vector>
#include "palette.h"
#include "tileset.h"

class MenuStage {
 public:
    // Everyone home, the next scene some way off. ms: SDL_GetTicks().
    void reset(uint64_t ms);
    void update(uint64_t ms);

    // The actors, standing on the floor whose top is at floorY.
    void draw(SDL_Renderer* renderer, const Tileset& tiles, const Tileset& players, const Tileset& enemies,
              const Tileset& anims, float floorY) const;

 private:
    void drawBuddy(SDL_Renderer* renderer, const Tileset& players, Character character, float y) const;
    void drawProp(SDL_Renderer* renderer, const Tileset& tiles, const Tileset& enemies, const Tileset& anims,
                  float y) const;

    uint64_t m_now = 0;
    int m_scene = -1;  // playing, else -1
    uint64_t m_sceneStart = 0;
    uint64_t m_nextScene = 0;
    int m_lastScene = -1;
    std::vector<int> m_deck;  // the scenes in a shuffled order, see update()
    size_t m_deckPos = 0;
    uint64_t m_idleStart[kNumCharacters] = {};  // the routine started then, if > m_nextIdle's last
    uint64_t m_nextIdle[kNumCharacters] = {};
};
