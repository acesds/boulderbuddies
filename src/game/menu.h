/*
 * menu.h - A vertical list of menu items with a cursor.
 *
 * The menu only knows how many items there are, which are enabled and where the
 * cursor is. The labels come from the caller at draw time, so items can show live
 * values ("MUSIC < 70% >") without the menu having to know about them.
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
#include "text.h"

// The colour of whatever the cursor is on, ms after it got there: fades slowly from the
// highlight colour to a darker one and back.
Color flashColor(Uint64 ms);

class Menu {
 public:
    static constexpr int kMaxItems = 256;
    static constexpr float kLineHeight = 14 * kUiScale;  // from one item to the next

    // Resets the menu to itemCount enabled items with the cursor on the given item.
    void open(int itemCount, int cursor = 0);

    // A disabled item is greyed out and skipped by the cursor. If the cursor is on an
    // item that gets disabled, it moves on to the next enabled one.
    void setEnabled(int item, bool enabled);
    bool isEnabled(int item) const;

    // Marks an item whose value changes with left/right. Its cursor arrows point
    // outwards to show that; other items' arrows point at the text.
    void setAdjustable(int item, bool adjustable);

    // Moves the cursor on up/down, wrapping around and skipping disabled items.
    void navigate(const MenuInput& input);

    int cursor() const {
        return m_cursor;
    }

    void setCursor(int item);

    // The item whose line is at height y, for the mouse, or -1; top and maxVisible as
    // in draw().
    int itemAt(float y, float top, int maxVisible = kMaxItems) const;

    // Draws the items centred on the screen, one per line, starting at top. Longer
    // menus show maxVisible lines at a time, scrolled to keep the cursor in view.
    // The item under the cursor flashes slowly.
    void draw(SDL_Renderer* renderer, const char* const labels[], float top, int maxVisible = kMaxItems) const;

 private:
    // The first line showing when maxVisible fit.
    int firstVisible(int maxVisible) const;

    int m_count = 0;
    int m_cursor = 0;
    Uint64 m_flashStart = 0;  // when the cursor got to its item, in ms
    bool m_enabled[kMaxItems] = {};
    bool m_adjustable[kMaxItems] = {};
};
