/*
 * video.cpp - Window and renderer setup.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "video.h"

namespace {
    // The window may use this share of the screen's usable height (the area above the
    // taskbar). The rest leaves room for the title bar and borders.
    constexpr int kMaxScreenSharePercent = 90;

    // The largest scale, in steps of a half, at which the window still fits on the
    // primary display. Halves keep pixels even enough (1.5x is what 1080p needs).
    float pickWindowScale() {
        SDL_Rect usable;
        if (!SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable)) {
            SDL_Log("Cannot query display size, using a small window: %s", SDL_GetError());
            return 1.0f;
        }

        const float scaleX = static_cast<float>(usable.w * kMaxScreenSharePercent / 100) / kLogicalWidth;
        const float scaleY = static_cast<float>(usable.h * kMaxScreenSharePercent / 100) / kLogicalHeight;
        return SDL_max(0.5f, SDL_floorf(SDL_min(scaleX, scaleY) * 2.0f) / 2.0f);
    }
}

bool Video::init(const char* title, bool fullscreen) {
    const float scale = pickWindowScale();
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;
    if (fullscreen) {
        flags |= SDL_WINDOW_FULLSCREEN;
    }

    // The windowed size is set even when starting in fullscreen: it is the size the
    // window returns to when fullscreen is switched off.
    if (!SDL_CreateWindowAndRenderer(title, static_cast<int>(kLogicalWidth * scale),
                                     static_cast<int>(kLogicalHeight * scale), flags, &m_window, &m_renderer)) {
        SDL_Log("Cannot create window: %s", SDL_GetError());
        return false;
    }
    SDL_SetWindowPosition(m_window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);

    // Drawing goes to a canvas at the logical size first, so sprites are always drawn
    // 1:1 (never sampled between two neighbours on the sheet). The canvas is then
    // scaled in one go; "pixel art" scaling stays sharp but evens out the pixel sizes
    // at scales like 1.5x.
    m_canvas = SDL_CreateTexture(m_renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_TARGET, kLogicalWidth,
                                 kLogicalHeight);
    if (!m_canvas) {
        SDL_Log("Cannot create the canvas: %s", SDL_GetError());
        return false;
    }
    SDL_SetTextureScaleMode(m_canvas, SDL_SCALEMODE_PIXELART);

    // VSync is a nicety, not a requirement: the main loop's fixed timestep keeps the
    // simulation speed right either way.
    if (!SDL_SetRenderVSync(m_renderer, 1)) {
        SDL_Log("VSync not available: %s", SDL_GetError());
    }

    return true;
}

void Video::shutdown() {
    if (m_canvas) {
        SDL_DestroyTexture(m_canvas);
        m_canvas = nullptr;
    }
    if (m_renderer) {
        SDL_DestroyRenderer(m_renderer);
        m_renderer = nullptr;
    }

    if (m_window) {
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
    }
}

void Video::beginFrame() {
    SDL_SetRenderTarget(m_renderer, m_canvas);
    SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
    SDL_RenderClear(m_renderer);
}

void Video::endFrame() {
    SDL_SetRenderTarget(m_renderer, nullptr);
    SDL_SetRenderDrawColor(m_renderer, 0, 0, 0, SDL_ALPHA_OPAQUE);
    SDL_RenderClear(m_renderer);

    const SDL_FRect dest = canvasRect();
    SDL_RenderTexture(m_renderer, m_canvas, nullptr, &dest);
    SDL_RenderPresent(m_renderer);
}

SDL_FRect Video::canvasRect() const {
    int width = 0;
    int height = 0;
    SDL_GetRenderOutputSize(m_renderer, &width, &height);
    const float scale = SDL_min(static_cast<float>(width) / kLogicalWidth, static_cast<float>(height) / kLogicalHeight);
    const float w = SDL_floorf(kLogicalWidth * scale);
    const float h = SDL_floorf(kLogicalHeight * scale);
    return {SDL_floorf((static_cast<float>(width) - w) / 2), SDL_floorf((static_cast<float>(height) - h) / 2), w, h};
}

void Video::windowToCanvas(float windowX, float windowY, float& x, float& y) const {
    const float density = SDL_GetWindowPixelDensity(m_window);
    const SDL_FRect rect = canvasRect();
    if (rect.w <= 0 || rect.h <= 0) {
        return;  // minimized
    }
    x = (windowX * density - rect.x) * kLogicalWidth / rect.w;
    y = (windowY * density - rect.y) * kLogicalHeight / rect.h;
}

bool Video::isFullscreen() const {
    return (SDL_GetWindowFlags(m_window) & SDL_WINDOW_FULLSCREEN) != 0;
}

void Video::setFullscreen(bool fullscreen) {
    SDL_SetWindowFullscreen(m_window, fullscreen);
}
