/*
 * highscoretests.cpp - Tests for the highscore tables, highscores.dat and entering names.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include <cstdio>
#include <filesystem>
#include <string>
#include "highscores.h"
#include "nameentry.h"
#include "test.h"
#include "textfile.h"

TEST(highscoresSortByGemsThenTime) {
    HighScores scores;
    CHECK(scores.find("00-a", "one.txt").empty());
    CHECK(scores.add("00-a", "one.txt", {150, 900, "B"}) == 0);
    CHECK(scores.add("00-a", "one.txt", {177, 1350, "A"}) == 0);
    CHECK(scores.add("00-a", "one.txt", {150, 1000, "D"}) == 2);
    CHECK(scores.add("00-a", "one.txt", {150, 900, "C"}) == 2);  // the earlier one stays ahead
    std::string order;
    for (const HighScore& score : scores.find("00-a", "one.txt")) {
        order += score.name;
    }
    CHECK(order == "ABCD");
    CHECK(scores.find("01-b", "one.txt").empty());
}

TEST(highscoresKeepTheBestTen) {
    HighScores scores;
    for (int i = 0; i < HighScores::kPlaces; i++) {
        CHECK(scores.add("00-a", "one.txt", {100 - i, 600, "A"}) == i);
    }
    CHECK(scores.add("00-a", "one.txt", {91, 600, "B"}) == -1);  // as good as the last
    CHECK(scores.add("00-a", "one.txt", {91, 599, "B"}) == HighScores::kPlaces - 1);
    CHECK(scores.find("00-a", "one.txt").size() == HighScores::kPlaces);
    CHECK(scores.find("00-a", "one.txt").back().name == "B");
}

TEST(highscoresCanBeRenamed) {
    HighScores scores;
    scores.add("00-a", "one.txt", {10, 600, "A"});
    scores.rename("00-a", "one.txt", 0, "B");
    scores.rename("00-a", "one.txt", 1, "C");
    scores.rename("00-a", "two.txt", 0, "C");
    CHECK(scores.find("00-a", "one.txt")[0].name == "B");
    CHECK(scores.find("00-a", "two.txt").empty());
}

TEST(highscoresSurviveTheFile) {
    HighScores scores;
    scores.add("00-a", "one.txt", {20, 600, "J\u00DCRGEN X"});
    scores.add("00-a", "one.txt", {20, 600, "FRANKA"});
    scores.add("mylevels", "01-my own cave.txt", {0, 7, "F+T"});
    const std::string path = (std::filesystem::temp_directory_path() / "bb_highscoretest.dat").string();
    CHECK(scores.save(path));
    HighScores copy;
    CHECK(copy.load(path));
    std::filesystem::remove(path);
    CHECK(copy.format() == scores.format());
    CHECK(copy.find("mylevels", "01-my own cave.txt").size() == 1);
    CHECK(copy.load(path) && copy.find("00-a", "one.txt").empty());  // no file, no scores
}

TEST(highscoresFileIsScrambled) {
    HighScores scores;
    scores.add("00-a", "one.txt", {20, 600, "FRANKA"});
    const std::string path = (std::filesystem::temp_directory_path() / "bb_highscorescrambled.dat").string();
    CHECK(scores.save(path));
    std::string data;
    CHECK(readTextFile(path, data));
    CHECK(data.find("FRANKA") == std::string::npos && data.find("one.txt") == std::string::npos);

    // One from before, in plain text, still works.
    CHECK(replaceTextFile(path, scores.format()));
    HighScores copy;
    CHECK(copy.load(path) && copy.format() == scores.format());

    // Cut short, it's nonsense at worst.
    CHECK(replaceTextFile(path, data.substr(0, data.size() - 9)));
    CHECK(copy.load(path) && copy.find("00-a", "one.txt").empty());
    std::filesystem::remove(path);
}

TEST(highscoresSkipBrokenLines) {
    HighScores scores;
    scores.parse("# comment\r\nnonsense\n5 6\n5 6\tA\n-1 6\tA\ta/b.txt\n5 6\t\ta/b.txt\n5 6\tA\tb.txt\n"
                 "x\tA\ta/b.txt\n5 6\tfar too long a name\ta/b.txt\r\n7 6\tB\ta/b.txt");
    const std::vector<HighScore>& table = scores.find("a", "b.txt");
    CHECK(table.size() == 2);
    CHECK(table.size() == 2 && table[0].name == "B" && table[1].name == "FAR TOO");
}

TEST(nameEntryWithAJoystick) {
    NameEntry entry;
    entry.open("");
    entry.change(1);  // A
    entry.move(1);
    entry.change(1);
    entry.change(1);  // B
    entry.move(-5);
    CHECK(entry.cursor() == 0);
    CHECK(entry.name() == "AB");
    entry.change(-1);
    entry.change(-1);  // round to the last one
    CHECK(entry.name() == "!B");
    entry.move(100);
    CHECK(entry.cursor() == NameEntry::kLength - 1);
}

TEST(nameEntryTypedReplacesTheOldName) {
    NameEntry entry;
    entry.open("FRANKA");
    CHECK(entry.name() == "FRANKA");
    CHECK(!entry.type(U'#'));
    CHECK(entry.name() == "FRANKA");
    CHECK(entry.type(U'j') && entry.type(U'\u00FC'));
    CHECK(entry.name() == "J\u00DC");
    entry.open("FRANKA");
    entry.move(1);
    entry.type(U'L');  // the cursor was moved: only that letter
    CHECK(entry.name() == "FLANKA");
}

TEST(nameEntryErases) {
    NameEntry entry;
    entry.open("");
    for (const char32_t letter : std::u32string(U"abcdefgh")) {
        entry.type(letter);
    }
    CHECK(entry.name() == "ABCDEFGH");
    entry.erase();
    CHECK(entry.name() == "ABCDEFG");
    entry.erase();
    CHECK(entry.name() == "ABCDEF");
    entry.type(U'x');
    CHECK(entry.name() == "ABCDEFX");
    entry.open("FRANKA");
    entry.erase();
    CHECK(entry.name().empty());
    entry.erase();
    CHECK(entry.name().empty() && entry.cursor() == 0);
}

TEST(nameCleaning) {
    CHECK(NameEntry::clean("  Lena\t#1 ") == "LENA1");
    CHECK(NameEntry::clean("\u00E4\u00F6\u00FC") == "\u00C4\u00D6\u00DC");
    CHECK(NameEntry::clean("\xC3").empty());
    CHECK(NameEntry::clean("ABCDEFGHIJ") == "ABCDEFGH");
}
