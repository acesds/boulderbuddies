/*
 * palette.h - The game's colours, and who Franka and Tilda are on screen.
 *
 * Interface colours, plus each buddy's signature colour. The cave itself is drawn
 * from the sprite sheet (see tileset.h).
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <SDL3/SDL.h>

struct Color {
    Uint8 r;
    Uint8 g;
    Uint8 b;
};

inline void setDrawColor(SDL_Renderer* renderer, Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, SDL_ALPHA_OPAQUE);
}

// The two playable characters. Their gameplay is identical; only looks differ.
enum Character { kFranka, kTilda, kNumCharacters };

constexpr const char* kCharacterNames[kNumCharacters] = {"Franka", "Tilda"};
constexpr Color kCharacterColors[kNumCharacters] = {
    {240, 138, 36},  // Franka: warm orange
    {42, 184, 200},  // Tilda: teal
};

// User interface
constexpr Color kUiBackground = {20, 16, 24};
constexpr Color kUiText = {230, 222, 200};
constexpr Color kUiDim = {140, 128, 120};
constexpr Color kUiDisabled = {80, 72, 76};
constexpr Color kUiHighlight = {255, 208, 80};
constexpr Color kUiError = {240, 96, 80};
constexpr Color kUiShadow = {0, 0, 0};
constexpr Color kUiFrameLight = {178, 164, 172};  // dialog borders: lit at the top,
constexpr Color kUiFrameDark = {88, 74, 90};      // in the shade at the bottom
constexpr Color kUiPanelTop = {42, 34, 52};       // inside them, running down to the background
