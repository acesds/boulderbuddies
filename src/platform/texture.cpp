/*
 * texture.cpp - Texture loading.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "texture.h"

#include <cstdio>

SDL_Texture* loadTexture(SDL_Renderer* renderer, const char* path) {
    char fullPath[512];
    snprintf(fullPath, sizeof(fullPath), "%s%s", SDL_GetBasePath(), path);

    // SDL 3.4's built-in PNG loader is all we need for pixel art, so no SDL3_image.
    SDL_Surface* surface = SDL_LoadPNG(fullPath);
    if (!surface) {
        SDL_Log("Cannot load image '%s': %s", fullPath, SDL_GetError());
        return nullptr;
    }

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_DestroySurface(surface);
    if (!texture) {
        SDL_Log("Cannot create texture for '%s': %s", fullPath, SDL_GetError());
        return nullptr;
    }

    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
    return texture;
}
