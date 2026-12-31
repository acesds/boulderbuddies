/*
 * playeranim.h - Which way a buddy faces and which frame of the player sheet shows.
 *
 * The player sheet (assets/graphics/players.png, drawn by
 * tools/make_placeholder_tiles.py) has one row per character and view and one column
 * per pose:
 *
 *   row  0..2: Franka front (walking down), back (walking up), side (facing right)
 *   row  3..5: Tilda, the same
 *   column 0: standing      1..4: walk cycle     5, 6: pushing (side view only)
 *   column 7: reaching      8: crouching (putting down dynamite)
 *   column 9: straining against a boulder that won't budge (side view only)
 *   column 10..13: idle poses (front view only), different for each buddy
 *   column 14: struck, jumping in shock      15: ta-da, back again (front view only)
 *
 * A buddy who stands still for a few seconds turns to face the camera and plays an
 * idle routine (Franka taps her foot and flicks her ponytail, Tilda bounces and
 * yawns), then stands a while, then plays it again.
 *
 * A buddy who dies jumps in shock and shakes for a moment where it happened, then
 * vanishes in a puff (the play screen draws that). One who comes back fades in among
 * sprinkling stars and holds a ta-da pose, until they move.
 *
 * Facing left uses the side view, mirrored. Two walk frames make one step and a step
 * takes one cell, so the walk cycle covers two cells, and the feet always match how
 * far the buddy has slid.
 *
 * All of this is presentation only: it reads what the World did and never feeds
 * back into it, so replays and recorded solutions don't depend on it.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <vector>
#include "palette.h"
#include "tileset.h"
#include "world.h"

enum class PlayerView : uint8_t { Front, Back, Side };
constexpr int kPlayerViews = 3;

// Columns of the player sheet.
constexpr int kStandColumn = 0;
constexpr int kWalkColumn = 1;  // the first of kWalkFrames
constexpr int kWalkFrames = 4;
constexpr int kPushColumn = 5;  // the first of two
constexpr int kReachColumn = 7;
constexpr int kCrouchColumn = 8;
constexpr int kStrainColumn = 9;
constexpr int kIdleColumn = 10;  // the first of four
constexpr int kShockColumn = 14;
constexpr int kCheerColumn = 15;

// How long a struck buddy shows before the puff.
constexpr int kShockTicks = 3;

// The idle routine on its own, one pose per tick, for the menu: how many ticks it
// lasts, and the column of the player sheet at a tick of it (front view).
int idleRoutineTicks(Character character);
int idleRoutineColumn(Character character, int tick);

class PlayerAnim {
 public:
    // At the start of a level: standing, facing down.
    void reset();

    // After each tick: what player `index` did, from its state, the tick's events
    // and its input (a buddy whose player holds a button isn't idle, even if
    // nothing happens).
    void update(const PlayerState& player, int index, const std::vector<Event>& events, const PlayerInput& input);

    // The frame to draw, alpha of the way from the last tick to the next.
    SheetCell frame(Character character, float alpha) const;

    // Just died: still showing, struck, where it happened.
    bool struck() const {
        return m_shockTicks > 0;
    }

    // How far (0..1) a buddy struck walking into an enemy has lunged into it: over
    // the first tick after, then they stay there.
    float lunge(float alpha) const {
        if (m_shockTicks < kShockTicks) {
            return 1.0f;
        }
        const float t = alpha < 0.0f ? 0.0f : (alpha > 1.0f ? 1.0f : alpha);
        return t * (2.0f - t);  // fast at first, easing in
    }


 private:
    enum class Pose : uint8_t {
        Stand,
        Walk,    // moved one cell
        Push,    // moved one cell, pushing a boulder or bomb
        Shove,   // pushed by reaching, without moving
        Reach,   // reached out without moving
        Crouch,  // put down dynamite
        Strain,  // pushed, but the boulder didn't budge
    };

    void face(GridPos direction);

    Direction m_facing = Direction::Down;
    Pose m_pose = Pose::Stand;  // during the last tick
    int m_steps = 0;            // cells walked so far: which foot is next
    int m_stillTicks = 0;       // ticks in a row standing still, for the idle routine
    int m_shockTicks = 0;       // > 0: just died, see struck()
};
