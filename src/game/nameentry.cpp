/*
 * nameentry.cpp - Entering a name for the highscores, letter by letter.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "nameentry.h"

#include <algorithm>

namespace {
    // Everything a name can have, in the order the joystick goes through it.
    const std::u32string kLetters = U" ABCDEFGHIJKLMNOPQRSTUVWXYZ\u00C4\u00D6\u00DC0123456789+-.!";

    char32_t capital(char32_t letter) {
        const bool umlaut = letter == U'\u00E4' || letter == U'\u00F6' || letter == U'\u00FC';
        return (letter >= U'a' && letter <= U'z') || umlaut ? letter - 32 : letter;
    }

    // The letters of a UTF-8 text. Only as far as names need it: one and two bytes.
    std::u32string decode(const std::string& text) {
        std::u32string letters;
        for (size_t i = 0; i < text.size(); i++) {
            const auto byte = static_cast<unsigned char>(text[i]);
            if (byte < 0x80) {
                letters += static_cast<char32_t>(byte);
            } else if ((byte & 0xE0) == 0xC0 && i + 1 < text.size()) {
                letters += static_cast<char32_t>((byte & 0x1F) << 6 | (static_cast<unsigned char>(text[++i]) & 0x3F));
            }
        }
        return letters;
    }

    std::string trimmed(const std::u32string& letters) {
        const size_t first = letters.find_first_not_of(U' ');
        if (first == std::u32string::npos) {
            return {};
        }
        std::string text;
        for (size_t i = first; i <= letters.find_last_not_of(U' '); i++) {
            text += NameEntry::utf8(letters[i]);
        }
        return text;
    }
}

void NameEntry::open(const std::string& name) {
    m_letters = letters(clean(name));
    m_letters.resize(kLength, U' ');
    m_cursor = 0;
    m_untouched = true;
}

void NameEntry::change(int step) {
    const int count = static_cast<int>(kLetters.size());
    const int now = static_cast<int>(kLetters.find(m_letters[m_cursor]));
    m_letters[m_cursor] = kLetters[(now + step + count) % count];
    m_untouched = false;
}

void NameEntry::move(int step) {
    m_cursor = std::clamp(m_cursor + step, 0, kLength - 1);
    m_untouched = false;
}

bool NameEntry::type(char32_t letter) {
    letter = capital(letter);
    if (kLetters.find(letter) == std::u32string::npos) {
        return false;
    }
    if (m_untouched) {
        m_letters.assign(kLength, U' ');
    }
    m_letters[m_cursor] = letter;
    move(1);
    return true;
}

void NameEntry::erase() {
    if (m_untouched) {
        m_letters.assign(kLength, U' ');
        m_untouched = false;
        return;
    }
    if (m_cursor > 0 && (m_cursor < kLength - 1 || m_letters[m_cursor] == U' ')) {
        m_cursor--;
    }
    m_letters.erase(static_cast<size_t>(m_cursor), 1);
    m_letters += U' ';
}

std::string NameEntry::name() const {
    return trimmed(m_letters);
}

std::string NameEntry::clean(const std::string& text) {
    std::u32string kept;
    for (const char32_t letter : decode(text)) {
        const char32_t big = capital(letter);
        if (kLetters.find(big) != std::u32string::npos && (big != U' ' || !kept.empty()) &&
            kept.size() < static_cast<size_t>(kLength)) {
            kept += big;
        }
    }
    return trimmed(kept);
}

std::u32string NameEntry::letters(const std::string& name) {
    return decode(name);
}

std::string NameEntry::utf8(char32_t letter) {
    if (letter < 0x80) {
        return std::string(1, static_cast<char>(letter));
    }
    return {static_cast<char>(0xC0 | (letter >> 6)), static_cast<char>(0x80 | (letter & 0x3F))};
}
