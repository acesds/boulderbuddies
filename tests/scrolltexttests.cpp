/*
 * scrolltexttests.cpp - Tests for the cracktro's scroll text and its control character.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include <cmath>
#include "scrolltext.h"
#include "test.h"

namespace {
    std::string message(const ScrollText& scroll, size_t stop) {
        const ScrollText::Message& m = scroll.stops[stop];
        return scroll.text.substr(m.begin, m.end - m.begin);
    }

    bool near(float a, float b) {
        return std::fabs(a - b) < 0.01f;
    }
}  // namespace

TEST(scrollStopsAreNeverShown) {
    const ScrollText scroll = parseScrollText("@ONE@   TWO@@");
    CHECK(scroll.text == "ONE   TWO");
    CHECK(scroll.stops.size() == 3);  // nothing to stop for at the first; TWO twice as long
    CHECK(message(scroll, 0) == "ONE");
    CHECK(message(scroll, 1) == "TWO");
    CHECK(message(scroll, 2) == "TWO");
}

TEST(scrollStopFindsItsMessage) {
    const ScrollText scroll = parseScrollText("      HELLO THERE!      BIG NEWS!@      //      MORE  OF IT.      //@ END@");
    CHECK(scroll.stops.size() == 3);
    CHECK(message(scroll, 0) == "BIG NEWS!");
    CHECK(message(scroll, 1) == "MORE  OF IT.");
    CHECK(message(scroll, 2) == "END");
    CHECK(parseScrollText("NO STOPS // HERE").stops.empty());
}

TEST(scrollHoldsForThreeSecondsThenRunsOn) {
    const std::vector<float> stops = {200, 600};
    CHECK(near(scrollAt(0, stops, 1000, 100), 0));
    CHECK(near(scrollAt(1.9f, stops, 1000, 100), 190));
    CHECK(near(scrollAt(2.1f, stops, 1000, 100), 200));
    CHECK(near(scrollAt(4.9f, stops, 1000, 100), 200));
    CHECK(near(scrollAt(5.1f, stops, 1000, 100), 210));  // from exactly where it stopped
    CHECK(near(scrollAt(9.5f, stops, 1000, 100), 600));
    // Once round takes 10 seconds and the two stops; then all of it again.
    CHECK(near(scrollAt(16, stops, 1000, 100), 1000));
    CHECK(near(scrollAt(19, stops, 1000, 100), 1200));
    CHECK(near(scrollAt(3, {}, 1000, 100), 300));
}

TEST(scrollComesInFromTheRightForAnEarlyStop) {
    // The first message is too near the start of the text to be centred otherwise.
    const std::vector<float> stops = {-300};
    CHECK(near(scrollAt(1, stops, 1000, 100), -300));
    CHECK(near(scrollAt(4, stops, 1000, 100), -200));
    CHECK(near(scrollAt(13, stops, 1000, 100), 700));
}
