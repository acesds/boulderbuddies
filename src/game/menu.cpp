/*
 * menu.cpp - Menu cursor handling and drawing.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "menu.h"

#include <cstring>
#include "text.h"
#include "video.h"

namespace {
    // Gap between an item's text and the cursor arrows beside it.
    constexpr int kArrowGap = 6 * kUiScale;

    // Gap between a tick and the text after it.

    // From the first line up to the middle of the scroll arrow above it, and from the
    // last line down to the middle of the one below.
    constexpr float kScrollArrowAbove = 6 * kUiScale;

    // The item under the cursor fades from the highlight colour to this one and back,
    // once every kFlashMs.
    constexpr Color kFlashDark = {150, 84, 32};
    constexpr Uint64 kFlashMs = 1400;
}

Color flashColor(Uint64 ms) {
    const float phase = static_cast<float>(ms % kFlashMs) / static_cast<float>(kFlashMs);
    const float dark = (1.0f - SDL_cosf(phase * 2.0f * SDL_PI_F)) / 2.0f;
    const auto mix = [dark](Uint8 from, Uint8 to) {
        return static_cast<Uint8>(static_cast<float>(from) + static_cast<float>(to - from) * dark);
    };
    return {mix(kUiHighlight.r, kFlashDark.r), mix(kUiHighlight.g, kFlashDark.g),
            mix(kUiHighlight.b, kFlashDark.b)};
}

void Menu::open(int itemCount, int cursor) {
    m_count = SDL_min(itemCount, kMaxItems);
    setCursor(cursor);
    for (int i = 0; i < kMaxItems; i++) {
        m_enabled[i] = i < m_count;
        m_adjustable[i] = false;
    }
}

void Menu::setEnabled(int item, bool enabled) {
    m_enabled[item] = enabled;
    if (!enabled && item == m_cursor) {
        for (int i = 1; i < m_count; i++) {
            const int next = (m_cursor + i) % m_count;
            if (m_enabled[next]) {
                setCursor(next);
                return;
            }
        }
    }
}

bool Menu::isEnabled(int item) const {
    return m_enabled[item];
}

void Menu::setAdjustable(int item, bool adjustable) {
    m_adjustable[item] = adjustable;
}

void Menu::setCursor(int item) {
    m_cursor = item;
    m_flashStart = SDL_GetTicks();  // a newly picked item starts out bright
}

void Menu::navigate(const MenuInput& input) {
    const int step = input.up ? -1 : (input.down ? 1 : 0);
    if (step == 0) {
        return;
    }

    // At most m_count steps, so a menu with every item disabled can't loop forever.
    int item = m_cursor;
    for (int i = 0; i < m_count; i++) {
        item = (item + step + m_count) % m_count;
        if (m_enabled[item]) {
            setCursor(item);
            return;
        }
    }
}

int Menu::firstVisible(int maxVisible) const {
    // Keep the cursor in the middle of the visible lines where possible.
    const int visible = SDL_min(m_count, maxVisible);
    return SDL_clamp(m_cursor - visible / 2, 0, m_count - visible);
}

int Menu::itemAt(float y, float top, int maxVisible) const {
    const float gap = kLineHeight - kGlyphSize;
    const int line = static_cast<int>(SDL_floorf((y - top + gap / 2) / kLineHeight));
    return line >= 0 && line < SDL_min(m_count, maxVisible) ? firstVisible(maxVisible) + line : -1;
}

void Menu::draw(SDL_Renderer* renderer, const char* const labels[], float top, int maxVisible) const {
    const float centerX = kLogicalWidth / 2.0f;

    const int visible = SDL_min(m_count, maxVisible);
    const int first = firstVisible(maxVisible);

    if (first > 0) {
        drawArrow(renderer, centerX, top - kScrollArrowAbove, ArrowDirection::Up, kUiDim);
    }
    if (first + visible < m_count) {
        const float lastLine = top + static_cast<float>(visible - 1) * kLineHeight;
        drawArrow(renderer, centerX, lastLine + kGlyphSize + kScrollArrowAbove, ArrowDirection::Down, kUiDim);
    }

    for (int line = 0; line < visible; line++) {
        const int i = first + line;
        const float y = top + static_cast<float>(line * kLineHeight);
        const float halfWidth = textWidth(labels[i]) / 2.0f;

        if (!m_enabled[i]) {
            drawText(renderer, centerX, y, labels[i], kUiDisabled, 1, Align::Center);
            continue;
        }

        if (i != m_cursor) {
            drawTextShadowed(renderer, centerX, y, labels[i], kUiText, 1, Align::Center);
            continue;
        }

        const Color color = flashColor(SDL_GetTicks() - m_flashStart);
        drawTextShadowed(renderer, centerX, y, labels[i], color, 1, Align::Center);

        const float arrowX = halfWidth + kArrowGap + kArrowDepth / 2.0f;
        const float arrowY = y + kGlyphSize / 2.0f;
        const ArrowDirection left = m_adjustable[i] ? ArrowDirection::Left : ArrowDirection::Right;
        const ArrowDirection right = m_adjustable[i] ? ArrowDirection::Right : ArrowDirection::Left;
        drawArrow(renderer, centerX - arrowX, arrowY, left, color);
        drawArrow(renderer, centerX + arrowX, arrowY, right, color);
    }
}
