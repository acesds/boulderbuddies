/*
 * tileanim.cpp - Timing of the object and terrain animations.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "tileanim.h"

#include <SDL3/SDL.h>

namespace {

    constexpr int kTwinkleFrames = 4;
    constexpr uint64_t kTwinkleFrameMs = 80;
    constexpr uint64_t kTwinkleEveryMs = 2200;  // each gem glints about this often
    constexpr uint64_t kPrismGlintEveryMs = 1300;
    constexpr uint64_t kOpalGlintEveryMs = 900;
    constexpr int kOpalFrames = 32;  // over four rows of the sheet
    constexpr int kOpalFramesPerRow = 8;
    constexpr uint64_t kOpalFrameMs = 100;  // once round in 3.2 seconds

    constexpr uint64_t kLavaFrameMs = 340;
    constexpr uint64_t kLavaWaveFrameMs = 220;
    constexpr uint64_t kBubbleFrameMs = 90;
    constexpr uint64_t kBubbleEveryFrames = 80;  // each cell bubbles about this often

    constexpr int kSprinkleFrames = 8;
    constexpr uint64_t kSprinkleFrameMs = 90;

    constexpr uint64_t kGlowmossPulseMs = 2000;
    constexpr float kGlowmossDimmest = 0.82f;

    // A number that differs from cell to cell but is the same every time for one cell.
    uint64_t cellHash(int x, int y) {
        uint32_t h = static_cast<uint32_t>(x) * 73856093u ^ static_cast<uint32_t>(y) * 19349663u;
        h ^= h >> 13;
        h *= 0x5bd1e995u;
        h ^= h >> 15;
        return h;
    }

}  // namespace

int tileAnimFrame(TileAnim anim, int x, int y, uint64_t ms) {
    switch (anim) {
        case TileAnim::Twinkle:
            return twinkleFrame(x, y, ms);
        case TileAnim::Sprinkle:
            return static_cast<int>((ms / kSprinkleFrameMs + cellHash(x, y)) % kSprinkleFrames);
        case TileAnim::GooPool:
            return static_cast<int>(ms / kLavaFrameMs % kLavaFrames);  // slow and heavy
        case TileAnim::LavaSurface:
            return static_cast<int>(ms / kLavaWaveFrameMs % kLavaFrames);
        case TileAnim::PrismWall:
            return static_cast<int>(ms / 120 % 8);
        case TileAnim::Lift:
            return static_cast<int>(ms / 110 % 4);
        case TileAnim::Bomb:
            return static_cast<int>(ms / 80 % 4);
        case TileAnim::Lantern:
            return static_cast<int>(ms / 160 % 4);
        case TileAnim::SandRipple:
            return static_cast<int>(ms / 150 % 4);
        case TileAnim::Drop:
            return static_cast<int>(ms / 90 % 4);  // the falling wobble; the hanging one is the next 4
        default:
            return 0;  // one-shot effects: the play screen times those
    }
    return 0;
}

int lavaPoolRow(int x, int y) {
    const int cell = y % kLavaPoolCells * kLavaPoolCells + x % kLavaPoolCells;
    if (cell == 0) {
        return static_cast<int>(TileAnim::GooPool);
    }
    return cell < 4 ? static_cast<int>(TileAnim::GooPoolCell1) + cell - 1
                    : static_cast<int>(TileAnim::GooPoolCell4) + cell - 4;
}

int lavaBubbleFrame(int x, int y, uint64_t ms, TileAnim& anim) {
    const uint64_t frame = ms / kBubbleFrameMs + cellHash(x, y) % kBubbleEveryFrames;
    // Another kind each time round, and different from cell to cell.
    anim = cellHash(x + static_cast<int>(frame / kBubbleEveryFrames), y) % 3 == 0 ? TileAnim::LavaHop : TileAnim::LavaBubble;
    const uint64_t at = frame % kBubbleEveryFrames;
    return at < kLavaFrames ? static_cast<int>(at) : -1;
}

int twinkleFrame(int x, int y, uint64_t ms) {
    const uint64_t at = (ms + cellHash(x, y)) % kTwinkleEveryMs;
    const uint64_t frame = at / kTwinkleFrameMs;
    return frame < kTwinkleFrames ? static_cast<int>(frame) : -1;
}

int prismGlint(int x, int y, int k, uint64_t ms, float& dx, float& dy) {
    const uint64_t at = ms + cellHash(x * kPrismGlints + k, y);
    const uint64_t place = cellHash(static_cast<int>(at / kPrismGlintEveryMs % 1024) * kPrismGlints + k, x + y * 256);
    dx = static_cast<float>(place % 29) - 14.0f;
    dy = static_cast<float>(place / 29 % 29) - 14.0f;
    const uint64_t frame = at % kPrismGlintEveryMs / kTwinkleFrameMs;
    return frame < kTwinkleFrames ? static_cast<int>(frame) : -1;
}

int opalGlint(int x, int y, int k, uint64_t ms, float& dx, float& dy) {
    const uint64_t at = ms + cellHash(x * kOpalGlints + k, y) + static_cast<uint64_t>(k) * kOpalGlintEveryMs / kOpalGlints;
    const uint64_t place = cellHash(static_cast<int>(at / kOpalGlintEveryMs % 1024) * kOpalGlints + k, x + y * 256);
    const float angle = static_cast<float>(place % 360) * SDL_PI_F / 180.0f;
    const float reach = 4.0f + static_cast<float>(place / 360 % 10);
    dx = SDL_roundf(SDL_cosf(angle) * reach);
    dy = SDL_roundf(SDL_sinf(angle) * reach) + 1;
    const uint64_t frame = at % kOpalGlintEveryMs / kTwinkleFrameMs;
    return frame < kTwinkleFrames ? static_cast<int>(frame) : -1;
}

void drawStarOpal(SDL_Renderer* renderer, const Tileset& anims, int x, int y, uint64_t ms, float sx, float sy,
                  double angle) {
    // One frame per cell only: an opal that falls or rolls changes cells without a jump.
    const int frame = static_cast<int>((ms / kOpalFrameMs + static_cast<uint64_t>(x + y)) % kOpalFrames);
    anims.drawCell(renderer, frame % kOpalFramesPerRow, static_cast<int>(TileAnim::StarOpal) + frame / kOpalFramesPerRow,
                   sx, sy, false, angle);
}

bool twinkleOffset(TileType type, float& dx, float& dy) {
    // The same spots as the shine on each sprite (see the generator).
    switch (type) {
        case TileType::Emerald:
            dx = 17 - 24;
            dy = 11 - 24;
            return true;
        case TileType::Diamond:
            dx = 15 - 24;
            dy = 12 - 24;
            return true;
        case TileType::Key:
            dx = 10 - 24;
            dy = 17 - 24;
            return true;
        default:
            return false;
    }
}

float glowmossBrightness(uint64_t ms) {
    const float wave =
        0.5f + 0.5f * SDL_sinf(static_cast<float>(ms % kGlowmossPulseMs) / kGlowmossPulseMs * 2.0f * SDL_PI_F);
    return kGlowmossDimmest + (1.0f - kGlowmossDimmest) * wave;
}
