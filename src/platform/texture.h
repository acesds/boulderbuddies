/*
 * texture.h - Loading images from the game's assets into GPU textures.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <SDL3/SDL.h>

// Loads a PNG (path relative to the game folder) as a texture with nearest-neighbour
// scaling, so pixel art stays crisp. Logs and returns nullptr on failure.
SDL_Texture* loadTexture(SDL_Renderer* renderer, const char* path);
