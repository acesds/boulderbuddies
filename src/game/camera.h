/*
 * camera.h - Which part of the cave is on screen.
 *
 * The camera follows a target point (one player, or the midpoint between two) and
 * never shows anything outside the level. In 1P it has a small dead zone, so small
 * moves don't shift the whole screen; in 2P it centres on the midpoint exactly.
 * The leash that keeps two players on screen together is in the simulation (see world.h).
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

class Camera {
 public:
    // Sets the level size (in pixels) and jumps straight to the target.
    void reset(float levelWidth, float levelHeight, float targetX, float targetY);

    // Moves to keep the target point (level pixels) in view, by at most maxStep pixels
    // per axis, so a sudden jump of the target (a player dies or comes back far away)
    // becomes a quick glide instead of a cut.
    void follow(float targetX, float targetY, bool useDeadZone, float maxStep);

    // Top-left corner of the view in level pixels, snapped to whole pixels.
    int x() const;
    int y() const;

 private:
    void clampToLevel();

    float m_x = 0;
    float m_y = 0;
    float m_levelWidth = 0;
    float m_levelHeight = 0;
};
