/*
 * levelfilltests.cpp - Tests for filling a level with a random cave (levelfill.h).
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "leveledit.h"
#include "levelfill.h"
#include "test.h"
#include "world.h"

namespace {
    int countOf(const Level& level, TileType type) {
        int n = 0;
        for (const Cell& cell : level.cells) {
            n += cell.type == type;
        }
        return n;
    }

    // Every style with every amount (0 to 3 for all, 4 for a mix), a few times in several sizes.
    template <typename Check>
    void forManyCaves(const Check& check) {
        constexpr GridPos kSizes[] = {{20, 14}, {32, 18}, {60, 40}};
        for (const GridPos& size : kSizes) {
            for (uint32_t seed = 1; seed <= 60; seed++) {
                FillSettings settings;
                settings.seed = seed;
                settings.style = seed % 2 ? FillStyle::Classic : FillStyle::Caverns;
                for (int i = 0; i < kNumFillTiles && seed / 2 % 5 < 4; i++) {
                    settings.amounts[i] = static_cast<FillAmount>(seed / 2 % 5);
                }
                Level level = newLevel();
                level.name = "Filled";
                check(filledLevel(resizedLevel(level, size.x, size.y), settings), settings);
            }
        }
    }
}

TEST(filledLevelIsSound) {
    forManyCaves([](const Level& level, const FillSettings&) {
        CHECK(validateLevel(level).empty());
        CHECK(levelWarnings(level).empty());
        CHECK(exitInReach(level));
        CHECK(countOf(level, TileType::Lift) == 1);
    });
}

TEST(filledLevelHasWhatWasAskedFor) {
    forManyCaves([](const Level& level, const FillSettings& settings) {
        const auto matches = [&](FillTiles tiles, TileType type) {
            const bool wanted = settings.amount(tiles) != FillAmount::None;
            // In the smallest cave there may be no room left for something.
            return wanted ? level.width < 60 || countOf(level, type) > 0 : countOf(level, type) == 0;
        };
        CHECK(matches(FillTiles::Gems, TileType::Emerald));
        CHECK(matches(FillTiles::Boulders, TileType::Boulder));
        CHECK(matches(FillTiles::Nuts, TileType::Nut));
        CHECK(matches(FillTiles::Bombs, TileType::Bomb));
        CHECK(matches(FillTiles::Bombs, TileType::Dynamite));
        CHECK(matches(FillTiles::Walls, TileType::BrickWall));
        CHECK(matches(FillTiles::Termites, TileType::Termite));
        CHECK(matches(FillTiles::Flutters, TileType::Flutter));
        CHECK(matches(FillTiles::Glimmerbugs, TileType::Glimmerbug));
        CHECK(matches(FillTiles::Nibblers, TileType::Nibbler));
        CHECK(matches(FillTiles::Moss, TileType::Glowmoss));
        CHECK(matches(FillTiles::Lava, TileType::GooPool));
        CHECK(matches(FillTiles::Dwarfs, TileType::Dwarf));
        CHECK(matches(FillTiles::Dwarfs, TileType::Chest));
        CHECK((level.quota > 0) == (settings.amount(FillTiles::Gems) != FillAmount::None));
    });
}

TEST(filledLevelIsCalmAtTheStart) {
    forManyCaves([](const Level& level, const FillSettings&) {
        World world;
        world.start(level, 2);
        const PlayerInput idle[kMaxPlayers] = {};
        world.step(idle);
        // Nothing falls or rolls...
        for (int y = 0; y < level.height; y++) {
            for (int x = 0; x < level.width; x++) {
                CHECK(!isHeavy(world.at(x, y).type) || world.movedFrom(x, y) == GridPos{});
            }
        }
        // ...and nobody is in danger while they look around.
        for (int i = 0; i < 10 * kTicksPerSecond; i++) {
            world.step(idle);
        }
        CHECK(world.player(0).status == PlayerStatus::Alive);
        CHECK(world.player(1).status == PlayerStatus::Alive);
    });
}

TEST(fillingOnlyDirtLeavesTheRest) {
    for (uint32_t seed = 1; seed <= 100; seed++) {
        Level level = resizedLevel(newLevel(), 40, 24);
        for (int x = 15; x < 25; x++) {
            paintCell(level, x, 10, '=');
            paintCell(level, x, 11, x == 20 ? 'T' : ' ');
            paintCell(level, x, 12, '=');
        }
        paintCell(level, 15, 11, 'R');
        paintCell(level, 24, 11, '=');
        paintCell(level, 30, 5, 'o');
        FillSettings settings;
        settings.onlyDirt = true;
        settings.seed = seed;
        settings.style = seed % 2 ? FillStyle::Classic : FillStyle::Caverns;
        const Level filled = filledLevel(level, settings);
        for (int y = 0; y < level.height; y++) {
            for (int x = 0; x < level.width; x++) {
                CHECK(level.at(x, y).type == TileType::Dirt || filled.at(x, y) == level.at(x, y));
            }
        }
        CHECK(filled.at(30, 6).type == TileType::Dirt);  // still holds up the boulder
        CHECK(exitInReach(filled));
    }
}

TEST(sameSeedFillsTheSame) {
    FillSettings settings;
    const Level once = filledLevel(newLevel(), settings);
    CHECK(filledLevel(newLevel(), settings).cells == once.cells);
    settings.seed = 2;
    CHECK(filledLevel(newLevel(), settings).cells != once.cells);
}
