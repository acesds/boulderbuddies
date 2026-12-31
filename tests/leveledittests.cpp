/*
 * leveledittests.cpp - Tests for writing levels and for the level editor's changes to them.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include <string>
#include "level.h"
#include "leveledit.h"
#include "test.h"

namespace {
    bool sameMap(const Level& a, const Level& b) {
        return a.width == b.width && a.height == b.height && a.cells == b.cells && a.starts[0] == b.starts[0] &&
               a.starts[1] == b.starts[1];
    }

    // Reads the level back from its own text.
    Level reread(const Level& level) {
        Level again;
        LevelError error;
        CHECK(parseLevel(formatLevel(level), again, error));
        return again;
    }
}

TEST(newLevelIsPlayableOnceItHasGems) {
    Level level = newLevel();
    level.name = "New";
    std::vector<LevelProblem> problems = validateLevel(level);
    CHECK(problems.size() == 1 && problems[0].kind == LevelProblem::Kind::QuotaTooHigh);
    for (int x = 5; x < 15; x++) {
        CHECK(paintCell(level, x, 5, '*'));
    }
    CHECK(possibleGems(level) == 10);
    CHECK(validateLevel(level).empty());
}

TEST(writtenLevelReadsBackTheSame) {
    Level level = newLevel();
    level.name = "Höhle";
    level.nameDe = "Tiefe Höhle";
    level.hint = "Dig = good";
    level.hintDe = "Grab!";
    level.quota = 33;
    level.timeLimit = 90;
    level.seed = 7;
    level.mossMax = 30;
    level.mossDirtOnly = true;
    level.mossEachPatch = true;
    level.mossGrowSeconds = 5;
    level.dripSeconds = 4;
    level.crumbleSeconds = 3;
    level.prismSeconds = 0;
    level.lanternSeconds = 12;
    level.lanternRange = 6;
    level.dwarfAngerSeconds = 0;
    level.termitesSideways = true;
    const std::string tiles = " .#=%?:m;,$~Xo*dn@!rygbRYGBTFLNi";
    for (size_t i = 0; i < tiles.size(); i++) {
        paintCell(level, 1 + static_cast<int>(i % 20), 4 + static_cast<int>(i / 20), tiles[i]);
    }
    paintCell(level, 20, 12, '2');

    const Level again = reread(level);
    CHECK(sameMap(level, again));
    CHECK(again.name == level.name && again.nameDe == level.nameDe);
    CHECK(again.hint == level.hint && again.hintDe == level.hintDe);
    CHECK(again.quota == 33 && again.timeLimit == 90 && again.seed == 7);
    CHECK(again.mossMax == 30 && again.mossDirtOnly && !again.mossDripsOnly && again.mossEachPatch);
    CHECK(again.mossGrowSeconds == 5 && again.dripSeconds == 4 && again.crumbleSeconds == 3);
    CHECK(again.prismSeconds == 0);
    CHECK(again.lanternSeconds == 12 && again.lanternRange == 6);
    CHECK(again.dwarfAngerSeconds == 0);
    CHECK(again.termitesSideways);
    CHECK(formatLevel(again) == formatLevel(level));
}

TEST(surpriseWithEmptyCornersReadsBack) {
    // The value's outer spaces get trimmed in the file; the cells must survive that.
    for (int only = 0; only < kSurpriseSize * kSurpriseSize; only++) {
        Level level = newLevel();
        level.name = "Surprise";
        level.surprise[only / kSurpriseSize][only % kSurpriseSize] = {TileType::Diamond, 0};
        const Level again = reread(level);
        for (int i = 0; i < kSurpriseSize * kSurpriseSize; i++) {
            CHECK(again.surprise[i / kSurpriseSize][i % kSurpriseSize] ==
                  level.surprise[i / kSurpriseSize][i % kSurpriseSize]);
        }
    }
}

TEST(paintingKeepsBorderAndStarts) {
    Level level = newLevel();
    CHECK(!paintCell(level, 0, 5, ' '));
    CHECK(!paintCell(level, level.width - 1, 5, ' '));
    CHECK(!paintCell(level, -3, 500, ' '));
    CHECK(!paintCell(level, 2, 2, 'o'));  // Player 1's start
    CHECK(!paintCell(level, 3, 2, '1'));  // Player 2's start
    CHECK(paintCell(level, 6, 6, '1'));
    CHECK(charAt(level, 6, 6) == '1');
    CHECK(charAt(level, 2, 2) == ' ');
    CHECK(paintCell(level, 2, 2, 'o'));
    CHECK(!paintCell(level, 2, 2, 'o'));  // it's there already
}

TEST(resizingKeepsWhatFitsAndTheStarts) {
    Level level = newLevel();
    paintCell(level, 4, 4, 'd');
    paintCell(level, 29, 15, '1');
    paintCell(level, 30, 16, '2');

    const Level small = resizedLevel(level, kMinLevelWidth, kMinLevelHeight);
    CHECK(charAt(small, 4, 4) == 'd');
    CHECK(charAt(small, kMinLevelWidth - 1, 5) == '#');
    CHECK(!(small.starts[0] == small.starts[1]));
    for (const LevelProblem& problem : validateLevel(small)) {
        CHECK(problem.kind != LevelProblem::Kind::Other);  // border, starts and size are sound
    }

    const Level large = resizedLevel(level, 50, 40);
    CHECK(charAt(large, 31, 5) == '.');  // where the old border was
    CHECK(charAt(large, 49, 39) == '#');
    CHECK(large.starts[1] == (GridPos{30, 16}));
}

TEST(repairAddsMissingStarts) {
    Level level = newLevel();
    level.startCount[0] = level.startCount[1] = 0;
    level.starts[0] = level.starts[1] = {};
    level.cells[0] = {};
    repairLevel(level);
    CHECK(level.startCount[0] == 1 && level.startCount[1] == 1);
    CHECK(!(level.starts[0] == level.starts[1]));
    CHECK(charAt(level, 0, 0) == '#');
}

TEST(savingChangesOnlyWhatChanged) {
    const std::string map = "map:\r\n####################\r\n#12...............X#\r\n" + [] {
        std::string rows;
        for (int i = 0; i < 11; i++) {
            rows += "#..................#\r\n";
        }
        return rows;
    }() + "####################\r\n";
    const std::string original =
        "# About = this cave\r\n#  - a list\r\nquota = 5   # easy\r\nname  = Cave\r\nhint  = Dig\r\n"
        "moss_grow = spread\r\n\r\n" +
        map;
    Level level;
    LevelError error;
    CHECK(parseLevel(original, level, error));
    CHECK(formatLevel(level, original) == original);

    level.quota = 12;
    level.hint.clear();
    level.prismSeconds = 25;
    CHECK(formatLevel(level, original) ==
          "# About = this cave\r\n#  - a list\r\nquota = 12  # easy\r\nname  = Cave\r\n"
          "moss_grow = spread\r\nprism     = 25\r\n\r\n" +
              map);

    paintCell(level, 1, 2, 'o');
    Level again;
    CHECK(parseLevel(formatLevel(level, original), again, error));
    CHECK(sameMap(level, again) && again.quota == 12 && again.prismSeconds == 25 && again.hint.empty());
}
