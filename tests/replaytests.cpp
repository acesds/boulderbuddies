/*
 * replaytests.cpp - Tests for recorded solutions: the text format and replaying.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include <string>
#include <vector>
#include "level.h"
#include "replay.h"
#include "test.h"

namespace {
    bool sameInput(const PlayerInput& a, const PlayerInput& b) {
        return a.up == b.up && a.down == b.down && a.left == b.left && a.right == b.right && a.action == b.action;
    }

    Level makeLevel(const char* text) {
        Level level;
        LevelError error;
        CHECK(parseLevel(text, level, error));
        return level;
    }
}

TEST(solutionCharactersMeanOneTickEach) {
    std::vector<PlayerInput> ticks;
    std::string error;
    CHECK(parseSolution(".udlrUDLR*", ticks, error));
    CHECK(ticks.size() == 10);
    CHECK(sameInput(ticks[0], {}));
    CHECK(sameInput(ticks[1], {.up = true}));
    CHECK(sameInput(ticks[4], {.right = true}));
    CHECK(sameInput(ticks[5], {.up = true, .action = true}));
    CHECK(sameInput(ticks[9], {.action = true}));
}

TEST(solutionRepeatCountsCommentsAndSpaces) {
    std::vector<PlayerInput> ticks;
    std::string error;
    CHECK(parseSolution("# a comment\n r4 d\t.12 # another\n\n*", ticks, error));
    CHECK(ticks.size() == 4 + 1 + 12 + 1);
    CHECK(sameInput(ticks[3], {.right = true}));
    CHECK(sameInput(ticks[4], {.down = true}));
    CHECK(sameInput(ticks[17], {.action = true}));
}

TEST(solutionWithAnUnknownCharacterIsAnError) {
    std::vector<PlayerInput> ticks;
    std::string error;
    CHECK(!parseSolution("r4\nrx", ticks, error));
    CHECK(error.find("line 2") != std::string::npos);
}

TEST(formattedSolutionReadsBackTheSame) {
    std::vector<PlayerInput> ticks;
    std::string error;
    CHECK(parseSolution("r40 d . . U * * . l", ticks, error));
    std::vector<PlayerInput> again;
    CHECK(parseSolution(formatSolution(ticks), again, error));
    CHECK(again.size() == ticks.size());
    for (size_t i = 0; i < ticks.size() && i < again.size(); i++) {
        CHECK(sameInput(ticks[i], again[i]));
    }
    CHECK(formatSolution(ticks).find("r40 d .2 U *2 . l") != std::string::npos);
}

TEST(solutionPathSwapsTheExtension) {
    CHECK(solutionPathFor("assets/levels/01-first-steps.txt") == "assets/levels/01-first-steps.solution");
    CHECK(solutionPathFor("a.b/level") == "a.b/level.solution");
}

TEST(runningASolutionFinishesTheLevel) {
    const Level level = makeLevel("name = T\nquota = 1\nmap:\n######\n#1.*X#\n######\n");
    std::vector<PlayerInput> ticks;
    std::string error;
    CHECK(parseSolution("r3", ticks, error));
    World world;
    CHECK(runSolution(level, ticks, world) == LevelResult::Complete);
    CHECK(world.tickCount() == 3);

    CHECK(parseSolution("r2", ticks, error));
    CHECK(runSolution(level, ticks, world) == LevelResult::Playing);
}
