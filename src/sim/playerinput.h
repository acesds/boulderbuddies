/*
 * playerinput.h - What one player is pressing during one simulation tick.
 *
 * This is the only thing the simulation ever sees from input: the platform layer
 * fills it from joysticks and keyboards, tests and replays fill it directly.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

struct PlayerInput {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool action = false;
};

// Merges two inputs: a button counts as pressed if either side presses it. Used to
// combine keyboard and joystick, and to latch short taps between ticks.
constexpr PlayerInput operator|(const PlayerInput& a, const PlayerInput& b) {
    return {a.up || b.up, a.down || b.down, a.left || b.left, a.right || b.right, a.action || b.action};
}

constexpr PlayerInput& operator|=(PlayerInput& a, const PlayerInput& b) {
    a = a | b;
    return a;
}
