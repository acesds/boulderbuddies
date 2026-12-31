/*
 * highscorescreen.cpp - A level's highscore table, and entering a name in it.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "highscorescreen.h"

#include <cstdio>
#include "language.h"
#include "layout.h"
#include "menu.h"
#include "simconstants.h"
#include "text.h"

namespace {
    // Layout (logical pixels): the panel, and its columns.
    constexpr float kPanelWidth = 220 * kUiScale;
    constexpr float kPanelTop = 14 * kUiScale;
    constexpr float kPanelBottom = 228 * kUiScale;
    constexpr float kLeft = (kLogicalWidth - kPanelWidth) / 2.0f;
    constexpr float kHeadingY = kPanelTop + 8 * kUiScale;
    constexpr float kTitleY = kHeadingY + 13 * kUiScale;
    constexpr float kColumnsY = kTitleY + 17 * kUiScale;
    constexpr float kFirstRowY = kColumnsY + 14 * kUiScale;
    constexpr float kRowHeight = 14 * kUiScale;
    constexpr float kHelpY = kPanelBottom - 16 * kUiScale;
    constexpr float kPlaceRight = kLeft + 34 * kUiScale;
    constexpr float kNameLeft = kLeft + 42 * kUiScale;
    constexpr float kGemsRight = kLeft + 156 * kUiScale;
    constexpr float kTimeRight = kLeft + 198 * kUiScale;
    // Every letter of a name gets the same room, so none moves while one changes.
    constexpr float kLetterWidth = 9 * kUiScale;
    constexpr float kPageArrowInset = 14 * kUiScale;  // for browsing: from the panel's sides
    constexpr float kEntryArrow = 21;  // from the middle of a letter to the arrows' middle

    // A button pressed for the box before shouldn't confirm the name at once.
    constexpr Uint64 kConfirmDelayMs = 400;
}

void HighScoreScreen::open(const std::string& title, const std::vector<HighScore>& table, int newPlace) {
    m_pack.clear();
    m_title = title;
    m_table = table;
    m_newPlace = newPlace;
    m_entering = newPlace >= 0;
    m_changed = false;
    m_confirmed = false;
    m_openedAt = SDL_GetTicks();
    if (m_entering) {
        m_entry.open(name());
    }
}

void HighScoreScreen::openPage(const std::string& pack, const std::string& title,
                               const std::vector<HighScore>& table) {
    open(title, table, -1);
    m_pack = pack;
}

void HighScoreScreen::handleKey(const SDL_KeyboardEvent& key) {
    if (!m_entering) {
        return;
    }
    switch (key.key) {
        case SDLK_RETURN:
        case SDLK_KP_ENTER:
        case SDLK_ESCAPE:
            // Alt+Enter is the fullscreen shortcut. Esc keeps the name too: the run counts
            // either way.
            m_confirmed = m_confirmed || (!key.repeat && (key.mod & SDL_KMOD_ALT) == 0);
            break;
        case SDLK_BACKSPACE:
            m_entry.erase();
            m_changed = true;
            break;
        case SDLK_LEFT:
            m_entry.move(-1);
            m_changed = true;
            break;
        case SDLK_RIGHT:
            m_entry.move(1);
            m_changed = true;
            break;
        case SDLK_UP:
            m_entry.change(1);
            m_changed = true;
            break;
        case SDLK_DOWN:
            m_entry.change(-1);
            m_changed = true;
            break;
        default:
            // A key still held from the level doesn't type a row of letters.
            if (!key.repeat && (key.mod & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_GUI)) == 0 &&
                m_entry.type(static_cast<char32_t>(key.key))) {
                m_changed = true;
            }
            break;
    }
}

HighScoreScreen::Result HighScoreScreen::update(const MenuInput& menu, const MenuInput& joystick) {
    if (!m_entering) {
        return menu.select || menu.back || (m_newPlace < 0 && menu.left) ? Result::Closed : Result::Nothing;
    }

    if (joystick.up || joystick.down) {
        m_entry.change(joystick.up ? 1 : -1);
        m_changed = true;
    }
    if (joystick.left || joystick.right) {
        m_entry.move(joystick.right ? 1 : -1);
        m_changed = true;
    }
    const bool confirmed = (m_confirmed || joystick.select) && SDL_GetTicks() - m_openedAt >= kConfirmDelayMs;
    const bool changed = m_changed;
    m_confirmed = false;
    m_changed = false;
    if (confirmed) {
        m_entering = false;
        // Left empty, it stays the name it was.
        if (const std::string entered = m_entry.name(); !entered.empty()) {
            m_table[static_cast<size_t>(m_newPlace)].name = entered;
        }
        return Result::Named;
    }
    return changed ? Result::Changed : Result::Nothing;
}

void HighScoreScreen::drawName(SDL_Renderer* renderer, float x, float y, const std::string& name,
                               Color color) const {
    for (const char32_t letter : NameEntry::letters(name)) {
        drawText(renderer, x + kLetterWidth / 2.0f, y, NameEntry::utf8(letter).c_str(), color, 1, Align::Center);
        x += kLetterWidth;
    }
}

// The name being entered: the letter at the cursor flashes between two arrows, and empty
// ones show as a line.
void HighScoreScreen::drawEntry(SDL_Renderer* renderer, float x, float y) const {
    for (int i = 0; i < NameEntry::kLength; i++) {
        const char32_t letter = m_entry.letter(i);
        const bool here = i == m_entry.cursor();
        const Color color = here ? flashColor(SDL_GetTicks() - m_openedAt) : kUiHighlight;
        const float middle = x + kLetterWidth / 2.0f;
        const std::string text = letter == U' ' ? "_" : NameEntry::utf8(letter);
        drawText(renderer, middle, y, text.c_str(), letter == U' ' && !here ? kUiDim : color, 1, Align::Center);
        if (here) {
            const float centre = y + kGlyphSize / 2.0f;
            drawArrow(renderer, middle, centre - kEntryArrow, ArrowDirection::Up, color);
            drawArrow(renderer, middle, centre + kEntryArrow, ArrowDirection::Down, color);
        }
        x += kLetterWidth;
    }
}

void HighScoreScreen::render(SDL_Renderer* renderer) const {
    SDL_BlendMode blend = SDL_BLENDMODE_NONE;
    SDL_GetRenderDrawBlendMode(renderer, &blend);
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer, kUiBackground.r, kUiBackground.g, kUiBackground.b, 190);
    const SDL_FRect all = {0, 0, kLogicalWidth, kLogicalHeight};
    SDL_RenderFillRect(renderer, &all);
    SDL_SetRenderDrawBlendMode(renderer, blend);

    drawPanel(renderer, kLeft, kPanelTop, kPanelWidth, kPanelBottom - kPanelTop);
    const std::string heading = std::string(tr(Str::HighScores)) + (m_pack.empty() ? "" : ": " + m_pack);
    drawTextShadowed(renderer, kLogicalWidth / 2.0f, kHeadingY, heading.c_str(), kUiHighlight, 1, Align::Center);
    if (!m_pack.empty()) {
        // At the panel's edges, so they stay put from page to page.
        const float y = kTitleY + kGlyphSize / 2.0f;
        drawArrow(renderer, kLeft + kPageArrowInset, y, ArrowDirection::Left, kUiHighlight);
        drawArrow(renderer, kLeft + kPanelWidth - kPageArrowInset, y, ArrowDirection::Right, kUiHighlight);
    }
    drawText(renderer, kLogicalWidth / 2.0f, kTitleY, m_title.c_str(), kUiText, 1, Align::Center);
    drawText(renderer, kNameLeft, kColumnsY, tr(Str::ScoreName), kUiDim);
    drawText(renderer, kGemsRight, kColumnsY, tr(Str::ScoreGems), kUiDim, 1, Align::Right);
    drawText(renderer, kTimeRight, kColumnsY, tr(Str::ScoreTime), kUiDim, 1, Align::Right);

    for (int place = 0; place < HighScores::kPlaces; place++) {
        const float y = kFirstRowY + static_cast<float>(place) * kRowHeight;
        const bool taken = place < static_cast<int>(m_table.size());
        const bool isNew = place == m_newPlace;
        const Color color = !taken               ? kUiDisabled
                            : isNew && m_entering ? kUiHighlight
                            : isNew               ? flashColor(SDL_GetTicks() - m_openedAt)
                                                  : kUiText;
        char text[24];
        snprintf(text, sizeof(text), "%d.", place + 1);
        drawText(renderer, kPlaceRight, y, text, color, 1, Align::Right);
        if (!taken) {
            drawText(renderer, kNameLeft, y, "- - -", color);
            continue;
        }

        const HighScore& score = m_table[static_cast<size_t>(place)];
        if (isNew && m_entering) {
            drawEntry(renderer, kNameLeft, y);
        } else {
            drawName(renderer, kNameLeft, y, score.name, color);
        }
        snprintf(text, sizeof(text), "%d", score.gems);
        drawText(renderer, kGemsRight, y, text, color, 1, Align::Right);
        const int seconds = static_cast<int>(score.ticks / kTicksPerSecond);
        snprintf(text, sizeof(text), "%d:%02d", seconds / 60, seconds % 60);
        drawText(renderer, kTimeRight, y, text, color, 1, Align::Right);
    }

    const Str help = !m_pack.empty()   ? Str::BrowseScoresHelp
                     : m_entering      ? Str::NameHelp
                     : m_newPlace >= 0 ? Str::ContinueHelp
                                       : Str::MenuHelp;
    drawText(renderer, kLogicalWidth / 2.0f, kHelpY, tr(help), kUiDim, 1, Align::Center);
}
