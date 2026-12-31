/*
 * leveltests.cpp - Tests for level parsing and validation.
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
#include "test.h"

namespace {
    constexpr const char* kHeader = "name = Test\nquota = 0\n";

    // A minimal valid map: 20 x 14, bedrock border, both starts and a lift.
    std::vector<std::string> validRows() {
        std::vector<std::string> rows;
        rows.push_back("####################");
        rows.push_back("#12...............X#");
        for (int i = 0; i < 11; i++) {
            rows.push_back("#..................#");
        }
        rows.push_back("####################");
        return rows;
    }

    std::string levelText(const std::vector<std::string>& rows, const std::string& header = kHeader) {
        std::string text = header + "map:\n";
        for (const std::string& row : rows) {
            text += row + "\n";
        }
        return text;
    }

    bool hasProblemContaining(const std::vector<LevelProblem>& problems, const char* text) {
        for (const LevelProblem& problem : problems) {
            if (problem.message.find(text) != std::string::npos) {
                return true;
            }
        }
        return false;
    }
}

TEST(validLevelParsesAndValidates) {
    Level level;
    LevelError error;
    CHECK(parseLevel(levelText(validRows()), level, error));
    CHECK(level.name == "Test");
    CHECK(level.width == 20);
    CHECK(level.height == 14);
    CHECK(level.mapFirstLine == 4);
    CHECK(level.starts[0] == (GridPos{1, 1}));
    CHECK(level.starts[1] == (GridPos{2, 1}));
    CHECK(level.at(1, 1).type == TileType::Empty);  // a start cell is empty cave
    CHECK(level.at(18, 1).type == TileType::Lift);
    CHECK(validateLevel(level).empty());
}

TEST(headerValuesAndCommentsAreRead) {
    const std::string header =
        "# A comment line\n"
        "name     = Deep Down   # trailing comment\n"
        "quota    = 12\n"
        "time     = 120\n"
        "seed     = 42\n"
        "moss_max = 30\n"
        "moss_grow = drip\n"
        "prism    = 15\n"
        "surprise = *.*/.d./* o\n";
    Level level;
    LevelError error;
    CHECK(parseLevel(levelText(validRows(), header), level, error));
    CHECK(level.name == "Deep Down");
    CHECK(level.quota == 12);
    CHECK(level.timeLimit == 120);
    CHECK(level.seed == 42);
    CHECK(level.mossDripsOnly);
    CHECK(level.mossMax == 30);
    CHECK(level.prismSeconds == 15);
    CHECK(level.surprise[0][0].type == TileType::Emerald);
    CHECK(level.surprise[1][1].type == TileType::Diamond);
    CHECK(level.surprise[2][1].type == TileType::Empty);
    CHECK(level.surprise[2][2].type == TileType::Boulder);
}

TEST(windowsLineEndingsAreAccepted) {
    std::string text = levelText(validRows());
    std::string crlf;
    for (char c : text) {
        if (c == '\n') {
            crlf += '\r';
        }
        crlf += c;
    }
    Level level;
    LevelError error;
    CHECK(parseLevel(crlf, level, error));
    CHECK(level.width == 20);
}

TEST(mossTimeSetsHowSlowlyMossGrows) {
    Level level;
    LevelError error;
    CHECK(parseLevel(levelText(validRows(), "name = A\nquota = 0\n"), level, error));
    CHECK(level.mossGrowSeconds == kMossGrowOneIn / kTicksPerSecond);
    CHECK(parseLevel(levelText(validRows(), "name = A\nquota = 0\nmoss_time = 60\n"), level, error));
    CHECK(level.mossGrowSeconds == 60);
    CHECK(parseLevel(levelText(validRows(), "name = A\nquota = 0\nmoss_time = 0\n"), level, error));
    CHECK(level.mossGrowSeconds == 0);  // a flood
    CHECK(!parseLevel(levelText(validRows(), "name = A\nquota = 0\nmoss_time = 1000\n"), level, error));
    CHECK(error.message.find("moss_time") != std::string::npos);
}

TEST(dripAndCrumbleTimesAreRead) {
    Level level;
    LevelError error;
    CHECK(parseLevel(levelText(validRows(), "name = A\nquota = 0\n"), level, error));
    CHECK(level.dripSeconds == kMossDripOneIn / kTicksPerSecond);
    CHECK(level.crumbleSeconds == kCrumbleOneIn / kTicksPerSecond);
    CHECK(parseLevel(levelText(validRows(), "name = A\nquota = 0\ndrip_time = 2\ncrumble_time = 3\n"), level, error));
    CHECK(level.dripSeconds == 2);
    CHECK(level.crumbleSeconds == 3);
    CHECK(parseLevel(levelText(validRows(), "name = A\nquota = 0\ndrip_time = 0\n"), level, error));
    CHECK(level.dripSeconds == 0);
    CHECK(!parseLevel(levelText(validRows(), "name = A\nquota = 0\ncrumble_time = 0\n"), level, error));
    CHECK(error.message.find("crumble_time") != std::string::npos);
}

TEST(aLevelCanHaveAHintForThePlayer) {
    Level level;
    LevelError error;
    CHECK(parseLevel(levelText(validRows(), "name = A\nhint = Push it, then run!\nquota = 0\n"), level, error));
    CHECK(level.hint == "Push it, then run!");
    CHECK(parseLevel(levelText(validRows(), "name = A\nquota = 0\n"), level, error));
    CHECK(level.hint.empty());
    const std::string tooLong(kMaxLevelHintLength + 1, 'a');
    CHECK(!parseLevel(levelText(validRows(), "name = A\nquota = 0\nhint = " + tooLong + "\n"), level, error));
    CHECK(error.message.find("hint") != std::string::npos);
}

TEST(aLevelCanHaveAGermanNameAndHint) {
    Level level;
    LevelError error;
    CHECK(parseLevel(levelText(validRows(), "name = A\nname_de = \xC3\x84\nhint = B\nhint_de = C\nquota = 0\n"), level, error));
    CHECK(level.name == "A");
    CHECK(level.nameDe == "\xC3\x84");
    CHECK(level.hint == "B");
    CHECK(level.hintDe == "C");

    // The limit is in characters, and an umlaut is one of them.
    std::string umlauts;
    for (int i = 0; i < kMaxLevelNameLength; i++) {
        umlauts += "\xC3\x84";
    }
    CHECK(parseLevel(levelText(validRows(), "name = A\nquota = 0\nname_de = " + umlauts + "\n"), level, error));
    CHECK(!parseLevel(levelText(validRows(), "name = A\nquota = 0\nname_de = " + umlauts + "a\n"), level, error));
    CHECK(error.message.find("name_de") != std::string::npos);
}

TEST(mossHardenMustBeAllOrEach) {
    Level level;
    LevelError error;
    CHECK(parseLevel(levelText(validRows(), "name = A\nquota = 0\n"), level, error));
    CHECK(!level.mossEachPatch);
    CHECK(parseLevel(levelText(validRows(), "name = A\nquota = 0\nmoss_harden = each\n"), level, error));
    CHECK(level.mossEachPatch);
    CHECK(!parseLevel(levelText(validRows(), "name = A\nquota = 0\nmoss_harden = some\n"), level, error));
    CHECK(error.message.find("moss_harden") != std::string::npos);
}

TEST(mossGrowMustBeSpreadDirtOrDrip) {
    Level level;
    LevelError error;
    CHECK(parseLevel(levelText(validRows(), "name = A\nquota = 0\nmoss_grow = spread\n"), level, error));
    CHECK(!level.mossDripsOnly);
    CHECK(!level.mossDirtOnly);
    CHECK(parseLevel(levelText(validRows(), "name = A\nquota = 0\nmoss_grow = dirt\n"), level, error));
    CHECK(!level.mossDripsOnly);
    CHECK(level.mossDirtOnly);
    CHECK(!parseLevel(levelText(validRows(), "name = A\nquota = 0\nmoss_grow = sideways\n"), level, error));
    CHECK(error.line == 3);
    CHECK(error.message.find("moss_grow") != std::string::npos);
}

TEST(parseErrorsNameTheLine) {
    Level level;
    LevelError error;

    CHECK(!parseLevel(levelText(validRows(), "quota = 0\n"), level, error));
    CHECK(error.message.find("name") != std::string::npos);

    CHECK(!parseLevel(levelText(validRows(), "name = A\nquota = 0\ncolour = red\n"), level, error));
    CHECK(error.line == 3);

    CHECK(!parseLevel(levelText(validRows(), "name = A\nquota = 1\nquota = 2\n"), level, error));
    CHECK(error.line == 3);

    CHECK(!parseLevel(levelText(validRows(), "name = A\nquota = lots\n"), level, error));
    CHECK(error.line == 2);

    std::vector<std::string> rows = validRows();
    rows[5][7] = 'Z';
    CHECK(!parseLevel(levelText(rows), level, error));
    CHECK(error.line == 3 + 1 + 5);  // header (2) + "map:" (1), then row index 5
    CHECK(error.message.find("column 8") != std::string::npos);

    rows = validRows();
    rows[3].pop_back();
    CHECK(!parseLevel(levelText(rows), level, error));
    CHECK(error.line == 3 + 1 + 3);

    CHECK(!parseLevel("name = A\nquota = 0\n", level, error));
    CHECK(error.message.find("map:") != std::string::npos);
}

TEST(everyMapCharacterRoundTrips) {
    const char* chars = " .#=%?:Om,$~Xo*dn@!rygbRYGBTFLN";
    for (const char* c = chars; *c; c++) {
        Cell cell;
        CHECK(cellFromChar(*c, cell));
        CHECK(charFromCell(cell) == *c);
    }

    Cell cell;
    CHECK(!cellFromChar('1', cell));  // player starts are not cells
    CHECK(!cellFromChar('Z', cell));
}

TEST(validationFindsBrokenLevels) {
    Level level;
    LevelError error;

    std::vector<std::string> rows = validRows();
    rows[6][0] = '.';
    CHECK(parseLevel(levelText(rows), level, error));
    CHECK(hasProblemContaining(validateLevel(level), "border"));

    rows = validRows();
    rows[1][2] = '.';  // no Player 2 start
    CHECK(parseLevel(levelText(rows), level, error));
    CHECK(hasProblemContaining(validateLevel(level), "Player 2"));

    rows = validRows();
    rows[5][5] = '1';  // two Player 1 starts
    CHECK(parseLevel(levelText(rows), level, error));
    CHECK(hasProblemContaining(validateLevel(level), "Player 1"));

    rows = validRows();
    rows[1][18] = '.';  // no lift
    CHECK(parseLevel(levelText(rows), level, error));
    CHECK(hasProblemContaining(validateLevel(level), "lift"));

    rows = validRows();
    for (int i = 0; i < 18; i++) {
        rows[12].insert(rows[12].begin() + 1, '.');
    }
    CHECK(parseLevel(levelText(rows), level, error) == false);  // ragged row is a parse error
}

TEST(quotaMustBeReachable) {
    std::vector<std::string> rows = validRows();
    rows[3][3] = '*';  // 1
    rows[3][4] = 'd';  // 3
    rows[3][5] = 'n';  // nut: 1

    Level level;
    LevelError error;
    CHECK(parseLevel(levelText(rows, "name = A\nquota = 5\n"), level, error));
    CHECK(validateLevel(level).empty());

    CHECK(parseLevel(levelText(rows, "name = A\nquota = 6\n"), level, error));
    CHECK(hasProblemContaining(validateLevel(level), "quota"));

    rows[4][4] = 'L';  // a Glimmerbug is worth 8 emeralds and a diamond
    CHECK(parseLevel(levelText(rows, "name = A\nquota = 16\n"), level, error));
    CHECK(validateLevel(level).empty());

    rows[4][5] = 'N';  // a Nibbler adds its surprise pattern
    CHECK(parseLevel(levelText(rows, "name = A\nquota = 19\nsurprise = ddd/.../...\n"), level, error));
    CHECK(hasProblemContaining(validateLevel(level), "quota") == false);
}

TEST(aPrismWallCanMakeDiamondsOfBouldersNutsAndEmeralds) {
    std::vector<std::string> rows = validRows();
    rows[3][3] = 'o';
    rows[3][4] = 'o';
    rows[3][5] = 'n';
    rows[3][6] = '*';  // with a prism wall, all four could become diamonds: 12

    Level level;
    LevelError error;
    CHECK(parseLevel(levelText(rows, "name = A\nquota = 12\n"), level, error));
    CHECK(hasProblemContaining(validateLevel(level), "quota"));  // no prism: 2

    rows[6][4] = '$';
    CHECK(parseLevel(levelText(rows, "name = A\nquota = 12\n"), level, error));
    CHECK(validateLevel(level).empty());
    CHECK(parseLevel(levelText(rows, "name = A\nquota = 13\n"), level, error));
    CHECK(hasProblemContaining(validateLevel(level), "quota"));
}

TEST(aCrumbleWallOverAPrismWallMakesDiamondsWithoutEnd) {
    std::vector<std::string> rows = validRows();
    rows[3][3] = '%';
    rows[6][3] = '$';

    Level level;
    LevelError error;
    CHECK(parseLevel(levelText(rows, "name = A\nquota = 500\n"), level, error));
    CHECK(validateLevel(level).empty());

    rows[6][3] = '.';  // a crumble wall alone makes boulders, not gems
    CHECK(parseLevel(levelText(rows, "name = A\nquota = 500\n"), level, error));
    CHECK(hasProblemContaining(validateLevel(level), "quota"));
}

TEST(lavaPoolsNeedBedrockRoundThem) {
    std::vector<std::string> rows = validRows();
    rows[12].replace(5, 4, "#~~#");  // set in bedrock (the border is below it): fine
    Level level;
    LevelError error;
    CHECK(parseLevel(levelText(rows), level, error));
    CHECK(levelWarnings(level).empty());

    rows[11].replace(10, 2, "~~");  // nothing to hold it: one warning for the row
    CHECK(parseLevel(levelText(rows), level, error));
    CHECK(validateLevel(level).empty());  // only a warning: it still plays
    const std::vector<LevelProblem> warnings = levelWarnings(level);
    CHECK(warnings.size() == 1);
    CHECK(hasProblemContaining(warnings, "needs bedrock"));
    CHECK(warnings[0].x == 10);
}

TEST(levelSizeIsLimited) {
    std::vector<std::string> rows = validRows();
    rows.pop_back();
    rows.pop_back();
    rows.push_back("####################");  // 20 x 13: one row too short

    Level level;
    LevelError error;
    CHECK(parseLevel(levelText(rows), level, error));
    CHECK(hasProblemContaining(validateLevel(level), "levels must be"));
}

TEST(levelsCanBeLarge) {
    // A cave far bigger than the screen, 200 x 150, is fine.
    std::vector<std::string> rows(150, "#" + std::string(198, '.') + "#");
    rows.front() = rows.back() = std::string(200, '#');
    rows[1].replace(1, 3, "12X");
    Level level;
    LevelError error;
    CHECK(parseLevel(levelText(rows, "name = Big\nquota = 0\n"), level, error));
    CHECK(level.width == 200 && level.height == 150);
    CHECK(validateLevel(level).empty());
}
