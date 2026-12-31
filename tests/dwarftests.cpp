/*
 * dwarftests.cpp - Rule tests for the dwarf, his chest, star opals and hard nuts.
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
#include "world.h"

namespace {
    using Mood = World::DwarfMood;

    // A 24 x 14 world; rows are its inside from (1, 1), the rest is bedrock.
    World makeWorld(const std::vector<std::string>& rows, const char* header = "quota = 50\n") {
        std::string text = std::string("name = Test\n") + header + "map:\n" + std::string(24, '#') + "\n";
        for (size_t y = 0; y < 12; y++) {
            std::string line = "#" + (y < rows.size() ? rows[y] : std::string());
            line.resize(24, '#');
            line.back() = '#';
            text += line + "\n";
        }
        text += std::string(24, '#') + "\n";
        Level level;
        LevelError error;
        CHECK(parseLevel(text, level, error));
        World world;
        world.start(level, 1);
        return world;
    }

    void step(World& world, const PlayerInput& input = {}) {
        const PlayerInput inputs[kMaxPlayers] = {input, {}};
        world.step(inputs);
    }

    // Steps until event happens; false if it doesn't within ticks.
    bool until(World& world, EventType event, int ticks) {
        for (int i = 0; i < ticks; i++) {
            step(world);
            for (const Event& happened : world.events()) {
                if (happened.type == event) {
                    return true;
                }
            }
        }
        return false;
    }

    // How often event happened in the last tick.
    int count(const World& world, EventType event) {
        int n = 0;
        for (const Event& happened : world.events()) {
            n += happened.type == event;
        }
        return n;
    }

    TileType tile(const World& world, int x, int y) {
        return world.at(x, y).type;
    }

    constexpr PlayerInput kRight = {false, false, false, true, false};
    constexpr PlayerInput kLeft = {false, false, true, false, false};
}

// What the first dwarf's gems are worth.
static int sackValue(const World& world) {
    int value = 0;
    for (int i = 0; i < world.dwarfs()[0].gems; i++) {
        value += gemValue(world.dwarfs()[0].sack[i]);
    }
    return value;
}

TEST(starOpalIsWorthFive) {
    World world = makeWorld({"1u    2"});
    step(world, kRight);
    CHECK(world.gems() == 5);
}

TEST(starOpalSurvivesBoulderBlastAndNibbler) {
    World boulder = makeWorld({"1    2", "#o####", "# ####", "#u####"});
    for (int i = 0; i < 6; i++) {
        step(boulder);
    }
    CHECK(tile(boulder, 2, 4) == TileType::StarOpal);

    World blast = makeWorld({"1 #@###2", "### ####", "###.d###", "###u####"});
    CHECK(until(blast, EventType::Exploded, 10));
    for (int i = 0; i < 6; i++) {
        step(blast);
    }
    CHECK(tile(blast, 4, 4) == TileType::StarOpal);
    CHECK(tile(blast, 5, 3) == TileType::Empty);

    World nibbler = makeWorld({"1#####2", "##uNu##"});
    for (int i = 0; i < 100; i++) {
        step(nibbler);
    }
    CHECK(tile(nibbler, 3, 2) == TileType::StarOpal && tile(nibbler, 5, 2) == TileType::StarOpal);
}

TEST(hardNutTakesTwoBoulders) {
    World world = makeWorld({"1    2", "#o####", "# ####", "#h####"});
    CHECK(until(world, EventType::Cracked, 6));
    CHECK(tile(world, 2, 4) == TileType::HardNut && world.at(2, 4).variant == 1);
    CHECK(!until(world, EventType::Cracked, 10));  // lying on it is no knock

    // Two boulders, one after the other: the first rolls off to the side.
    World two = makeWorld({"1#o####2", "###o####", "### ####", "### ####", "##  ####", "## h####"});
    CHECK(until(two, EventType::Cracked, 10));
    CHECK(tile(two, 4, 6) == TileType::HardNut);
}

TEST(hardNutOpensWithTheSecondKnock) {
    World world = makeWorld({"1  o#2", "### ##", "### ##", "## o##", "##  ##", "## h##"});
    CHECK(until(world, EventType::Cracked, 10));
    CHECK(tile(world, 4, 6) == TileType::HardNut);
    CHECK(until(world, EventType::Cracked, 10));
    CHECK(tile(world, 4, 6) == TileType::StarOpal);
}

TEST(blastsKnockOnHardNuts) {
    World world = makeWorld({"1 #@###2", "### ####", "###.h###"});
    CHECK(until(world, EventType::Exploded, 10));
    CHECK(tile(world, 5, 3) == TileType::HardNut && world.at(5, 3).variant == 1);
}

TEST(hardNutCanBePushed) {
    World world = makeWorld({"1h   2"});
    step(world, kRight);
    CHECK(tile(world, 3, 1) == TileType::HardNut);
}

TEST(dwarfCollectsAndTakesItHome) {
    World world = makeWorld({"1#####2", "##CD.*.d##"});
    CHECK(until(world, EventType::DwarfTook, 20));
    CHECK(until(world, EventType::DwarfTook, 20));
    CHECK(world.dwarfs()[0].gems == 2 && sackValue(world) == 4);
    CHECK(until(world, EventType::ChestFilled, 40));
    CHECK(world.at(3, 2).variant == 1);
    CHECK(world.dwarfs()[0].gems == 0);
    CHECK(world.gems() == 0);
    // He looks round for more first, then has a beer.
    for (int i = 0; i < 10; i++) {
        step(world);
        CHECK(world.dwarfs()[0].mood != Mood::Idle);
    }
    for (int i = 0; i < 8; i++) {
        step(world);
    }
    CHECK(world.dwarfs()[0].mood == Mood::Idle);
}

TEST(dwarfCracksNuts) {
    World world = makeWorld({"1######2", "##CD o##"});
    CHECK(tile(world, 6, 2) == TileType::Boulder);
    CHECK(!until(world, EventType::Cracked, 30));  // that's no nut

    World nut = makeWorld({"1######2", "##CD n##"});
    CHECK(until(nut, EventType::Cracked, 10));
    CHECK(count(nut, EventType::Cracked) == 1 && tile(nut, 6, 2) == TileType::Emerald);
    CHECK(nut.dwarfs()[0].gems == 0);  // he has a look at it first
    CHECK(until(nut, EventType::DwarfTook, 5));
    CHECK(sackValue(nut) == 1);
    CHECK(until(nut, EventType::ChestFilled, 20));
}

TEST(dwarfNeedsTwoBlowsForAHardNut) {
    World world = makeWorld({"1######2", "##CD h##"});
    CHECK(until(world, EventType::Cracked, 10));
    CHECK(tile(world, 6, 2) == TileType::HardNut && world.at(6, 2).variant == 1);
    CHECK(!until(world, EventType::Cracked, kDwarfNutHalfTicks / 2 - 1));
    CHECK(until(world, EventType::Cracked, 1));
    CHECK(tile(world, 6, 2) == TileType::StarOpal);
    CHECK(until(world, EventType::DwarfTook, 5));
    CHECK(sackValue(world) == 5);
}

TEST(dwarfCracksNutsAboveAndBelowHim) {
    World below = makeWorld({"1######2", "###D####", "###n####"});
    CHECK(until(below, EventType::DwarfTook, 20));
    CHECK(below.dwarfs()[0].pos.y == 3);

    World above = makeWorld({"1######2", "###h####", "###D####"});
    CHECK(until(above, EventType::DwarfTook, 20));
    CHECK(above.dwarfs().size() == 1 && above.dwarfs()[0].pos.y == 2);
}

TEST(dwarfTakesAGemBeforeANut) {
    World world = makeWorld({"1########2", "#h  D  *##"});
    CHECK(until(world, EventType::DwarfTook, 20));
    CHECK(sackValue(world) == 1 && world.at(2, 2).variant == 0);
}

TEST(gemFromHisNutCanBeSnatched) {
    // The player waits on the other side, and is quicker.
    World world = makeWorld({"####D n1#2"});
    CHECK(until(world, EventType::Cracked, 10));
    step(world, {false, false, true, false, false});
    CHECK(world.gems() == 1);
    CHECK(count(world, EventType::DwarfRobbed) == 1);
    CHECK(world.dwarfs()[0].gems == 0);
}

TEST(dwarfGoesHomeWithAFullSack) {
    World world = makeWorld({"1##########2", "##CD*******#"});
    CHECK(until(world, EventType::ChestFilled, 100));
    int left = 0;
    for (int x = 1; x < 23; x++) {
        left += tile(world, x, 2) == TileType::Emerald;
    }
    CHECK(left == 7 - kDwarfSackGems);
    CHECK(until(world, EventType::ChestFilled, 100));  // and then the rest
}

TEST(playersEmptyTheChest) {
    World world = makeWorld({"1C D*#2"});
    CHECK(until(world, EventType::ChestFilled, 40));
    step(world, kRight);
    CHECK(world.gems() == 1);
    CHECK(world.player(0).pos.x == 1);
    CHECK(world.at(2, 1).variant == 0);
    step(world, kRight);
    CHECK(world.gems() == 1);
}

TEST(dwarfTakesTheQuickestWay) {
    // Through five cells of dirt, or round it through open cave.
    World world = makeWorld({"1#######2", "#D.....*#", "# ##### #", "#       #"});
    for (int i = 0; i < 6; i++) {
        step(world);
    }
    CHECK(tile(world, 3, 2) == TileType::Dirt || tile(world, 3, 2) == TileType::Dwarf ||
          world.dwarfs()[0].pos.y > 2);
    // A cell of dirt takes as long as two free ones, so it's quicker round it.
    CHECK(world.dwarfs()[0].pos.y > 2);
}

TEST(dwarfIsSlowerThanPlayers) {
    World world = makeWorld({"1#############2", "#D          *#"});
    int ticks = 0;
    while (world.dwarfs()[0].gems == 0 && ticks < 100) {
        step(world);
        ticks++;
    }
    CHECK(ticks > 11 && ticks <= 11 * kDwarfStepHalfTicks / 2 + 1);
}

TEST(killedDwarfBurstsIntoTheGemsHeCarried) {
    // It comes from so high up that he doesn't see it.
    World world = makeWorld({"###o###", "### ###", "### ###", "### ###", "### ###", "### ###", "### ###", "### ###", "### ###", "### ###",
                             "1  *dD #2"});
    CHECK(until(world, EventType::DwarfDied, 20));
    CHECK(count(world, EventType::Exploded) == 1);
    CHECK(world.dwarfs().empty());
    for (int i = 0; i < 2 * kExplosionTicks; i++) {
        step(world);
    }
    int value = 0;
    for (int x = 1; x < 23; x++) {
        value += gemValue(tile(world, x, 11));
    }
    CHECK(value == 4);
    CHECK(world.player(0).alive());
}

TEST(dwarfWithNothingOnHimLeavesNothing) {
    World world = makeWorld({"###,###2", "### ###", "1##D###"});
    CHECK(until(world, EventType::DwarfDied, 20));
    for (int i = 0; i < 2 * kExplosionTicks; i++) {
        step(world);
    }
    CHECK(tile(world, 4, 3) == TileType::Empty);
}

TEST(blastSetsOffEveryDwarfItCatches) {
    World world = makeWorld({"1 #@###2", "### ####", "### ####", "### ####", "### ####", "### ####", "### ####", "### ####", "### ####", "### ####",
                             "###DD###"});
    CHECK(until(world, EventType::DwarfDied, 20));
    CHECK(count(world, EventType::DwarfDied) == 2);
    CHECK(world.dwarfs().empty());
}

TEST(monstersAndDwarfsOnlyGetInEachOthersWay) {
    for (const char* row : {"1#D   N#2", "1#D   F#2", "1#D   L#2", "1#N   D#2", "1#T   D#2"}) {
        World world = makeWorld({row, "#########"});
        for (int i = 0; i < 200; i++) {
            step(world);
            CHECK(world.dwarfs().size() == 1);
            CHECK(tile(world, world.dwarfs()[0].pos.x, world.dwarfs()[0].pos.y) == TileType::Dwarf);
        }
        int monsters = 0;
        for (int x = 3; x <= 7; x++) {
            monsters += isEnemy(tile(world, x, 1));
        }
        CHECK(monsters == 1);
    }
}

TEST(dwarfPatsAMonsterBesideHim) {
    for (const char* row : {"1#D   T#2", "1#N   D#2", "1#D   F#2", "1#D   L#2"}) {
        World world = makeWorld({row, "#########"});
        CHECK(until(world, EventType::DwarfPatted, 60));
        const GridPos dwarf = world.dwarfs()[0].pos;
        const int side = world.facing(dwarf.x, dwarf.y) == Direction::Left ? -1 : 1;
        for (int i = 0; i < kDwarfPatTicks - 1; i++) {  // it holds still for him
            CHECK(world.pattedBy(dwarf.x + side, dwarf.y) == &world.dwarfs()[0]);
            CHECK(isEnemy(tile(world, dwarf.x + side, dwarf.y)));
            step(world);
        }
        step(world);
        CHECK(!world.pattedBy(dwarf.x + side, dwarf.y));
        CHECK(!until(world, EventType::DwarfPatted, kDwarfPatPauseTicks - 2));  // enough for a while
    }
}

TEST(dwarfsDrinkOnlyWhenAlone) {
    // Beside a mate never, on his own now and then, a good while apart.
    for (const char* row : {"1#D  #D   #2", "1#D  ##   #2"}) {
        World world = makeWorld({row});
        const bool alone = world.dwarfs().size() == 1;
        int beers = 0;
        bool drinking = false;
        for (int i = 0; i < 600 * kTicksPerSecond; i++) {
            step(world);
            bool now = false;
            for (const World::DwarfInfo& dwarf : world.dwarfs()) {
                now |= dwarf.mood == Mood::Idle && dwarf.pastime == World::kBeer;
            }
            beers += now && !drinking;
            drinking = now;
        }
        CHECK(alone ? beers >= 2 && beers <= 10 : beers == 0);
    }
}

TEST(idleDwarfGoesOnPatrol) {
    // Nothing to collect: a beer, a walk to the other end, and back again, over and over.
    World world = makeWorld({"1#CD        #2"});
    int farEnd = 0;
    int home = 0;
    bool away = false;
    for (int i = 0; i < 480; i++) {
        step(world);
        const int x = world.dwarfs()[0].pos.x;
        if (x >= 11 && !away) {
            away = true;
            farEnd++;
        } else if (x == 4 && away) {
            away = false;
            home++;
        }
    }
    CHECK(farEnd >= 3 && home >= 3);
}

TEST(dwarfIsCrossWhenHisGemIsSnatched) {
    World world = makeWorld({"#1*     D  *#2"});
    step(world);
    step(world);
    CHECK(world.dwarfs()[0].target.x == 12);  // that one is nearer to him
    World snatched = makeWorld({"#1*    D  #2"});
    step(snatched);
    CHECK(snatched.dwarfs()[0].target.x == 3);
    step(snatched, kRight);
    CHECK(snatched.gems() == 1);
    CHECK(count(snatched, EventType::DwarfRobbed) == 1);
    CHECK(count(snatched, EventType::DwarfGrumbled) == 0);
    CHECK(snatched.dwarfs()[0].mood == Mood::Angry);
    for (int i = 0; i < kDwarfCrossTicks + 2; i++) {
        step(snatched);
    }
    CHECK(snatched.dwarfs()[0].mood == Mood::Waiting);
}

TEST(dwarfNapsAfterDelivering) {
    // Eight gems: two trips, with a nap (or a beer) after each. He doesn't sleep in front of the chest.
    World world = makeWorld({"1#CD ********#2"});
    for (int trip = 0; trip < 2; trip++) {
        CHECK(until(world, EventType::ChestFilled, 200));
        int ticks = 0;
        while (world.dwarfs()[0].mood != Mood::Idle && ticks++ < 60) {
            step(world);
        }
        CHECK(world.dwarfs()[0].mood == Mood::Idle);
        CHECK(abs(world.dwarfs()[0].pos.x - world.dwarfs()[0].chest.x) >= kDwarfNapCells);
        CHECK(world.dwarfs()[0].gems == 0);
        ticks = 0;
        while (world.dwarfs()[0].mood == Mood::Idle && ticks < 100) {
            step(world);
            ticks++;
        }
        CHECK(ticks >= kDwarfNapMinTicks - 1 && ticks <= kDwarfNapMaxTicks + 1);
    }
}

TEST(dwarfDoesNotDigDownFromUnderAStone) {
    World world = makeWorld({"1##o###2", "###D###", "###.###", "###*###"});
    for (int i = 0; i < 40; i++) {
        step(world);
    }
    CHECK(world.dwarfs().size() == 1);
    CHECK(world.dwarfs()[0].pos.y == 2);
}

TEST(runningIntoADwarfDoesNotBounce) {
    World world = makeWorld({"#1D#2"});
    step(world, kRight);
    CHECK(world.player(0).bump == (GridPos{0, 0}));
    CHECK(world.player(0).blockedBy == (GridPos{1, 0}));
    step(world);
    CHECK(world.player(0).blockedBy == (GridPos{0, 0}));
}

TEST(touchingADwarfIsHarmless) {
    World world = makeWorld({"1D#2"});
    step(world, kRight);
    CHECK(world.player(0).alive());
    CHECK(world.gems() == 0);
}

TEST(dwarfIsInTheWay) {
    // Busy, he doesn't budge; idle, he makes room.
    World busy = makeWorld({"1D.*##2"});
    step(busy, kRight);
    CHECK(busy.player(0).pos.x == 1 && busy.dwarfs()[0].pos.x == 2);
    World idle = makeWorld({"1 D  ##2", "# ######"});
    for (int i = 0; i < kDwarfLookTicks + 4; i++) {
        step(idle);
    }
    CHECK(idle.dwarfs()[0].mood == Mood::Idle);
    step(idle, kRight);
    step(idle, kRight);
    CHECK(idle.player(0).pos.x == 2 && idle.dwarfs()[0].pos.x == 4);
    step(idle, kRight);
    CHECK(idle.player(0).pos.x == 3);
}

// In the caves below the player robs the chest after the dwarf has filled it.
World robbedWorld(const std::vector<std::string>& rows, const PlayerInput& input, int steps) {
    World world = makeWorld(rows, "quota = 2\n");
    CHECK(until(world, EventType::ChestFilled, 60));
    for (int i = 0; i < steps; i++) {
        step(world, input);
    }
    CHECK(world.gems() == 2 && world.liftOpen());
    CHECK(world.dwarfs()[0].furious);
    return world;
}

TEST(robbedDwarfStrikesThePlayerDown) {
    World world = robbedWorld({"#1 C  D ** #2", "#          ##"}, kRight, 2);
    CHECK(!until(world, EventType::DwarfStruck, kDwarfWarnTicks - 1));  // a head start
    CHECK(until(world, EventType::DwarfStruck, 20));
    CHECK(!world.player(0).alive());
    CHECK(world.gems() == 2);
    for (int i = 0; i < 10; i++) {
        step(world);
    }
    CHECK(!world.dwarfs()[0].furious);  // the thief is dead, that will do
}

TEST(wallsDoNotHideARobbery) {
    // Bedrock between them, but he's on the same screen; one off the screen knows nothing.
    PlayerInput up;
    up.up = true;
    World world = makeWorld({"##CD*****         #2", "##1############## ##", "################# ##", "############      *#"});
    CHECK(until(world, EventType::ChestFilled, 60));
    for (int i = 0; i < 80 && world.dwarfs()[0].pos.y == 1; i++) {
        step(world);
    }
    step(world, up);
    CHECK(world.gems() == 5);
    CHECK(world.dwarfs()[0].furious);
}

TEST(robberyOffTheScreenIsNotSeen) {
    std::string text = "name = Test\nquota = 50\nmap:\n" + std::string(60, '#') + "\n";
    std::string row = "#1CD*" + std::string(24, ' ') + "D" + std::string(29, '#') + "#";
    text += row + "\n#2" + std::string(58, '#') + "\n";
    for (int i = 0; i < 12; i++) {
        text += std::string(60, '#') + "\n";
    }
    Level level;
    LevelError error;
    CHECK(parseLevel(text, level, error));
    World world;
    world.start(level, 1);
    CHECK(until(world, EventType::ChestFilled, 20));
    CHECK(world.dwarfs()[1].pos.x > kScreenWidth);
    step(world, kRight);
    CHECK(world.gems() == 1);
    CHECK(world.dwarfs()[0].furious && !world.dwarfs()[1].furious);
}

TEST(sleepingDwarfMissesTheRobbery) {
    // He puts his gem away, and then takes his breaks, one kind after the other.
    for (const bool asleep : {true, false}) {
        World world = makeWorld({"1CD*             #2"});
        CHECK(until(world, EventType::ChestFilled, 30));
        const auto ready = [&] {
            const World::DwarfInfo& dwarf = world.dwarfs()[0];
            return dwarf.mood == Mood::Idle && World::asleep(dwarf) == asleep;
        };
        for (int i = 0; i < 300 * kTicksPerSecond && !ready(); i++) {
            step(world);
        }
        CHECK(ready());
        step(world, kRight);
        CHECK(world.gems() == 1);
        CHECK(world.dwarfs()[0].furious == !asleep);
        for (int i = 0; i < 20 * kTicksPerSecond && asleep; i++) {
            step(world);
            CHECK(!world.dwarfs()[0].furious);  // nor once he's awake
        }
    }
}

TEST(aDeadMateLeavesTheOthersCalm) {
    World dead = makeWorld({"1##o#####2", "### #####", "###D#####", "#########", "#D  #####"});
    CHECK(until(dead, EventType::DwarfDied, 10));
    CHECK(dead.dwarfs().size() == 1);
    CHECK(!until(dead, EventType::DwarfFurious, 20));  // that's life
}

TEST(furiousDwarfWorksOnWithoutAWay) {
    // The chest is a hatch in the wall: he can't get at whoever empties it.
    World world = makeWorld({"#####2", "#D* C1", "#o####", "#*####"});
    CHECK(until(world, EventType::ChestFilled, 40));
    step(world, {false, false, true});
    CHECK(world.gems() == 1);
    for (int i = 0; i < 100; i++) {
        step(world);
        CHECK(world.dwarfs()[0].furious && world.dwarfs()[0].mood != Mood::Idle);
    }
}

TEST(furiousDwarfStillCollects) {
    // Robbed from below, he can't get at the thief, but digs his way to another gem.
    PlayerInput up;
    up.up = true;
    World world = makeWorld({"##C D *****......*#2", "##1##############"});
    CHECK(until(world, EventType::ChestFilled, 60));  // with a full sack; the sixth gem is left
    step(world, up);
    CHECK(world.gems() == 5 && world.dwarfs()[0].furious);
    CHECK(until(world, EventType::DwarfTook, 80));
    CHECK(world.dwarfs()[0].furious);
}

TEST(furiousDwarfIsAsFastAsThePlayers) {
    World world = robbedWorld({"#1 C  D **           #", "#                   2#"}, kRight, 2);
    PlayerInput down;
    down.down = true;
    step(world, down);
    int before = 0;
    for (int i = 0; i < 15; i++) {
        step(world, kRight);
        const int apart = world.player(0).pos.x - world.dwarfs()[0].pos.x;
        before = i == 7 ? apart : before;
        if (i == 14) {
            CHECK(apart == before);
        }
    }
    CHECK(world.player(0).alive());
    CHECK(until(world, EventType::DwarfStruck, 40));  // as soon as they stop he has them
}

TEST(dwarfLeavesAGemThatHoldsARock) {
    // Taking the lower gem would set the rock on the other one rolling, down onto him.
    World world = makeWorld({"1#######2", "##o #####", "##* #####", "###.#####", "###.   D#", "#########"});
    for (int i = 0; i < 200; i++) {
        step(world);
    }
    CHECK(world.dwarfs().size() == 1);
}

TEST(furiousDwarfGivesUpAfterAWhile) {
    for (const int seconds : {0, 5}) {
        World world = makeWorld({"#####2", "#D* C1", "######"},
                                seconds > 0 ? "quota = 50\ndwarf_anger = 5\n" : "quota = 50\ndwarf_anger = 0\n");
        CHECK(until(world, EventType::ChestFilled, 40));
        step(world, {false, false, true});
        CHECK(world.dwarfs()[0].furious);
        for (int i = 0; i < 4 * kTicksPerSecond; i++) {
            step(world);
        }
        CHECK(world.dwarfs()[0].furious);
        for (int i = 0; i < 60 * kTicksPerSecond; i++) {
            step(world);
        }
        CHECK(world.dwarfs()[0].furious == (seconds == 0));
    }
}

TEST(chestValueTellsWhatIsInIt) {
    World world = robbedWorld({"#1 C  D ** #2", "#          ##"}, kRight, 2);
    CHECK(world.chestValue() == 0);
    World full = makeWorld({"##CD** #1#2"});
    CHECK(full.chestValue() == 0);
    CHECK(until(full, EventType::ChestFilled, 60));
    CHECK(full.chestValue() == 2);
    CHECK(full.hasDwarfChest());
    CHECK(!makeWorld({"1#C  #2"}).hasDwarfChest());
    CHECK(!makeWorld({"1#D  #2"}).hasDwarfChest());
}

TEST(dwarfsDoNotCrowdTheChest) {
    World world = makeWorld({"1####################2", "#D C D *             #"});
    CHECK(until(world, EventType::ChestFilled, 60));
    for (int i = 0; i < 40; i++) {
        step(world);
    }
    CHECK(abs(world.dwarfs()[1].pos.x - 4) >= kDwarfNapCells);
}

TEST(sleepingDwarfStirsBeforeHeWakes) {
    World world = makeWorld({"1#CD*  #2"});
    CHECK(until(world, EventType::ChestFilled, 60));
    for (int i = 0; i < 300 * kTicksPerSecond && !World::stirring(world.dwarfs()[0]); i++) {
        step(world);
    }
    for (int i = 0; i < kDwarfStirTicks - 1; i++) {
        CHECK(World::stirring(world.dwarfs()[0]) && World::asleep(world.dwarfs()[0]));
        step(world);
    }
    step(world);
    step(world);
    CHECK(!World::asleep(world.dwarfs()[0]));
}

TEST(blockingHimOnlyMakesHimGrumble) {
    World world = makeWorld({"###*1 D C #2"});
    int grumbles = 0;
    for (int i = 0; i < 5 * (kDwarfAngryTicks + kDwarfSulkTicks + 10); i++) {
        step(world);
        grumbles += count(world, EventType::DwarfGrumbled);
        CHECK(!world.dwarfs()[0].furious);
    }
    CHECK(grumbles >= 3);
}

TEST(reachingAtADwarfLeavesHimThere) {
    World world = makeWorld({"#1D  #2"});
    PlayerInput reach = kRight;
    reach.action = true;
    step(world, reach);
    CHECK(world.player(0).pos.x == 2);
}

TEST(dwarfGetsAngryThenGivesUp) {
    // He wants the gem behind the buddy, who stays where they are.
    World world = makeWorld({"###*1 D C #2"});
    CHECK(until(world, EventType::DwarfGrumbled, 10));
    CHECK(world.dwarfs()[0].mood == Mood::Angry);
    for (int i = 0; i < kDwarfAngryTicks + 6; i++) {
        step(world);
    }
    CHECK(world.player(0).alive());
    CHECK(world.dwarfs()[0].pos.x > 6);  // he has gone back to his chest
    CHECK(until(world, EventType::DwarfGrumbled, kDwarfSulkTicks + 20));  // and tries again
}

TEST(dwarfFindsAWayRoundABuddy) {
    World world = makeWorld({"#.......#2", "#D  1  *#", "#########"});
    // He goes round at once, without stopping in front of them.
    bool angry = false;
    for (int i = 0; i < 80 && world.dwarfs()[0].gems == 0; i++) {
        step(world);
        angry |= world.dwarfs()[0].mood == Mood::Angry;
    }
    CHECK(world.dwarfs()[0].gems == 1);
    CHECK(!angry);
}

TEST(dwarfKeepsOutOfDanger) {
    World world = makeWorld({"1#####2", "#D#*###", "# ~ ###", "#######"});
    for (int i = 0; i < 60; i++) {
        step(world);
    }
    CHECK(world.dwarfs().size() == 1);
    CHECK(world.dwarfs()[0].gems == 0);
}

TEST(dwarfWakesUpForANewGem) {
    World world = makeWorld({"1##o###2", "### ####", "###n   D"});
    CHECK(until(world, EventType::DwarfTook, 60));
}

TEST(dwarfWithoutAChestIsAWarning) {
    Level level;
    LevelError error;
    const std::string wall(20, '#');
    std::string text = "name = Test\nquota = 0\nmap:\n" + wall + "\n#12X D             #\n";
    for (int i = 0; i < 12; i++) {
        text += wall + "\n";
    }
    CHECK(parseLevel(text, level, error));
    CHECK(levelWarnings(level).size() == 1 && levelWarnings(level)[0].kind == LevelProblem::Kind::NoChest);
}

TEST(fullDwarfTakesTheGemsInHisWay) {
    // Five fill his satchel, but he can't get home round the others.
    World world = makeWorld({"1#C          ***D*****#2"});
    CHECK(until(world, EventType::ChestFilled, 120));
    CHECK(world.chestValue() == 8);
    CHECK(world.dwarfs()[0].gems == 0);
}

TEST(dwarfWithoutAChestKeepsWalking) {
    World world = makeWorld({"1#D*****              #2"});
    CHECK(until(world, EventType::DwarfTook, 20));
    int walked = 0;
    for (int i = 0; i < 60 * kTicksPerSecond; i++) {
        const GridPos before = world.dwarfs()[0].pos;
        step(world);
        walked += !(world.dwarfs()[0].pos == before);
    }
    CHECK(world.dwarfs()[0].gems == 5);
    CHECK(walked > 30);
}

TEST(dwarfLeavesGemsUnderLoadedQuicksand) {
    const World loaded = [] {
        World world = makeWorld({"1##O####2", "# D*    #", "#########"});
        for (int i = 0; i < 60; i++) {
            step(world);
        }
        return world;
    }();
    CHECK(loaded.dwarfs().size() == 1);
    CHECK(loaded.dwarfs()[0].gems == 0);
}

TEST(pattingDwarfLeavesTheBeetlesGems) {
    // A bomb sets off the beetle, and that sets off the dwarf right beside it.
    World world = makeWorld({"##@#####2", "## ######", "## ######", "## ..####", "##.LD####", "##...####", "1########"});
    CHECK(until(world, EventType::DwarfPatted, 5));
    CHECK(until(world, EventType::DwarfDied, 20));
    for (int i = 0; i < 2 * kExplosionTicks; i++) {
        step(world);
    }
    int value = 0;
    for (int y = 1; y < 12; y++) {
        for (int x = 1; x < 12; x++) {
            value += gemValue(tile(world, x, y));
        }
    }
    CHECK(value == 7 + 3);  // but for the one in his own place
}

const char* const kFlood = "quota = 0\nmoss_grow = spread\nmoss_time = 0\nmoss_harden = each\ndrip_time = 0\n";

TEST(dwarfRunsFromTheFlood) {
    World world = makeWorld({"m    D              #1", "#####################2"}, kFlood);
    for (int i = 0; i < 6 * kTicksPerSecond; i++) {
        step(world);
    }
    CHECK(world.dwarfs().size() == 1);
    CHECK(world.dwarfs()[0].pos.x > 10);
}

TEST(corneredDwarfBurstsInTheFlood) {
    World world = makeWorld({"m    D  #1", "#########2"}, kFlood);
    CHECK(until(world, EventType::DwarfDied, 20 * kTicksPerSecond));
}

TEST(floodTakesWhatsInTheChest) {
    World world = makeWorld({"m           *DC#######", " #####################", "                      ", "######################", "1####################2"}, kFlood);
    CHECK(until(world, EventType::ChestFilled, 40));
    CHECK(world.chestValue() == 1);
    for (int i = 0; i < 40 * kTicksPerSecond; i++) {
        step(world);
    }
    CHECK(world.chestValue() == 0);
}

TEST(floodTicksSlowTheFlood) {
    const auto mossAfter = [](const char* extra) {
        World world = makeWorld({"m                     ", "######################", "1####################2"},
                                (std::string(kFlood) + extra).c_str());
        for (int i = 0; i < 5 * kTicksPerSecond; i++) {
            step(world);
        }
        int moss = 0;
        for (int x = 1; x < 23; x++) {
            moss += tile(world, x, 1) == TileType::Glowmoss;
        }
        return moss;
    };
    CHECK(mossAfter("") > 3 * mossAfter("flood_ticks = 9\n") / 2);
}

const char* const kAsleep = "quota = 0\ndwarfs = asleep\nchest_gems = 20\n";

TEST(sleepingDwarfsSleepUntilThereIsANoise) {
    // Gems beside him don't interest him, nor does the robbery. The rock drops far away first, then near.
    World world = makeWorld({"1CD*              o 2", "################## ##", "################## ##"}, kAsleep);
    CHECK(world.chestValue() == 20);
    for (int i = 0; i < 60 * kTicksPerSecond; i++) {
        step(world);
    }
    CHECK(world.dwarfs()[0].sleeping && world.dwarfs()[0].gems == 0);
    step(world, kRight);
    CHECK(world.gems() == 20);
    CHECK(world.dwarfs()[0].sleeping && !world.dwarfs()[0].furious);
}

TEST(aRockLandingNearWakesADwarf) {
    World near = makeWorld({"1CD*    o  2", "######## ###", "############"}, kAsleep);
    CHECK(until(near, EventType::DwarfWoke, 10));
    CHECK(until(near, EventType::DwarfTook, 60));
    step(near, kRight);
    CHECK(near.gems() == 20 && near.dwarfs()[0].furious);  // now he sees it

    World far = makeWorld({"1CD*         o  2", "############# ###", "#################"}, kAsleep);
    CHECK(until(far, EventType::Landed, 10));
    CHECK(!until(far, EventType::DwarfWoke, 60));
}

TEST(bumpingIntoASleepingDwarfWakesHim) {
    World world = makeWorld({"1D     C#2"}, kAsleep);
    step(world, kRight);
    CHECK(!world.dwarfs()[0].sleeping);
}

TEST(noiseWakesADwarfFromANapToo) {
    // Any level: he has nothing to do, and takes a nap on one of his breaks. Then the rock lands.
    World world = makeWorld({"C D  #  o  2", "######  .1  "}, "quota = 0\n");
    for (int i = 0; i < 300 * kTicksPerSecond && !World::asleep(world.dwarfs()[0]); i++) {
        step(world);
    }
    CHECK(World::asleep(world.dwarfs()[0]) && !world.dwarfs()[0].sleeping);
    step(world, kLeft);
    CHECK(World::asleep(world.dwarfs()[0]));
    step(world, kLeft);
    CHECK(until(world, EventType::DwarfWoke, 5));
    CHECK(!World::asleep(world.dwarfs()[0]));
}

TEST(calmDwarfsGoThroughDoors) {
    // To the gem, and home to his chest again.
    World world = makeWorld({"1#CD R  *#2"});
    CHECK(until(world, EventType::WentThroughDoor, 20));
    CHECK(world.dwarfs()[0].pos == (GridPos{7, 1}));
    CHECK(tile(world, 6, 1) == TileType::Door);
    CHECK(until(world, EventType::ChestFilled, 60));
    CHECK(world.chestValue() == 1);
}

TEST(doorsStopFuriousDwarfs) {
    // He's after the thief, who's behind the door. Once he has calmed down, he goes through it again.
    World world = makeWorld({"#####2", "#D* C1", "#R####", "#    *"}, "quota = 50\ndwarf_anger = 5\n");
    CHECK(until(world, EventType::ChestFilled, 300));  // both gems
    step(world, {false, false, true});
    CHECK(world.gems() == 2);
    CHECK(world.dwarfs()[0].furious);
    for (int i = 0; i < 300 && world.dwarfs()[0].furious; i++) {
        step(world);
        CHECK(count(world, EventType::WentThroughDoor) == 0 || !world.dwarfs()[0].furious);
    }
    CHECK(!world.dwarfs()[0].furious);
    CHECK(until(world, EventType::WentThroughDoor, 600));
}

TEST(calmDwarfsKeepOutFromUnderCrumbleWalls) {
    // The gem on the left is his. The one on the right is beyond a crumbling wall high above the only
    // way there, with lava below, so the rocks never stop falling.
    World world = makeWorld({"#####%###1", "##### ###2", "##### ####", "#*CD   *##", "#. ##~####", "#   ######"},
                            "quota = 0\ncrumble_time = 1\n");
    for (int i = 0; i < 120 * kTicksPerSecond; i++) {
        step(world);
        CHECK(count(world, EventType::DwarfDied) == 0);
        CHECK(world.dwarfs().size() == 1 && world.dwarfs()[0].pos.x < 6);
    }
    CHECK(tile(world, 8, 4) == TileType::Emerald || tile(world, 7, 3) == TileType::Emerald || tile(world, 8, 3) == TileType::Emerald);
}

TEST(shutInDwarfPushesARockAway) {
    // A wall on his left, a rock on his head and one on his right. Down he won't dig, as the upper one
    // would come after him.
    World world = makeWorld({"1#o    #2", "##Do   C#", "##....  #", "#########"}, "quota = 0\n");
    CHECK(until(world, EventType::DwarfGrumbled, 60 * kTicksPerSecond));
    CHECK(count(world, EventType::Pushed) == 0);
    CHECK(until(world, EventType::Pushed, 2 * kDwarfStuckTicks));
    CHECK(world.dwarfs().size() == 1 && world.dwarfs()[0].pos == (GridPos{4, 2}));
    CHECK(tile(world, 5, 2) == TileType::Boulder);
    for (int i = 0; i < 60 * kTicksPerSecond; i++) {
        step(world);
        CHECK(count(world, EventType::DwarfDied) == 0);
    }
    CHECK(world.dwarfs()[0].pos.x > 4);
}

TEST(dwarfPushesNoRockOntoABuddy) {
    // The rock would drop on Player 1. Once they've gone, he pushes.
    World world = makeWorld({"##o  ####", "##Do ####", "####  ###", "####1  #2", "#########"}, "quota = 0\n");
    for (int i = 0; i < 60 * kTicksPerSecond; i++) {
        step(world);
        CHECK(count(world, EventType::Pushed) == 0);
    }
    step(world, kRight);
    step(world, kRight);
    CHECK(until(world, EventType::Pushed, 60 * kTicksPerSecond));
    CHECK(world.player(0).alive());
}

TEST(dwarfWithRoomToWalkPushesNothing) {
    World world = makeWorld({"#############2", "#D          o 1", "##############"}, "quota = 0\n");
    for (int i = 0; i < 60 * kTicksPerSecond; i++) {
        step(world);
        CHECK(count(world, EventType::Pushed) == 0);
    }
}

TEST(furiousDwarfPushesNothing) {
    World world = makeWorld({"###o  #2", "###Do   C1", "########"}, "quota = 50\nchest_gems = 5\ndwarf_anger = 30\n");
    step(world, {false, false, true});
    CHECK(world.dwarfs()[0].furious);
    while (world.dwarfs()[0].furious) {
        CHECK(count(world, EventType::Pushed) == 0);
        step(world);
    }
    CHECK(until(world, EventType::Pushed, 60 * kTicksPerSecond));
}

TEST(theKingIsADwarfWithACrown) {
    // Side by side, a king and a dwarf do exactly the same.
    World king = makeWorld({"K . * n .C 1", "###########2"}, "quota = 0\n");
    World dwarf = makeWorld({"D . * n .C 1", "###########2"}, "quota = 0\n");
    CHECK(king.dwarfs().size() == 1 && king.dwarfs()[0].king);
    CHECK(dwarf.dwarfs().size() == 1 && !dwarf.dwarfs()[0].king);
    for (int i = 0; i < 30 * kTicksPerSecond; i++) {
        step(king);
        step(dwarf);
        CHECK(king.dwarfs()[0].pos == dwarf.dwarfs()[0].pos && king.dwarfs()[0].gems == dwarf.dwarfs()[0].gems);
    }
    CHECK(king.dwarfs()[0].king && king.chestValue() == 2);
}
