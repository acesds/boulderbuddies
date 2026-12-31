/*
 * nameentry.h - Entering a name for the highscores, letter by letter.
 *
 * With a joystick: up/down changes the letter, left/right moves on. With a keyboard, the
 * name can just be typed. No SDL in here, so the tests can use it too.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <string>

class NameEntry {
 public:
    static constexpr int kLength = 8;  // letters

    // Starts with the given name (UTF-8), the cursor on its first letter.
    void open(const std::string& name);

    // The next (step 1) or previous (-1) letter at the cursor, round and round.
    void change(int step);

    // Moves the cursor, as far as the first and the last letter.
    void move(int step);

    // Puts a letter at the cursor and moves on. The first one typed replaces the whole
    // name it started with. Small letters become capitals; letters that names can't have
    // are ignored. Returns whether it was taken.
    bool type(char32_t letter);

    // Deletes the letter before the cursor, or the last one if the cursor is on it.
    void erase();

    int cursor() const {
        return m_cursor;
    }

    char32_t letter(int index) const {
        return m_letters[static_cast<size_t>(index)];
    }

    // The name as entered, without the spaces around it.
    std::string name() const;

    // What's left of any text as a name: letters a name can have, as many as fit.
    static std::string clean(const std::string& text);

    // The letters of a name, each as UTF-8, for drawing them one by one.
    static std::u32string letters(const std::string& name);
    static std::string utf8(char32_t letter);

 private:
    std::u32string m_letters = std::u32string(kLength, U' ');
    int m_cursor = 0;
    bool m_untouched = true;  // still the name it started with
};
