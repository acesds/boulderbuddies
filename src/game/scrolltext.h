/*
 * scrolltext.h - The cracktro's scroll text: where it stops, and how far it has run.
 *
 * '@' in the text is a control character, never shown: once the message in front of it
 * is in the middle of the screen, the scroller stops for three seconds, then runs on from
 * right there. A message goes back to a gap of three spaces or more, a "//", or the '@'
 * before.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

constexpr char kScrollStop = '@';
constexpr float kScrollStopSeconds = 3.0f;

struct ScrollText {
    struct Message {
        size_t begin;  // in text
        size_t end;    // one past its last letter
    };
    std::string text;            // without the control characters
    std::vector<Message> stops;  // the messages it stops for, in order
};

ScrollText parseScrollText(std::string_view source);

// How far the text has run after so many seconds, in pixels: that's the place in the text
// at the left edge of the screen. stops: where it holds still, in rising order. The text
// repeats every length pixels, so the result keeps growing. It starts at 0, or below
// (the text comes in from the right) if the first stop needs that.
float scrollAt(float seconds, const std::vector<float>& stops, float length, float speed);
