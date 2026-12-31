/*
 * highscorescreen.h - A level's highscore table, and entering a name in it.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <SDL3/SDL.h>
#include <string>
#include <vector>
#include "highscores.h"
#include "inputmanager.h"
#include "nameentry.h"
#include "palette.h"

class HighScoreScreen {
 public:
    // Shows the table of the level called title. The run at newPlace flashes, and its name
    // can be changed first; -1 only shows the table.
    void open(const std::string& title, const std::vector<HighScore>& table, int newPlace);

    // Shows the table of one of many levels to browse through, with its pack's name.
    void openPage(const std::string& pack, const std::string& title, const std::vector<HighScore>& table);

    // While a name is being entered, the keyboard types: its keys come through handleKey(),
    // not as menu input.
    bool entering() const {
        return m_entering;
    }
    void handleKey(const SDL_KeyboardEvent& key);

    enum class Result {
        Nothing,
        Changed,  // a letter or the cursor
        Named,    // name() is what the player chose; the table stays on
        Closed,
    };

    // menu is from all controls, joystick from the joysticks alone. Call once per frame.
    Result update(const MenuInput& menu, const MenuInput& joystick);

    const std::string& name() const {
        return m_table[static_cast<size_t>(m_newPlace)].name;
    }

    // Draws the table over whatever is there, dimmed.
    void render(SDL_Renderer* renderer) const;

 private:
    void drawName(SDL_Renderer* renderer, float x, float y, const std::string& name, Color color) const;
    void drawEntry(SDL_Renderer* renderer, float x, float y) const;

    std::string m_pack;  // while browsing, else empty
    std::string m_title;
    std::vector<HighScore> m_table;
    int m_newPlace = -1;
    bool m_entering = false;
    NameEntry m_entry;
    bool m_changed = false;    // by a key, since the last update()
    bool m_confirmed = false;  // the same
    Uint64 m_openedAt = 0;     // SDL_GetTicks() time
};
