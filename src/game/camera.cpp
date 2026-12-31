/*
 * camera.cpp - Camera following.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "camera.h"

#include <SDL3/SDL.h>
#include "layout.h"

namespace {
    // Half the size of the 1P dead zone around the screen centre, in pixels.
    constexpr float kDeadZoneHalfWidth = 2.0f * kTileSize;
    constexpr float kDeadZoneHalfHeight = 1.5f * kTileSize;

    // How far the camera must move so that target sits inside [centre - half, centre + half].
    float deadZoneShift(float target, float centre, float half) {
        if (target > centre + half) {
            return target - (centre + half);
        }
        if (target < centre - half) {
            return target - (centre - half);
        }
        return 0;
    }
}

void Camera::reset(float levelWidth, float levelHeight, float targetX, float targetY) {
    m_levelWidth = levelWidth;
    m_levelHeight = levelHeight;
    m_x = targetX - kPlayfieldWidth / 2.0f;
    m_y = targetY - kPlayfieldHeight / 2.0f;
    clampToLevel();
}

void Camera::follow(float targetX, float targetY, bool useDeadZone, float maxStep) {
    const float centreX = m_x + kPlayfieldWidth / 2.0f;
    const float centreY = m_y + kPlayfieldHeight / 2.0f;

    float shiftX = 0;
    float shiftY = 0;
    if (useDeadZone) {
        shiftX = deadZoneShift(targetX, centreX, kDeadZoneHalfWidth);
        shiftY = deadZoneShift(targetY, centreY, kDeadZoneHalfHeight);
    } else {
        shiftX = targetX - centreX;
        shiftY = targetY - centreY;
    }

    m_x += SDL_clamp(shiftX, -maxStep, maxStep);
    m_y += SDL_clamp(shiftY, -maxStep, maxStep);
    clampToLevel();
}

int Camera::x() const {
    return static_cast<int>(SDL_floorf(m_x));
}

int Camera::y() const {
    return static_cast<int>(SDL_floorf(m_y));
}

void Camera::clampToLevel() {
    // A level smaller than the playfield is centred instead (negative position).
    m_x = m_levelWidth < kPlayfieldWidth ? (m_levelWidth - kPlayfieldWidth) / 2.0f
                                         : SDL_clamp(m_x, 0.0f, m_levelWidth - kPlayfieldWidth);
    m_y = m_levelHeight < kPlayfieldHeight ? (m_levelHeight - kPlayfieldHeight) / 2.0f
                                           : SDL_clamp(m_y, 0.0f, m_levelHeight - kPlayfieldHeight);
}
