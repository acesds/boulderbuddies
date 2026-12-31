/*
 * menucave.cpp - The cave chamber behind the menus.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "menucave.h"

#include <cmath>

#include "layout.h"
#include "tileanim.h"
#include "world.h"

namespace {

    // The chamber, one character a cell: # rock (dirt), e an emerald in
    // the rock, m glowmoss, L a lit lantern (in the open, against the wall), space
    // open cave. 27 cells across, centred (the outer ones are partly off screen),
    // 15 down; the last row is the floor the buddies walk on. Rows 11 to 13 stay
    // open all the way across for the scenes; the moss under the walls in row 10 is
    // where the drip dodge's drops hang (columns 2, 3, 20 and 24).
    constexpr int kColumns = 27;
    constexpr int kRows = 15;
    constexpr const char* kMap[kRows] = {
        "###########################",
        "##e####             ####e##",
        "######L             L######",
        "##e##                 #####",
        "####                   ####",
        "###                     ###",
        "#e#                     ###",
        "###                     #e#",
        "###                     ###",
        "####                   ####",
        "##mm                m###m##",
        "                           ",
        "                           ",
        "                           ",
        "###########################",
    };
    constexpr float kLeft = (kLogicalWidth - kColumns * kTileSize) / 2.0f;

    // How bright the rock and the open cave are drawn, and the gems in it.
    constexpr float kRockBrightness = 0.5f;
    constexpr float kGemBrightness = 0.85f;

    constexpr int kSideDx[] = {0, 1, 0, -1};  // top, right, bottom, left
    constexpr int kSideDy[] = {-1, 0, 1, 0};

    char at(int x, int y) {
        if (x < 0 || x >= kColumns || y < 0 || y >= kRows) {
            return '#';
        }
        return kMap[y][x];
    }

    bool open(int x, int y) {
        const char c = at(x, y);
        return c == ' ' || c == 'L';
    }

    // What's at (x, y), as the edges of the terrain next to it see it: open cave,
    // moss, or dirt (everything else); nothing outside the map.
    Surround surround(int x, int y) {
        if (x < 0 || x >= kColumns || y < 0 || y >= kRows) {
            return {};
        }
        if (open(x, y)) {
            return {TileType::Empty, true};
        }
        return {at(x, y) == 'm' ? TileType::Glowmoss : TileType::Dirt, false};
    }

    void drawWhole(SDL_Renderer* renderer, const Tileset& tiles, Sprite sprite, float sx, float sy, float brightness) {
        tiles.drawPart(renderer, sprite, sx, sy, {0, 0, kTileSize, kTileSize}, brightness);
    }

    // --- Dust ------------------------------------------------------------------

    // The lanterns' flames (cells (6, 2) and (20, 2) of the map): the dust catches
    // their light. And the light's colour.
    constexpr float kLanternX[] = {kLeft + 6 * kTileSize + kTileSize / 2.0f, kLeft + 20 * kTileSize + kTileSize / 2.0f};
    constexpr float kLanternY = 2 * kTileSize + kTileSize / 2.0f;
    constexpr float kLightRadius = 276.0f;  // how far from a lantern a mote still catches its light
    constexpr Uint8 kLightR = 255, kLightG = 186, kLightB = 104;

    // Each mote drifts up at its own pace, swaying sideways, and comes round again
    // from the bottom. Where it is follows from the clock alone.
    constexpr int kMotes = 18;
    constexpr float kMoteSize = 2.0f;

    float hash(int i, int salt) {
        Uint32 h = static_cast<Uint32>(i) * 2654435761u ^ static_cast<Uint32>(salt) * 40503u;
        h ^= h >> 13;
        h *= 0x5bd1e995u;
        h ^= h >> 15;
        return static_cast<float>(h % 10000u) / 10000.0f;  // 0..1
    }

    void drawDust(SDL_Renderer* renderer, uint64_t ms) {
        const float t = static_cast<float>(ms) / 1000.0f;
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_ADD);
        for (int i = 0; i < kMotes; i++) {
            const float speed = 8.0f + 14.0f * hash(i, 1);  // pixels a second, upwards
            const float baseX = kLogicalWidth * hash(i, 2);
            const float rise = static_cast<float>(kLogicalHeight) + 40.0f;
            const float y = rise - std::fmod(t * speed + rise * hash(i, 3), rise) - 20.0f;
            const float x = baseX + 24.0f * std::sin(t * (0.3f + 0.4f * hash(i, 4)) + 6.28f * hash(i, 5));
            // Faint in the dark, bright in the lanterns' light.
            float light = 0.0f;
            for (float lx : kLanternX) {
                const float d = std::hypot(x - lx, y - kLanternY) / kLightRadius;
                light = SDL_max(light, 1.0f - SDL_min(1.0f, d));
            }
            const float a = 0.18f + 0.7f * light * light;
            SDL_SetRenderDrawColor(renderer, kLightR, kLightG, kLightB, static_cast<Uint8>(255.0f * a));
            const SDL_FRect mote = {std::floor(x), std::floor(y), kMoteSize, kMoteSize};
            SDL_RenderFillRect(renderer, &mote);
        }
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    }

}  // namespace

void drawMenuCave(SDL_Renderer* renderer, const Tileset& tiles, const Tileset& anims, uint64_t ms) {

    const float pulse = glowmossBrightness(ms);
    for (int y = 0; y < kRows; y++) {
        for (int x = 0; x < kColumns; x++) {
            const float sx = kLeft + static_cast<float>(x * kTileSize);
            const float sy = static_cast<float>(y * kTileSize);
            const char c = at(x, y);
            if (open(x, y)) {
                drawWhole(renderer, tiles, terrainVariant(Sprite::Empty, x, y), sx, sy, kRockBrightness);
                continue;  // a lantern comes after the light, which would wash it out
            }
            // Moss or dirt, with the edges and corners a level gives them (see
            // edgeToward and edgeCorner).
            const bool moss = c == 'm';
            const float brightness = moss ? kRockBrightness * pulse : kRockBrightness;
            drawWhole(renderer, tiles, moss ? Sprite::Glowmoss : terrainVariant(Sprite::Dirt, x, y), sx, sy, brightness);
            Surround around[3][3];
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    around[dy + 1][dx + 1] = surround(x + dx, y + dy);
                }
            }
            Sprite edges[4];
            for (int side = 0; side < 4; side++) {
                edges[side] = edgeToward(around[1][1].type, around[1 + kSideDy[side]][1 + kSideDx[side]]);
            }
            for (int side = 0; side < 4 && moss; side++) {  // the moss's rims first
                if (edges[side] != Sprite::Empty) {
                    drawWhole(renderer, tiles, raggedEdge(Sprite::MossRimTop, side, x, y), sx, sy, brightness);
                }
            }
            for (int side = 0; side < 4; side++) {
                if (edges[side] != Sprite::Empty) {
                    drawWhole(renderer, tiles, raggedEdge(edges[side], side, x, y), sx, sy, kRockBrightness);
                }
            }
            for (int corner = 0; corner < 4; corner++) {
                const EdgeCorner round = edgeCorner(around, corner);
                if (round.set == Sprite::Empty) {
                    continue;
                }
                if (moss) {
                    drawWhole(renderer, tiles, cornerPiece(Sprite::MossRimTop, round.inner, corner), sx, sy, brightness);
                }
                drawWhole(renderer, tiles, cornerPiece(round.set, round.inner, corner), sx, sy, kRockBrightness);
            }
            if (c == 'e') {
                drawWhole(renderer, tiles, Sprite::Emerald, sx, sy, kGemBrightness);
                float glintX = 0;
                float glintY = 0;
                const int glint = twinkleFrame(x, y, ms);
                if (anims.loaded() && glint >= 0 && twinkleOffset(TileType::Emerald, glintX, glintY)) {
                    anims.drawCell(renderer, glint, static_cast<int>(TileAnim::Twinkle), sx + glintX, sy + glintY);
                }
            }
        }
    }

    for (int y = 0; y < kRows && anims.loaded(); y++) {
        for (int x = 0; x < kColumns; x++) {
            if (at(x, y) == 'L') {
                anims.drawCell(renderer, tileAnimFrame(TileAnim::Lantern, x, y, ms), static_cast<int>(TileAnim::Lantern),
                               kLeft + static_cast<float>(x * kTileSize), static_cast<float>(y * kTileSize));
            }
        }
    }
    drawDust(renderer, ms);
}

void drawTitleSparkles(SDL_Renderer* renderer, const Tileset& anims, const SDL_FRect& title, uint64_t ms) {
    if (!anims.loaded()) {
        return;
    }
    // A few slots, each with its own rhythm: every period, a slot may glint once
    // (the gem glint, played through), somewhere new. Like the dust, it all follows
    // from the clock.
    constexpr int kSlots = 3;
    constexpr uint64_t kGlintMs = 480;
    constexpr int kGlintFrames = 4;
    constexpr float kChance = 0.7f;  // that a slot glints in a period
    for (int slot = 0; slot < kSlots; slot++) {
        const uint64_t period = 1100 + 370 * static_cast<uint64_t>(slot);
        const uint64_t shifted = ms + 513 * static_cast<uint64_t>(slot);
        const int cycle = static_cast<int>(shifted / period);
        const uint64_t into = shifted % period;
        const int seed = cycle * kSlots + slot;
        if (into >= kGlintMs || hash(seed, 11) >= kChance) {
            continue;
        }
        // Where on the edge: mostly along the top or bottom, sometimes an end.
        float x = 0.0f;
        float y = 0.0f;
        const float along = hash(seed, 12);
        const float side = hash(seed, 13);
        if (side < 0.45f) {
            x = title.x + along * title.w;
            y = title.y;
        } else if (side < 0.85f) {
            x = title.x + along * title.w;
            y = title.y + title.h;
        } else {
            x = side < 0.925f ? title.x : title.x + title.w;
            y = title.y + along * title.h;
        }
        const int frame = static_cast<int>(into * kGlintFrames / kGlintMs);
        anims.drawCell(renderer, frame, static_cast<int>(TileAnim::Twinkle), std::floor(x - kTileSize / 2.0f),
                       std::floor(y - kTileSize / 2.0f));
    }
}
