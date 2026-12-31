/*
 * scrolltext.cpp - The cracktro's scroll text: where it stops, and how far it has run.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "scrolltext.h"
#include <algorithm>
#include <cmath>

namespace {
    constexpr std::string_view kGap = "   ";
    constexpr std::string_view kDivider = "//";
}  // namespace

ScrollText parseScrollText(std::string_view source) {
    ScrollText result;
    std::string& text = result.text;
    size_t last = 0;  // where the text after the '@' before starts
    for (const char c : source) {
        if (c != kScrollStop) {
            text += c;
            continue;
        }
        // Back over the gap and the divider between the message and the '@', if there are any.
        const std::string_view piece = std::string_view(text).substr(last);
        size_t end = piece.size();
        for (bool more = true; more;) {
            more = false;
            if (end > 0 && piece[end - 1] == ' ') {
                end--;
                more = true;
            } else if (end >= kDivider.size() && piece.substr(end - kDivider.size(), kDivider.size()) == kDivider) {
                end -= kDivider.size();
                more = true;
            }
        }
        if (end > 0) {
            const std::string_view upTo = piece.substr(0, end);
            size_t begin = 0;
            for (const std::string_view mark : {kGap, kDivider}) {
                if (const size_t at = upTo.rfind(mark); at != std::string_view::npos) {
                    begin = std::max(begin, at + mark.size());
                }
            }
            begin = piece.find_first_not_of(' ', begin);
            result.stops.push_back({last + begin, last + end});
        } else if (!result.stops.empty()) {
            result.stops.push_back(result.stops.back());  // twice in a row: twice as long
        }
        last = text.size();
    }
    return result;
}

float scrollAt(float seconds, const std::vector<float>& stops, float length, float speed) {
    const float start = stops.empty() ? 0.0f : std::min(0.0f, stops.front());
    const float round = length / speed + kScrollStopSeconds * static_cast<float>(stops.size());
    const float rounds = std::floor(seconds / round);
    float left = seconds - rounds * round;  // of this time round, after the stops so far
    const float from = start + rounds * length;
    for (const float stop : stops) {
        const float reached = (stop - start) / speed;
        if (left < reached) {
            break;
        }
        if (left < reached + kScrollStopSeconds) {
            return rounds * length + stop;
        }
        left -= kScrollStopSeconds;
    }
    return from + left * speed;
}
