/*
 * video.h - The game window and its renderer, presenting a fixed 320x240 logical screen.
 *
 * Everything draws in logical pixels; SDL scales the result to the window by whole
 * multiples (integer scaling, letterboxed), which keeps the pixel art crisp.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <SDL3/SDL.h>

// Everything is drawn on a canvas of this size, which is then scaled to the window.
// 16:9, so it fills modern screens: exactly 1.5x on 1080p, 2x on 1440p, 3x on 4K.
constexpr int kLogicalWidth = 1280;
constexpr int kLogicalHeight = 720;

class Video {
 public:
    // Opens the window and renderer. The window is as large as fits on the screen at a
    // whole-number or half-number scale. Logs the SDL error and returns false on failure.
    bool init(const char* title, bool fullscreen);
    void shutdown();

    // A frame: beginFrame() points rendering at the canvas and clears it; endFrame()
    // scales the canvas into the window (keeping its shape, black bars around) and
    // shows it.
    void beginFrame();
    void endFrame();

    // Fullscreen is borderless at desktop resolution, so switching is instant.
    bool isFullscreen() const;
    void setFullscreen(bool fullscreen);

    // Turns a position in the window, as mouse events give it, into one on the canvas
    // (which may be outside it, on the black bars).
    void windowToCanvas(float windowX, float windowY, float& x, float& y) const;

    SDL_Window* window() const {
        return m_window;
    }
    SDL_Renderer* renderer() const {
        return m_renderer;
    }

 private:
    // Where the canvas goes in the window, in the window's pixels.
    SDL_FRect canvasRect() const;

    SDL_Window* m_window = nullptr;
    SDL_Renderer* m_renderer = nullptr;
    SDL_Texture* m_canvas = nullptr;
};
