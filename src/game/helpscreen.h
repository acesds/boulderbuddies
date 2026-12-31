/*
 * helpscreen.h - The help in the main menu and the pause menu: a few pages on what's
 * in the caves.
 *
 * Every entry is a tile or a monster with its picture, its name and a line or two on
 * what it does. The texts are in language.cpp.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <SDL3/SDL.h>
#include "inputmanager.h"
#include "tileset.h"

class HelpScreen {
 public:
    // Back to the first page.
    void open();

    // Turns the pages: left/right (or up/down) round and round, the action button on
    // to the next. False when it's done: on back, or the action button on the last page.
    bool update(const MenuInput& input);

    int page() const {
        return m_page;
    }

    // Draws the page over whatever is on the screen.
    void render(SDL_Renderer* renderer, const Tileset& tiles, const Tileset& enemies,
                const Tileset& anims) const;

 private:
    int m_page = 0;
};
