/*
 * worldtests.cpp - Rule tests for the running World.
 *
 * Every test builds a tiny cave from a few map rows (see makeWorld) and checks what
 * happens tick by tick. The rules come from the design doc, section 5.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include <set>
#include <string>
#include <vector>
#include "level.h"
#include "test.h"
#include "world.h"

namespace {
    constexpr int kWidth = 40;
    constexpr int kHeight = 20;

    // A 40 x 20 world, big enough to test the leash. rows are the cave's inside, starting at (1, 1) just inside the
    // bedrock border; whatever the rows leave out is bedrock. Bedrock is flat, so
    // nothing rolls off it and tests only see the objects they put in.
    World makeWorld(const std::vector<std::string>& rows, int playerCount = 1, const char* header = "quota = 5\n") {
        std::string text = std::string("name = Test\n") + header + "map:\n";
        text += std::string(kWidth, '#') + "\n";
        auto row = rows.begin();
        for (int y = 1; y < kHeight - 1; y++) {
            std::string line = "#";
            if (row != rows.end()) {
                line += *row++;
            }
            line.resize(kWidth, '#');
            line.back() = '#';
            text += line + "\n";
        }
        text += std::string(kWidth, '#') + "\n";

        Level level;
        LevelError error;
        const bool parsed = parseLevel(text, level, error);
        CHECK(parsed);

        World world;
        world.start(level, playerCount);
        return world;
    }

    constexpr PlayerInput kNone = {};
    constexpr PlayerInput kUp = {true, false, false, false, false};
    constexpr PlayerInput kDown = {false, true, false, false, false};
    constexpr PlayerInput kLeft = {false, false, true, false, false};
    constexpr PlayerInput kRight = {false, false, false, true, false};
    constexpr PlayerInput kAction = {false, false, false, false, true};
    constexpr PlayerInput kRightAction = {false, false, false, true, true};
    constexpr PlayerInput kLeftAction = {false, false, true, false, true};

    void step(World& world, PlayerInput p1 = kNone, PlayerInput p2 = kNone) {
        const PlayerInput inputs[kMaxPlayers] = {p1, p2};
        world.step(inputs);
    }

    void wait(World& world, int ticks) {
        for (int i = 0; i < ticks; i++) {
            step(world);
        }
    }

    TileType tile(const World& world, int x, int y) {
        return world.at(x, y).type;
    }

    // Where the first cell of this type is, in reading order; (-1, -1) if none.
    GridPos findTile(const World& world, TileType type) {
        for (int y = 0; y < world.height(); y++) {
            for (int x = 0; x < world.width(); x++) {
                if (world.at(x, y).type == type) {
                    return {x, y};
                }
            }
        }
        return {-1, -1};
    }

    int countTiles(const World& world, TileType type) {
        int count = 0;
        for (int y = 0; y < world.height(); y++) {
            for (int x = 0; x < world.width(); x++) {
                count += world.at(x, y).type == type;
            }
        }
        return count;
    }

    // Steps until an event of this type happens, at most maxTicks. Returns false if never.
    bool waitForEvent(World& world, EventType type, int maxTicks) {
        for (int i = 0; i < maxTicks; i++) {
            step(world);
            for (const Event& event : world.events()) {
                if (event.type == type) {
                    return true;
                }
            }
        }
        return false;
    }

    int countEvents(const World& world, EventType type) {
        int count = 0;
        for (const Event& event : world.events()) {
            count += event.type == type;
        }
        return count;
    }
}

// --- Players -----------------------------------------------------------------

TEST(playersStartOnTheirStarts) {
    World world = makeWorld({"12"}, 2);
    CHECK(world.player(0).alive());
    CHECK(world.player(1).alive());
    CHECK(world.player(0).pos == (GridPos{1, 1}));
    CHECK(world.player(1).pos == (GridPos{2, 1}));
}

TEST(soloPlayLeavesPlayerTwoOut) {
    World world = makeWorld({"12"}, 1);
    CHECK(world.playerCount() == 1);
    CHECK(world.player(0).alive());
    CHECK(!world.player(1).alive());
}

TEST(walkingIntoDirtDigsIt) {
    World world = makeWorld({"1.."});
    step(world, kRight);
    CHECK(world.player(0).pos == (GridPos{2, 1}));
    CHECK(world.player(0).prevPos == (GridPos{1, 1}));
    CHECK(tile(world, 2, 1) == TileType::Empty);
    CHECK(countEvents(world, EventType::Dug) == 1);
}

TEST(digEventsTellTheDirection) {
    World world = makeWorld({" 1.", "  .", "  ."});
    step(world, kRight);  // walks in
    for (const Event& event : world.events()) {
        if (event.type == EventType::Dug) {
            CHECK(event.variant == static_cast<uint8_t>(Direction::Right));
        }
    }
    step(world, {false, true, false, false, true});  // reaches down
    CHECK(world.player(0).pos == (GridPos{3, 1}));
    CHECK(countEvents(world, EventType::Dug) == 1);
    for (const Event& event : world.events()) {
        if (event.type == EventType::Dug) {
            CHECK(event.variant == static_cast<uint8_t>(Direction::Down));
        }
    }
}

TEST(wallsAndBedrockBlock) {
    World world = makeWorld({"1=", " "});
    step(world, kRight);  // brick wall
    CHECK(world.player(0).pos == (GridPos{1, 1}));
    step(world, kUp);  // the bedrock border
    CHECK(world.player(0).pos == (GridPos{1, 1}));
    step(world, kDown);
    CHECK(world.player(0).pos == (GridPos{1, 2}));
}

TEST(playersBlockEachOtherAndPlayerOneMovesFirst) {
    World world = makeWorld({"12.."}, 2);

    // Both walk right. Player 1 moves first, so it bumps into Player 2, who only then
    // moves away: Player 1 stays, Player 2 moves. This order is part of the rules.
    step(world, kRight, kRight);
    CHECK(world.player(0).pos == (GridPos{1, 1}));
    CHECK(world.player(1).pos == (GridPos{3, 1}));

    step(world, kRight);
    CHECK(world.player(0).pos == (GridPos{2, 1}));
}

TEST(walkingIntoAnEnemyIsDeadly) {
    // A Termite that doesn't step this tick (each steps at its own beat).
    World world = makeWorld({"#", "1T"});
    CHECK(world.animPhase(2, 2) % kTermiteMoveInterval == 0);
    step(world, kRight);
    CHECK(world.player(0).status == PlayerStatus::Dead);
    CHECK(countEvents(world, EventType::PlayerDied) == 1);
    CHECK(world.player(0).lunge.x == 1 && world.player(0).lunge.y == 0);  // drawn lunging into it
}

TEST(walkingAfterAnEnemyThatGetsAwayIsSafe) {
    // The Nibbler runs off left as the buddy steps after it: it isn't there any more
    // once the enemies have moved, so the buddy only bumps into the cell it left.
    World world = makeWorld({"#  N1"});
    step(world, kLeft);
    CHECK(world.player(0).alive());
    CHECK(world.player(0).pos.x == 5);
    CHECK(world.player(0).bump.x == -1);
    CHECK(tile(world, 3, 1) == TileType::Nibbler);
    step(world, kLeft);  // now the cell is free
    CHECK(world.player(0).alive());
    CHECK(world.player(0).pos.x == 4);
}

TEST(anEnemyWalkingIntoABuddyDoesntLunge) {
    World world = makeWorld({"1N"});  // it starts out facing left
    step(world);
    CHECK(world.player(0).status == PlayerStatus::Dead);
    CHECK(world.player(0).lunge.x == 0 && world.player(0).lunge.y == 0);
}

// --- Collecting ----------------------------------------------------------------

TEST(gemsCountTowardsTheQuota) {
    World world = makeWorld({"1*d"}, 1, "quota = 4\n");
    CHECK(!world.liftOpen());

    step(world, kRight);
    CHECK(world.gems() == 1);
    CHECK(tile(world, 2, 1) == TileType::Empty);
    CHECK(countEvents(world, EventType::Collected) == 1);

    step(world, kRight);
    CHECK(world.gems() == 4);
    CHECK(world.liftOpen());
}

TEST(keysAndDynamiteGoIntoTheSharedInventory) {
    World world = makeWorld({"1r!"}, 1);
    step(world, kRight);
    step(world, kRight);
    CHECK(world.hasKey(KeyColor::Red));
    CHECK(!world.hasKey(KeyColor::Blue));
    CHECK(world.dynamite() == 1);
}

TEST(aLevelWithoutQuotaHasItsLiftOpen) {
    World world = makeWorld({"1"}, 1, "quota = 0\n");
    CHECK(world.liftOpen());
}

// --- Pushing -------------------------------------------------------------------

TEST(boulderIsPushedSidewaysIntoEmptyCave) {
    World world = makeWorld({"1o "});
    step(world, kRight);
    CHECK(world.player(0).pos == (GridPos{2, 1}));
    CHECK(tile(world, 3, 1) == TileType::Boulder);
    CHECK(world.movedFrom(3, 1) == (GridPos{-1, 0}));
    CHECK(countEvents(world, EventType::Pushed) == 1);

    step(world, kRight);  // bedrock behind it now
    CHECK(world.player(0).pos == (GridPos{2, 1}));
    CHECK(tile(world, 3, 1) == TileType::Boulder);
}

TEST(nutsAndBombsArePushedLikeBoulders) {
    World nut = makeWorld({"1n "});
    step(nut, kRight);
    CHECK(nut.player(0).pos == (GridPos{2, 1}));
    CHECK(tile(nut, 3, 1) == TileType::Nut);
    CHECK(countEvents(nut, EventType::Pushed) == 1);

    World bomb = makeWorld({"1@ "});
    step(bomb, kRight);
    CHECK(tile(bomb, 3, 1) == TileType::Bomb);
}

TEST(boulderCantBePushedIntoDirtOrUpwards) {
    World world = makeWorld({"1o."});
    step(world, kRight);
    CHECK(world.player(0).pos == (GridPos{1, 1}));
    CHECK(tile(world, 2, 1) == TileType::Boulder);

    World below = makeWorld({"o", "1"});
    step(below, kUp);
    CHECK(below.player(0).pos == (GridPos{1, 2}));
    CHECK(tile(below, 1, 1) == TileType::Boulder);
}

TEST(boulderPushedOverAGapFallsInsteadOfBeingPushedOn) {
    // Keeping on pushing doesn't carry it across the gap: it drops into it.
    World world = makeWorld({"1o  ", "## #", "## #"});
    step(world, kRight);
    CHECK(tile(world, 3, 1) == TileType::Boulder);
    step(world, kRight);
    CHECK(tile(world, 4, 1) == TileType::Empty);
    CHECK(tile(world, 3, 2) == TileType::Boulder);
    CHECK(world.player(0).pos == (GridPos{2, 1}));
    CHECK(world.player(0).strain == (GridPos{0, 0}));  // it isn't stuck, it's falling
}

TEST(boulderPushedOutOverAnEnemyCrushesIt) {
    // The Nibbler is shut in below: the boulder doesn't just sit on it.
    World world = makeWorld({"1o  ", "##N#", "####"});
    step(world, kRight);
    CHECK(tile(world, 3, 1) == TileType::Boulder);
    CHECK(countEvents(world, EventType::Exploded) == 0);
    step(world, kLeft);  // it lands next tick: time to step back
    CHECK(countEvents(world, EventType::Exploded) == 1);
    CHECK(tile(world, 3, 2) == TileType::Explosion);
    CHECK(world.player(0).alive());
}

TEST(aBoulderPushedOverAnEnemyThatRunsOffDropsIn) {
    World world = makeWorld({"1o   ", "##N  ", "#####"}, 1, "quota = 1\n");
    // Wait till the Nibbler is about to run off to the right: then push.
    for (int i = 0; i < 20 * kNibblerPauseMaxTicks && tile(world, 3, 2) == TileType::Nibbler; i++) {
        World probe = world;
        step(probe, kRight);
        step(probe);
        if (tile(probe, 3, 2) == TileType::Boulder) {
            CHECK(countEvents(probe, EventType::Exploded) == 0);  // it got away; the boulder dropped in
            return;
        }
        step(world);
    }
}

TEST(boulderOverGooCantBePushedOn) {
    World world = makeWorld({"1o  ", "## ~"});
    step(world, kRight);
    step(world, kRight);
    CHECK(tile(world, 4, 1) == TileType::Empty);
    CHECK(tile(world, 3, 1) == TileType::Empty);  // swallowed
}

TEST(pushedBombDropsAndExplodes) {
    // The bomb is pushed over a hole, drops, lands on dirt and goes off, right next
    // to the player who pushed it.
    World world = makeWorld({"1@ ", "## ", "##."});
    step(world, kRight);
    CHECK(tile(world, 3, 1) == TileType::Bomb);
    step(world);
    CHECK(tile(world, 3, 2) == TileType::Bomb);
    CHECK(world.player(0).alive());
    step(world);
    CHECK(countEvents(world, EventType::Exploded) == 1);
    CHECK(tile(world, 3, 2) == TileType::Explosion);
    CHECK(!world.player(0).alive());
}

// --- Gravity and rolling ---------------------------------------------------------

TEST(boulderFallsOneCellPerTickAndLands) {
    World world = makeWorld({"o#1", " ", " "});
    step(world);
    CHECK(tile(world, 1, 1) == TileType::Empty);
    CHECK(tile(world, 1, 2) == TileType::Boulder);
    CHECK(world.isFalling(1, 2));
    CHECK(world.movedFrom(1, 2) == (GridPos{0, -1}));

    step(world);
    CHECK(tile(world, 1, 3) == TileType::Boulder);

    step(world);
    CHECK(tile(world, 1, 3) == TileType::Boulder);
    CHECK(!world.isFalling(1, 3));
    CHECK(countEvents(world, EventType::Landed) == 1);
}

TEST(gemsFallToo) {
    World world = makeWorld({"*#1", " "});
    step(world);
    CHECK(tile(world, 1, 2) == TileType::Emerald);
}

TEST(boulderRollsOffRoundedThingsLeftFirst) {
    World world = makeWorld({" o #1", " o ", "###"});
    step(world);
    CHECK(tile(world, 1, 1) == TileType::Boulder);
    CHECK(tile(world, 2, 1) == TileType::Empty);
    CHECK(world.movedFrom(1, 1) == (GridPos{1, 0}));
    step(world);
    CHECK(tile(world, 1, 2) == TileType::Boulder);
}

TEST(boulderRollsRightWhenLeftIsBlocked) {
    World world = makeWorld({" o #1", ".= "});
    step(world);
    CHECK(tile(world, 3, 1) == TileType::Boulder);
    step(world);
    CHECK(tile(world, 3, 2) == TileType::Boulder);
}

TEST(nothingRollsOffFlatThings) {
    World world = makeWorld({" o  o #1", " . #T# "});
    wait(world, 3);
    CHECK(tile(world, 2, 1) == TileType::Boulder);  // on dirt
    CHECK(tile(world, 5, 1) == TileType::Boulder);  // on an enemy
}

TEST(boulderNeedsRoomBelowTheSideToRoll) {
    World world = makeWorld({" o #1", ".o."});
    wait(world, 3);
    CHECK(tile(world, 2, 1) == TileType::Boulder);
}

// --- Crushing ------------------------------------------------------------------

TEST(restingBoulderAbovePlayerIsSafe) {
    World world = makeWorld({"o", "1"});
    wait(world, 5);
    CHECK(world.player(0).alive());
    CHECK(tile(world, 1, 1) == TileType::Boulder);
}

TEST(fallingBoulderCrushesPlayer) {
    World world = makeWorld({"o", " ", "1"});
    step(world);
    CHECK(world.player(0).alive());
    step(world);
    CHECK(!world.player(0).alive());
    CHECK(countEvents(world, EventType::PlayerDied) == 1);

    // The boulder carries on into the cell the player was in.
    step(world);
    CHECK(tile(world, 1, 3) == TileType::Boulder);
}

TEST(walkingAwayFromUnderABoulderIsSafe) {
    // Stepping out from under a boulder sets it falling, but the player is gone by
    // the time it comes down.
    World world = makeWorld({"o", "1 ", "  "});
    step(world, kRight);
    CHECK(tile(world, 1, 2) == TileType::Boulder);
    wait(world, 3);
    CHECK(world.player(0).alive());
}

TEST(steppingUnderAFallingBoulderIsDeadly) {
    World world = makeWorld({"o#", " #", " 1"});
    step(world, kLeft);  // the player steps into the boulder's path as it starts to fall
    CHECK(world.player(0).alive());
    step(world);
    CHECK(!world.player(0).alive());
}

TEST(rollingBoulderCrushesToo) {
    World world = makeWorld({" o #", " o ", "1##"});
    step(world);  // rolls left
    step(world);  // falls into (1, 2), right above the player
    CHECK(tile(world, 1, 2) == TileType::Boulder);
    step(world);
    CHECK(!world.player(0).alive());
}

TEST(fallingBoulderCracksNut) {
    World world = makeWorld({"o#1", " ", "n"});
    wait(world, 2);
    CHECK(tile(world, 1, 3) == TileType::Emerald);
    CHECK(countEvents(world, EventType::Cracked) == 1);
}

TEST(restingBoulderLeavesNutAlone) {
    World world = makeWorld({"o#1", "n"});
    wait(world, 3);
    CHECK(tile(world, 1, 2) == TileType::Nut);
}

TEST(fallingBoulderSmashesDiamondAndFallsOn) {
    World world = makeWorld({"o#1", " ", "d", "="});
    wait(world, 2);
    CHECK(tile(world, 1, 3) == TileType::Empty);
    CHECK(countEvents(world, EventType::Smashed) == 1);
    wait(world, 1);
    CHECK(tile(world, 1, 3) == TileType::Boulder);
}

TEST(fallingBoulderLeavesEmeraldsAlone) {
    World world = makeWorld({"o#1", " ", "*"});
    wait(world, 3);
    CHECK(tile(world, 1, 3) == TileType::Emerald);
    CHECK(tile(world, 1, 2) == TileType::Boulder);
}

TEST(restingBoulderLeavesDiamondAlone) {
    World world = makeWorld({"o#1", "d"});
    wait(world, 3);
    CHECK(tile(world, 1, 2) == TileType::Diamond);
}

TEST(onlyBouldersSmashDiamonds) {
    World world = makeWorld({"*#1", " ", "d"});
    wait(world, 3);
    CHECK(tile(world, 1, 3) == TileType::Diamond);
}

TEST(onlyBouldersCrackNuts) {
    World world = makeWorld({"d#1", " ", "n"});
    wait(world, 3);
    CHECK(tile(world, 1, 3) == TileType::Nut);
}

// --- Bombs and explosions --------------------------------------------------------

TEST(bombExplodesWhenItLands) {
    World world = makeWorld({"@##1", " ", "."});
    step(world);
    CHECK(tile(world, 1, 2) == TileType::Bomb);
    step(world);
    CHECK(countEvents(world, EventType::Exploded) == 1);
    CHECK(tile(world, 1, 2) == TileType::Explosion);
    CHECK(tile(world, 1, 3) == TileType::Explosion);  // the dirt it landed on
    CHECK(tile(world, 0, 2) == TileType::Bedrock);    // the border survives
    CHECK(world.timerAt(1, 2) == kExplosionTicks);

    // The cloud blocks the cell for a while, then clears.
    wait(world, kExplosionTicks - 1);
    CHECK(tile(world, 1, 2) == TileType::Explosion);
    step(world);
    CHECK(tile(world, 1, 2) == TileType::Empty);
}

TEST(restingBombStaysPut) {
    World world = makeWorld({"@##1", "."});
    wait(world, 5);
    CHECK(tile(world, 1, 1) == TileType::Bomb);
}

TEST(boulderFallingOnBombSetsItOff) {
    World world = makeWorld({"o##1", " ", "@", "."});
    step(world);
    step(world);
    CHECK(countEvents(world, EventType::Exploded) == 1);
    CHECK(tile(world, 1, 3) == TileType::Explosion);
    CHECK(tile(world, 1, 2) == TileType::Explosion);  // the boulder went with it
}

TEST(explosionSparesLiftAndKillsPlayers) {
    World world = makeWorld({"@#", " 1", ".X"});
    step(world);
    step(world);
    CHECK(countEvents(world, EventType::Exploded) == 1);
    CHECK(!world.player(0).alive());
    CHECK(tile(world, 2, 3) == TileType::Lift);
    CHECK(tile(world, 2, 1) == TileType::Bedrock);
    CHECK(tile(world, 1, 3) == TileType::Explosion);
}

TEST(explosionsDontBreakDoors) {
    // Only buddies go through doors: a blast leaves them standing, so nothing else
    // ever gets through.
    World world = makeWorld({"@R  1", "     ", ".    "});
    step(world);
    step(world);  // the bomb lands and goes off, next to the door
    CHECK(countEvents(world, EventType::Exploded) == 1);
    CHECK(tile(world, 2, 1) == TileType::Door);
    CHECK(tile(world, 2, 2) == TileType::Explosion);
}

TEST(chainReactionsSpreadOneTickAtATime) {
    World world = makeWorld({"o###1", " ####", "@@@##"});
    step(world);
    step(world);  // the boulder lands on the first bomb
    CHECK(countEvents(world, EventType::Exploded) == 1);
    CHECK(tile(world, 1, 3) == TileType::Explosion);
    CHECK(tile(world, 2, 3) == TileType::Bomb);  // caught: goes off next tick
    CHECK(tile(world, 3, 3) == TileType::Bomb);

    step(world);
    CHECK(countEvents(world, EventType::Exploded) == 1);
    CHECK(tile(world, 2, 3) == TileType::Explosion);
    CHECK(tile(world, 3, 3) == TileType::Bomb);

    step(world);
    CHECK(countEvents(world, EventType::Exploded) == 1);
    CHECK(tile(world, 3, 3) == TileType::Explosion);
    CHECK(world.player(0).alive());
}

TEST(enemiesKeepTheirOwnAnimPhaseAsTheyMove) {
    World world = makeWorld({"1   ", "F  #", "    ", "  F "}, 1, "quota = 1\n");
    const int first = world.animPhase(1, 2);
    const int second = world.animPhase(3, 4);
    CHECK(first != second);  // not all in step
    step(world);
    for (int y = 1; y < 6; y++) {
        for (int x = 1; x < 6; x++) {
            if (tile(world, x, y) == TileType::Flutter) {
                CHECK(world.animPhase(x, y) == first || world.animPhase(x, y) == second);
            }
        }
    }
}

TEST(termitesStepAtTheirOwnBeat) {
    // Two Termites chasing the player, one with an even phase and one with an odd
    // one: each steps every other tick, but never both in the same tick.
    World world = makeWorld({"1     ", "      ", "      ", "T     ", "      ", "     T"}, 1, "quota = 1\n");
    CHECK(world.animPhase(1, 4) % 2 != world.animPhase(6, 6) % 2);
    int steps = 0;
    for (int i = 0; i < 4; i++) {
        step(world);
        int moved = 0;
        for (int y = 1; y <= 6; y++) {
            for (int x = 1; x <= 6; x++) {
                const GridPos from = world.movedFrom(x, y);
                moved += tile(world, x, y) == TileType::Termite && (from.x != 0 || from.y != 0);
            }
        }
        CHECK(moved == 1);
        steps += moved;
    }
    CHECK(steps == 4);
}

TEST(crushedEnemyExplodes) {
    World world = makeWorld({"#o#1", "# #", ".T.", "..."});
    step(world);
    step(world);
    CHECK(countEvents(world, EventType::Exploded) == 1);
    CHECK(tile(world, 2, 3) == TileType::Explosion);
    CHECK(tile(world, 2, 2) == TileType::Explosion);  // the boulder that crushed it
    wait(world, kExplosionTicks);
    CHECK(tile(world, 2, 3) == TileType::Empty);
    CHECK(tile(world, 1, 4) == TileType::Empty);
}

TEST(glimmerbugBurstsIntoGems) {
    // The bug sits walled in; a bomb drops next to it and the blast sets it off.
    World world = makeWorld({"@#1", " #", ".L.", "..."});
    wait(world, 3 + kExplosionTicks);
    CHECK(tile(world, 2, 3) == TileType::Diamond);
    CHECK(tile(world, 1, 3) == TileType::Emerald);
    CHECK(tile(world, 3, 4) == TileType::Emerald);
    CHECK(tile(world, 1, 2) == TileType::Emerald);
    CHECK(tile(world, 2, 2) == TileType::Bedrock);  // bedrock stays bedrock
}

TEST(aGlimmerbugTouchingMossBurstsIntoGems) {
    World world = makeWorld({"    #1", " mL  ", "     "});
    CHECK(waitForEvent(world, EventType::Exploded, 2));
    wait(world, kExplosionTicks + 1);
    CHECK(tile(world, 3, 2) == TileType::Diamond);
    CHECK(tile(world, 4, 2) == TileType::Emerald);
}

TEST(aNibblerDoesntMindMoss) {
    // As in the original: it runs along beside the moss and comes to no harm.
    World world = makeWorld({"    #1", " mN  ", "     "}, 1, "quota = 1\nmoss_time = 999\n");
    wait(world, 2 * kNibblerPauseMaxTicks);
    CHECK(countEvents(world, EventType::Exploded) == 0);
    CHECK(countTiles(world, TileType::Nibbler) == 1);
}

TEST(nibblerLeavesTheLevelsSurprise) {
    World world = makeWorld({"#o#1", "# #", ".N.", "..."}, 1, "quota = 1\nsurprise = o.o/!d!/ r.\n");
    wait(world, 2 + kExplosionTicks);
    CHECK(tile(world, 2, 2) == TileType::Dirt);
    CHECK(tile(world, 1, 3) == TileType::Dynamite);
    CHECK(tile(world, 2, 3) == TileType::Diamond);
    CHECK(tile(world, 2, 4) == TileType::Key);
    CHECK(tile(world, 1, 4) == TileType::Empty);
}

TEST(enemyCaughtInAnExplosionExplodesNextTick) {
    World world = makeWorld({"o###1", " ####", "@T..", "...."});
    step(world);
    step(world);
    CHECK(tile(world, 2, 3) == TileType::Termite);
    step(world);
    CHECK(countEvents(world, EventType::Exploded) == 1);
    CHECK(tile(world, 3, 3) == TileType::Explosion);
}

// --- Death -----------------------------------------------------------------------

TEST(aDeathEndsTheLevel) {
    World world = makeWorld({"1.~"});
    step(world, kRight);
    step(world, kRight);  // into the goo
    CHECK(world.player(0).status == PlayerStatus::Dead);
    CHECK(world.result() == LevelResult::Failed);
    CHECK(countEvents(world, EventType::PlayerDied) == 1);
}

TEST(inTwoPlayerTheBuddyPlaysOnAlone) {
    World world = makeWorld({"1  ", "2~"}, 2);
    step(world, kNone, kRight);  // Player 2 walks into the goo
    CHECK(world.player(1).status == PlayerStatus::Dead);
    CHECK(world.result() == LevelResult::Playing);
    step(world, kRight);
    CHECK(world.player(0).pos == (GridPos{2, 1}));
}

TEST(inTwoPlayerTheLevelFailsOnceBothBuddiesDied) {
    World world = makeWorld({"1~ ", "2~"}, 2);
    step(world, kNone, kRight);
    CHECK(world.result() == LevelResult::Playing);
    step(world, kRight);
    CHECK(world.result() == LevelResult::Failed);
}

TEST(theBuddyLeftAloneCanStillWinTheLevel) {
    World world = makeWorld({"1X ", "2~"}, 2, "quota = 0\n");
    step(world, kNone, kRight);  // Player 2 walks into the goo
    step(world, kRight);         // Player 1 walks into the lift
    CHECK(world.result() == LevelResult::Complete);
}

TEST(aDeathAfterTheBuddyGotOutStillWinsTheLevel) {
    World world = makeWorld({"12X", " ~"}, 2, "quota = 0\n");
    step(world, kNone, kRight);
    CHECK(world.player(1).status == PlayerStatus::Exited);
    CHECK(world.result() == LevelResult::Playing);
    step(world, kDown);
    step(world, kRight);  // Player 1 walks into the goo
    CHECK(world.result() == LevelResult::Complete);
}

TEST(theCaveGoesOnAfterADeath) {
    World world = makeWorld({"1~ o", "    ", "    "});
    step(world, kRight);
    CHECK(world.result() == LevelResult::Failed);
    wait(world, 2);
    CHECK(tile(world, 4, 3) == TileType::Boulder);
}

// --- The leash -------------------------------------------------------------------

TEST(leashKeepsPlayersOnOneScreenSideways) {
    World world = makeWorld({"12                              "}, 2);
    for (int i = 0; i < kLeashWidth + 2; i++) {
        step(world, kNone, kRight);
    }
    CHECK(world.player(1).pos == (GridPos{kLeashWidth, 1}));
    CHECK(world.player(1).bump == (GridPos{1, 0}));
    CHECK(countEvents(world, EventType::LeashBlocked) == 1);

    step(world, kRight);  // moving closer is always fine
    CHECK(world.player(0).pos == (GridPos{2, 1}));
    CHECK(world.player(1).bump == (GridPos{0, 0}));
}

TEST(leashKeepsPlayersOnOneScreenUpAndDown) {
    World world =
        makeWorld({"12", "# ", "# ", "# ", "# ", "# ", "# ", "# ", "# ", "# ", "# ", "# ", "# ", "# ", "# "}, 2);
    for (int i = 0; i < 15; i++) {
        step(world, kNone, kDown);
    }
    CHECK(world.player(1).pos == (GridPos{2, kLeashHeight}));
}

// --- Reach -----------------------------------------------------------------------

TEST(reachCollectsWithoutMoving) {
    World world = makeWorld({"1*"});
    step(world, kRightAction);
    CHECK(world.gems() == 1);
    CHECK(tile(world, 2, 1) == TileType::Empty);
    CHECK(world.player(0).pos == (GridPos{1, 1}));
}

TEST(reachDigsAndPushesWithoutMoving) {
    World world = makeWorld({"1.", "o "});
    step(world, kRightAction);
    CHECK(tile(world, 2, 1) == TileType::Empty);
    CHECK(world.player(0).pos == (GridPos{1, 1}));

    World pushing = makeWorld({"1o "});
    step(pushing, kRightAction);
    CHECK(tile(pushing, 3, 1) == TileType::Boulder);
    CHECK(pushing.player(0).pos == (GridPos{1, 1}));
}

TEST(dirtUnderABoulderCanBeDugFromEitherSide) {
    // Reaching for the dirt a boulder rests on digs it, from the left or the right;
    // the boulder then drops through.
    World fromLeft = makeWorld({" o", "1.", "# "});
    step(fromLeft, kRightAction);
    CHECK(tile(fromLeft, 2, 2) == TileType::Boulder);
    World fromRight = makeWorld({"o ", ".1", " #"});
    step(fromRight, kLeftAction);
    CHECK(tile(fromRight, 1, 2) == TileType::Boulder);
    // Walking in digs it too (and the buddy then stands under the boulder).
    World walking = makeWorld({" o", "1.", "# "});
    step(walking, kRight);
    CHECK(walking.player(0).pos == (GridPos{2, 2}));
}

TEST(reachGrabsTheGemUnderABoulderSafely) {
    // The classic: the emerald below is grabbed, the boulder above it drops into the
    // gap, and the player standing beside it is fine.
    World world = makeWorld({" o", "1*"});
    step(world, kRightAction);
    CHECK(world.gems() == 1);
    wait(world, 2);
    CHECK(tile(world, 2, 2) == TileType::Boulder);
    CHECK(world.player(0).alive());
}

TEST(reachingTowardsAnEnemyIsSafe) {
    World world = makeWorld({"#", "1T"});
    CHECK(world.animPhase(2, 2) % kTermiteMoveInterval == 0);  // it stays put this tick
    step(world, kRightAction);
    CHECK(world.player(0).alive());
}

// --- Dynamite --------------------------------------------------------------------

TEST(dynamiteIsPlacedWhenTheButtonIsLetGoAndExplodesAfterItsFuse) {
    World world = makeWorld({"1!   "});
    step(world, kRight);  // pick it up
    CHECK(world.dynamite() == 1);

    step(world, kAction);
    CHECK(world.dynamite() == 1);  // not yet: it might turn into a reach
    step(world);
    CHECK(world.dynamite() == 0);
    CHECK(tile(world, 2, 1) == TileType::Dynamite);
    CHECK(world.isLit(2, 1));
    CHECK(countEvents(world, EventType::DynamitePlaced) == 1);

    step(world, kRight);
    step(world, kRight);  // two cells away: out of the blast
    wait(world, kDynamiteFuseTicks - 3);
    CHECK(tile(world, 2, 1) == TileType::Dynamite);
    step(world);
    CHECK(countEvents(world, EventType::Exploded) == 1);
    CHECK(tile(world, 2, 1) == TileType::Explosion);
    CHECK(world.player(0).alive());
}

TEST(aReachWhileGoingThroughADoorDropsNoDynamite) {
    World world = makeWorld({"1!rR .."});
    step(world, kRight);  // the dynamite
    step(world, kRight);  // the key
    step(world, kRight);  // through the door
    CHECK(world.player(0).doorTicks > 0);
    step(world, kRightAction);  // a reach, still on the way through: ignored
    step(world);  // let go
    CHECK(world.dynamite() == 1);
    CHECK(tile(world, 5, 1) == TileType::Empty);
    CHECK(countEvents(world, EventType::DynamitePlaced) == 0);
}

TEST(holdingActionAloneDoesNothing) {
    World world = makeWorld({"1  "});
    for (int i = 0; i < 10 * kTicksPerSecond; i++) {
        step(world, kAction);
    }
    CHECK(world.player(0).alive());
    CHECK(countEvents(world, EventType::PlayerDied) == 0);
}

TEST(aReachNeverDropsDynamite) {
    World world = makeWorld({"1!*"});
    step(world, kRight);
    step(world, kRightAction);  // reach for the emerald
    step(world);                // let go
    CHECK(world.gems() == 1);
    CHECK(world.dynamite() == 1);
    CHECK(tile(world, 2, 1) == TileType::Empty);
}

TEST(holdingTheButtonPlacesOnlyOneStick) {
    World world = makeWorld({"1!! "});
    step(world, kRight);
    step(world, kRight);
    CHECK(world.dynamite() == 2);

    for (int i = 0; i < 5; i++) {
        step(world, kAction);
    }
    step(world);
    CHECK(world.dynamite() == 1);
}

TEST(burningDynamiteCantBePickedUp) {
    World world = makeWorld({"1!  "});
    step(world, kRight);
    step(world, kAction);
    step(world, kRight);  // let go (placed) and walk off in the same tick
    CHECK(tile(world, 2, 1) == TileType::Dynamite);
    step(world, kLeft);  // walking into it: blocked
    CHECK(world.player(0).pos == (GridPos{3, 1}));
    step(world, kLeftAction);  // reaching for it: nothing
    CHECK(world.dynamite() == 0);
    CHECK(tile(world, 2, 1) == TileType::Dynamite);
}

TEST(noDynamiteNothingToPlace) {
    World world = makeWorld({"1 "});
    step(world, kAction);
    step(world);
    CHECK(tile(world, 1, 1) == TileType::Empty);
    CHECK(world.events().empty());
}

// --- Enemies ---------------------------------------------------------------------

TEST(termiteChasesThePlayerAtHalfSpeed) {
    World world = makeWorld({"1    T"});
    step(world);
    CHECK(tile(world, 6, 1) == TileType::Termite);  // it only moves every other tick
    step(world);
    CHECK(tile(world, 5, 1) == TileType::Termite);
    CHECK(world.movedFrom(5, 1) == (GridPos{1, 0}));
}

TEST(termiteTriesTheOtherWayWhenBlocked) {
    World world = makeWorld({"1  ", "   ", " =T"});
    wait(world, 2);
    CHECK(tile(world, 3, 2) == TileType::Termite);  // left is a wall: up instead
}

TEST(termiteCatchesThePlayer) {
    World world = makeWorld({"1 T"});
    wait(world, 2);
    CHECK(world.player(0).alive());
    wait(world, 2);
    CHECK(!world.player(0).alive());
    CHECK(tile(world, 1, 1) == TileType::Termite);
}

TEST(termitesChaseTheNearestPlayer) {
    World world = makeWorld({"1    ", "     ", "    2", " T   "}, 2);
    wait(world, 2);
    CHECK(tile(world, 2, 3) == TileType::Termite);  // up, towards Player 1
}

TEST(termitesGoSidewaysFirstIfTheLevelSaysSo) {
    for (const bool sideways : {false, true}) {
        // The player is farther up than to the left.
        World world = makeWorld({"1    ", "     ", "     ", "     ", "  T  "}, 1,
                                sideways ? "quota = 1\ntermites = sideways\n" : "quota = 1\ntermites = direct\n");
        wait(world, 2);
        CHECK(tile(world, sideways ? 2 : 3, sideways ? 5 : 4) == TileType::Termite);
        wait(world, 4);
        if (sideways) {  // right below, and then up
            CHECK(tile(world, 1, 4) == TileType::Termite);
        }
    }
}

TEST(termiteWaitsForTheBoulderAboveAHoleInsteadOfClimbingIn) {
    // The Termite waits under a dirt cap with a boulder on it; the buddy reaches for
    // the cap on a tick the Termite moves. It doesn't take the hole: the boulder does.
    World world = makeWorld({"o   ", ".1  ", "T#  "});
    step(world);
    step(world, {false, false, true, false, true});  // reaches left, for the cap
    CHECK(tile(world, 1, 3) == TileType::Termite);
    CHECK(tile(world, 1, 2) == TileType::Boulder);
    step(world, kRight);  // step back; the boulder lands on the Termite
    CHECK(countEvents(world, EventType::Exploded) == 1);
    CHECK(world.player(0).alive());
}

TEST(termiteWalksIntoGoo) {
    World world = makeWorld({"1  ~T"});
    CHECK(waitForEvent(world, EventType::Swallowed, kTermiteMoveInterval));
    CHECK(tile(world, 5, 1) == TileType::Empty);
    CHECK(tile(world, 4, 1) == TileType::GooPool);
}

TEST(flutterTurnsLeftAndGlimmerbugTurnsRight) {
    // With a rock nearby, both turn towards their wall side. They start facing left.
    World flutter = makeWorld({"    #1", " F  ", "  # "});
    step(flutter);
    CHECK(tile(flutter, 2, 3) == TileType::Flutter);

    World bug = makeWorld({"  # #1", " L  ", "    "});
    step(bug);
    CHECK(tile(bug, 2, 1) == TileType::Glimmerbug);
}

TEST(aWallFollowerFliesStraightInTheOpen) {
    // Nothing around it: no wall to follow, so it doesn't circle on the spot but
    // flies straight on, until it finds one, and follows that.
    World world = makeWorld({"         #1", "         ", "       F ", "         ", "         "});
    step(world);
    CHECK(tile(world, 7, 3) == TileType::Flutter);
    wait(world, 4);
    CHECK(tile(world, 3, 3) == TileType::Flutter);
    wait(world, 2);
    CHECK(tile(world, 1, 3) == TileType::Flutter);  // at the wall
    wait(world, 2);
    CHECK(tile(world, 1, 2) == TileType::Flutter);  // turns, and follows it, wall on its left
}

TEST(flutterFollowsTheWallAroundAPillar) {
    World world = makeWorld({"F  #1", " # #", "   #"});
    const GridPos path[] = {{1, 2}, {1, 3}, {2, 3}, {3, 3}, {3, 2}, {3, 1}, {2, 1}, {1, 1}};
    for (const GridPos& pos : path) {
        step(world);
        CHECK(findTile(world, TileType::Flutter) == pos);
    }
}

TEST(aWallFollowerDoesntCircleNextToALooseRock) {
    // The rock is diagonal to where they start, but not on a corner they're going
    // round: so they fly on to the wall, instead of circling in a 2x2 square.
    World flutter = makeWorld({"         #1", "    #    ", "     F   ", "         ", "         "});
    wait(flutter, 5);
    CHECK(tile(flutter, 1, 3) == TileType::Flutter);

    World bug = makeWorld({"         #1", "         ", "     L   ", "    #    ", "         "});
    wait(bug, 5);
    CHECK(tile(bug, 1, 3) == TileType::Glimmerbug);
}

TEST(aWallFollowerGrabsAPlayerNextToIt) {
    // Its wall would lead it straight on to the left, but the player is in a pocket
    // right beside it, on its open side.
    World flutter = makeWorld({"####1#", "    F ", "######"});
    step(flutter);
    CHECK(!flutter.player(0).alive());
    CHECK(tile(flutter, 5, 1) == TileType::Flutter);

    World bug = makeWorld({"######", "    L ", "####1#"});
    step(bug);
    CHECK(!bug.player(0).alive());
    CHECK(tile(bug, 5, 3) == TileType::Glimmerbug);
}

TEST(aWallFollowerDoesntChaseAPlayerWhoRuns) {
    // A cell further back in the pocket, the player is out of reach: it flies past.
    World world = makeWorld({"####1#", "#### #", "    F ", "######"});
    wait(world, 2);
    CHECK(world.player(0).alive());
    CHECK(tile(world, 3, 3) == TileType::Flutter);

    // Right behind the player, it can't grab one who keeps walking.
    World chase = makeWorld({"######", "   1F ", "######"});
    step(chase, kLeft);
    step(chase, kLeft);
    CHECK(chase.player(0).alive());
    CHECK(tile(chase, 3, 2) == TileType::Flutter);
}

TEST(aWallFollowerTurnsBackInTwoQuarterTurns) {
    // A Flutter at the end of a dead-end tunnel, facing the end: it turns right on
    // the spot (up), right again (back along the tunnel), and only then moves.
    World world = makeWorld({"#####1", "F   #", "#####"});
    step(world);
    CHECK(tile(world, 1, 2) == TileType::Flutter);
    CHECK(world.facing(1, 2) == Direction::Up);
    CHECK(world.turnedBy(1, 2) == 1);
    CHECK(!world.isShutIn(1, 2));
    step(world);
    CHECK(tile(world, 1, 2) == TileType::Flutter);
    CHECK(world.facing(1, 2) == Direction::Right);
    step(world);
    CHECK(tile(world, 2, 2) == TileType::Flutter);
    CHECK(world.turnedBy(2, 2) == 0);
}

TEST(enemiesDontDig) {
    World world = makeWorld({"...#1", ".F.", "..."});
    wait(world, 4);
    CHECK(tile(world, 2, 2) == TileType::Flutter);
}

TEST(shutInWallFollowersTurnOnTheSpotNowAndThen) {
    // Shut in by dirt, a Flutter turns right every kSpinTicks and a Glimmerbug left,
    // scrabbling in between. They start facing left.
    World world = makeWorld({"...#1", ".F.", "..."});
    const Direction flutterTurns[] = {Direction::Up, Direction::Right, Direction::Down, Direction::Left};
    for (Direction direction : flutterTurns) {
        for (int i = 1; i < kSpinTicks; i++) {
            const Direction before = world.facing(2, 2);
            step(world);
            CHECK(world.isShutIn(2, 2));
            CHECK(world.turnedBy(2, 2) == 0);
            CHECK(world.facing(2, 2) == before);
        }
        step(world);
        CHECK(world.facing(2, 2) == direction);
        CHECK(world.turnedBy(2, 2) == 1);
    }

    World bug = makeWorld({"...#1", ".L.", "..."});
    const Direction bugTurns[] = {Direction::Down, Direction::Right, Direction::Up, Direction::Left};
    for (Direction direction : bugTurns) {
        wait(bug, kSpinTicks);
        CHECK(bug.facing(2, 2) == direction);
        CHECK(bug.turnedBy(2, 2) == -1);
    }
}

TEST(aTermiteOrNibblerWalledInIsShutIn) {
    // Walled in by dirt, they scrabble at the walls like wall followers do.
    World world = makeWorld({"...#1", ".T.", "...", ".N.", "..."});
    step(world);
    CHECK(world.isShutIn(2, 2));
    CHECK(world.isShutIn(2, 4));
}

TEST(aFreedEnemyWaitsAMomentBeforeMoving) {
    // A buddy digs through to a Termite walled in by dirt: it doesn't catch them
    // straight away, so they can step back.
    World world = makeWorld({"1.T", "###"});
    step(world);
    CHECK(world.isShutIn(3, 1));
    step(world, kRight);
    CHECK(world.player(0).pos == (GridPos{2, 1}));
    wait(world, kFreedWaitTicks - 1);
    CHECK(world.player(0).alive());
    CHECK(tile(world, 3, 1) == TileType::Termite);
    wait(world, 2 * kTermiteMoveInterval);
    CHECK(!world.player(0).alive());  // it does come for them in the end
}

TEST(aTermiteWithAWayOutIsntShutIn) {
    World world = makeWorld({"...#1", ".T ", "..."});
    step(world);
    const GridPos termite = findTile(world, TileType::Termite);
    CHECK(termite.x >= 0);
    CHECK(!world.isShutIn(termite.x, termite.y));
}

TEST(aWallFollowerThatMovesIsntShutIn) {
    World world = makeWorld({"    #1", " F  ", "  # "});
    step(world);
    CHECK(world.turnedBy(2, 3) == -1);  // it turned left, into the cell below
    CHECK(!world.isShutIn(2, 3));
}

TEST(aFallingBoulderHitsAnEnemyBeforeItGetsAway) {
    // The Flutter steps under the falling boulder just as it falls in above it. The
    // Flutter is scanned first, but it doesn't get away.
    World world = makeWorld({"#o###1", "# ###", "# F #", "#####"});
    step(world);
    CHECK(tile(world, 2, 2) == TileType::Boulder);
    CHECK(tile(world, 2, 3) == TileType::Flutter);
    step(world);
    CHECK(countTiles(world, TileType::Flutter) == 0);
}

TEST(aRestingBoulderDoesntHitAnEnemy) {
    // Only falling things hit: one that lies on an enemy's head stays put, and
    // falls once the enemy has moved on.
    World world = makeWorld({"# o##1", "# F #", "#####"});
    step(world);
    CHECK(tile(world, 2, 2) == TileType::Flutter);
    step(world);
    CHECK(tile(world, 3, 2) == TileType::Boulder);
    CHECK(countTiles(world, TileType::Flutter) == 1);
}

TEST(nibblerEatsGemsInItsWay) {
    World world = makeWorld({"#**N#1"});
    step(world);
    CHECK(tile(world, 3, 1) == TileType::Nibbler);
    CHECK(countEvents(world, EventType::Eaten) == 1);
    step(world);
    CHECK(tile(world, 2, 1) == TileType::Nibbler);
    CHECK(countTiles(world, TileType::Emerald) == 0);
    CHECK(world.gems() == 0);
}

TEST(nibblerPausesWhenBlockedThenTurns) {
    World world = makeWorld({"#N  #1"});
    wait(world, kNibblerPauseMinTicks + 1);
    CHECK(tile(world, 2, 1) == TileType::Nibbler);  // pauses at least this long
    // Then it picks a way at random: a blocked one means another pause, but
    // sooner or later it takes the only way open.
    bool left = false;
    for (int i = 0; i < 20 * kNibblerPauseMaxTicks && !left; i++) {
        step(world);
        left = tile(world, 2, 1) != TileType::Nibbler;
    }
    CHECK(left);
}

TEST(nibblerPicksAgainSoonAfterABlockedPick) {
    // Walled in but for one way, it picks at random after its pause; each blocked
    // pick only costs it a moment, so it's soon off.
    World world = makeWorld({"#N #1"});
    int longest = 0;
    for (int run = 0; run < 20; run++) {
        int waited = 0;
        while (tile(world, 2, 1) == TileType::Nibbler && waited < 100 * kNibblerPauseMaxTicks) {
            step(world);
            waited++;
        }
        longest = std::max(longest, waited);
        while (tile(world, 2, 1) != TileType::Nibbler) {  // back from the other end
            step(world);
        }
    }
    CHECK(longest < 2 * kNibblerPauseMaxTicks + 6 * kNibblerRetryMaxTicks);
}

TEST(nibblerPausesForARandomTime) {
    // Shuttling between two walls, it waits at every end; the waits differ. Some
    // are longer than one pause: it picked a blocked way and paused again.
    World world = makeWorld({"#N  #1"});
    std::set<int> pauses;
    int stayed = 0;
    int lastX = 2;
    for (int i = 0; i < 100 * kNibblerPauseMaxTicks; i++) {
        step(world);
        int x = 2;
        while (tile(world, x, 1) != TileType::Nibbler) {
            x++;
        }
        if (x == lastX) {
            stayed++;
            continue;
        }
        if (lastX != 3) {
            pauses.insert(stayed);  // how long it sat at an end
        }
        stayed = 0;
        lastX = x;
    }
    CHECK(pauses.size() >= 4);
    // It also sits the tick it bumps into the wall and the tick it turns.
    CHECK(*pauses.begin() >= kNibblerPauseMinTicks);
    CHECK(*pauses.rbegin() > kNibblerPauseMaxTicks + 2);
}

// --- Lift and level result ------------------------------------------------------------

TEST(walkingIntoTheOpenLiftCompletesTheLevel) {
    World world = makeWorld({"1X"}, 1, "quota = 0\n");
    CHECK(world.result() == LevelResult::Playing);
    step(world, kRight);
    CHECK(world.player(0).status == PlayerStatus::Exited);
    CHECK(world.result() == LevelResult::Complete);
    CHECK(countEvents(world, EventType::PlayerExited) == 1);
}

TEST(theOpenLiftCanBeEnteredFromEverySide) {
    // The player beside the lift, on each side in turn, and walking into it.
    const struct {
        std::vector<std::string> rows;
        PlayerInput input;
    } sides[] = {
        {{" 1 ", " X ", "   "}, kDown},
        {{"   ", " X1", "   "}, kLeft},
        {{"   ", " X ", " 1 "}, kUp},
        {{"   ", "1X ", "   "}, kRight},
    };
    for (const auto& side : sides) {
        World world = makeWorld(side.rows, 1, "quota = 0\n");
        step(world, side.input);
        CHECK(world.player(0).status == PlayerStatus::Exited);
        CHECK(world.result() == LevelResult::Complete);
    }
}

TEST(aClosedLiftIsAWall) {
    World world = makeWorld({"1X"}, 1, "quota = 1\n");
    step(world, kRight);
    CHECK(world.player(0).pos == (GridPos{1, 1}));
    CHECK(world.result() == LevelResult::Playing);
}

TEST(theLiftOpensWithTheQuota) {
    World world = makeWorld({"1*X"}, 1, "quota = 1\n");
    step(world, kRight);
    CHECK(world.liftOpen());
    CHECK(countEvents(world, EventType::LiftOpened) == 1);
    step(world, kRight);
    CHECK(world.result() == LevelResult::Complete);
}

TEST(inTwoPlayerBothHaveToGetOut) {
    World world = makeWorld({"12X"}, 2, "quota = 0\n");
    step(world, kNone, kRight);
    CHECK(world.player(1).status == PlayerStatus::Exited);
    CHECK(world.result() == LevelResult::Playing);
    step(world, kRight);
    step(world, kRight);
    CHECK(world.result() == LevelResult::Complete);
}

// --- Keys, doors and walls ----------------------------------------------------------

TEST(theRightKeyTakesYouThroughADoor) {
    World world = makeWorld({"1rR ."});
    step(world, kRight);
    step(world, kRight);
    CHECK(countEvents(world, EventType::WentThroughDoor) == 1);
    CHECK(world.player(0).pos == (GridPos{4, 1}));
    CHECK(world.player(0).prevPos == (GridPos{2, 1}));
    CHECK(tile(world, 3, 1) == TileType::Door);  // it stays
    step(world, kLeft);  // still on the way through: this is ignored
    CHECK(world.player(0).pos == (GridPos{4, 1}));
    step(world, kLeft);  // and back, still holding the key
    CHECK(world.player(0).pos == (GridPos{2, 1}));
}

TEST(goingThroughADoorTakesTwoTicksLikeWalking) {
    World world = makeWorld({"1rR  "});
    step(world, kRight);
    step(world, kRight);
    CHECK(world.player(0).doorTicks == 2);
    step(world, kRight);  // finishing the pass, not walking on
    CHECK(world.player(0).pos == (GridPos{4, 1}));
    CHECK(world.player(0).doorTicks == 1);
    step(world, kRight);
    CHECK(world.player(0).pos == (GridPos{5, 1}));
    CHECK(world.player(0).doorTicks == 0);
}

TEST(aDoorWorksUpAndDownToo) {
    World world = makeWorld({"y", "1", "Y", " "});
    step(world, kUp);
    step(world, kDown);
    step(world, kDown);
    CHECK(world.player(0).pos == (GridPos{1, 4}));
    step(world, kNone);
    step(world, kUp);  // and back up
    CHECK(world.player(0).pos == (GridPos{1, 2}));
}

TEST(aDoorOnlyLetsYouThroughOntoEmptyCave) {
    for (const char* beyond : {"1rR.", "1rRo", "1rR#", "1rRy"}) {
        World world = makeWorld({beyond});
        step(world, kRight);
        step(world, kRight);
        CHECK(world.player(0).pos == (GridPos{2, 1}));
        CHECK(countEvents(world, EventType::WentThroughDoor) == 0);
    }
}

TEST(reachingIntoADoorDoesNothing) {
    World world = makeWorld({"1rR "});
    step(world, kRight);
    step(world, {false, false, false, true, true});  // reaches right
    CHECK(world.player(0).pos == (GridPos{2, 1}));
}

TEST(theWrongKeyDoesnt) {
    World world = makeWorld({"1rB."});
    step(world, kRight);
    step(world, kRight);
    CHECK(world.player(0).pos == (GridPos{2, 1}));
    CHECK(tile(world, 3, 1) == TileType::Door);
}

TEST(ghostWallShowsItselfWhenBumpedInto) {
    World world = makeWorld({"1?"});
    CHECK(world.at(2, 1).variant == 0);
    step(world, kRight);
    CHECK(world.player(0).pos == (GridPos{1, 1}));
    CHECK(world.at(2, 1).variant == 1);
    CHECK(countEvents(world, EventType::GhostRevealed) == 1);
}

// --- Goo and quicksand ----------------------------------------------------------------

TEST(walkingIntoGooIsDeadly) {
    World world = makeWorld({"1~"});
    step(world, kRight);
    CHECK(!world.player(0).alive());
    CHECK(tile(world, 2, 1) == TileType::GooPool);
}

TEST(gooSwallowsWhatFallsIntoIt) {
    World world = makeWorld({"o#1", "~"});
    step(world);
    CHECK(tile(world, 1, 1) == TileType::Empty);
    CHECK(tile(world, 1, 2) == TileType::GooPool);
    CHECK(countEvents(world, EventType::Swallowed) == 1);
}

TEST(quicksandCantBeDug) {
    World world = makeWorld({"1:"});
    step(world, kRight);
    CHECK(world.player(0).pos == (GridPos{1, 1}));
}

TEST(boulderSinksSlowlyThroughQuicksand) {
    World world = makeWorld({"o#1", " ", ":", " "});
    for (int i = 0; i < 4 && world.quicksandContent(1, 3).type == TileType::Empty; i++) {
        step(world);
    }
    CHECK(tile(world, 1, 2) == TileType::Empty);
    CHECK(world.quicksandContent(1, 3).type == TileType::Boulder);
    wait(world, kSinkTicks - 1);
    CHECK(world.quicksandContent(1, 3).type == TileType::Boulder);
    step(world);
    CHECK(world.quicksandContent(1, 3).type == TileType::Empty);
    CHECK(tile(world, 1, 4) == TileType::Boulder);
}

TEST(aBoulderPlacedOnQuicksandStartsOutSunk) {
    // Out of sight from the start, so nothing gives the sand away.
    World world = makeWorld({"o#1", ":", ":", "."});
    CHECK(tile(world, 1, 1) == TileType::Empty);
    CHECK(world.quicksandContent(1, 2).type == TileType::Boulder);
    wait(world, 3 * kSinkTicks);
    CHECK(world.quicksandContent(1, 3).type == TileType::Boulder);  // waits at the bottom
}

TEST(aHiddenBoulderDropsOnceTheDirtBelowIsDug) {
    // It waits while the buddy stands under it, and drops once they've moved on.
    World world = makeWorld({"#O:#", "1..", "###"});
    CHECK(tile(world, 2, 1) == TileType::Quicksand);
    CHECK(world.at(2, 1).variant == 0);  // looks like any other sand
    CHECK(world.quicksandContent(2, 1).type == TileType::Boulder);
    CHECK(world.quicksandContent(3, 1).type == TileType::Empty);
    wait(world, 2 * kSinkTicks);
    CHECK(world.quicksandContent(2, 1).type == TileType::Boulder);
    step(world, kRight);
    wait(world, 2 * kSinkTicks);
    CHECK(world.player(0).alive());
    CHECK(world.quicksandContent(2, 1).type == TileType::Boulder);
    step(world, kRight);
    wait(world, 2);
    CHECK(world.player(0).alive());
    CHECK(tile(world, 2, 2) == TileType::Boulder);
    CHECK(world.quicksandContent(2, 1).type == TileType::Empty);
}

TEST(somethingInQuicksandWaitsForRoomBelow) {
    World world = makeWorld({"o#1", ":", "."});
    wait(world, 3 * kSinkTicks);
    CHECK(world.quicksandContent(1, 2).type == TileType::Boulder);
}

TEST(bombsSinkInsteadOfExploding) {
    World world = makeWorld({"@#1", " ", ":", " "});
    wait(world, 2);
    CHECK(world.quicksandContent(1, 3).type == TileType::Bomb);
    CHECK(countEvents(world, EventType::Exploded) == 0);
}

// --- Prism walls -------------------------------------------------------------------

TEST(prismWallTurnsAFallingBoulderIntoAnEmerald) {
    World world = makeWorld({"o#1", " ", "$", " ", " "});
    step(world);
    CHECK(!world.prismActive());
    step(world);
    CHECK(world.prismActive());
    CHECK(tile(world, 1, 4) == TileType::Emerald);
    CHECK(world.movedFrom(1, 4) == (GridPos{0, -2}));
}

TEST(prismWallCyclesBouldersEmeraldsAndDiamonds) {
    World world = makeWorld({"*#d#1", "    ", "$#$", "    ", "    "});
    wait(world, 2);
    CHECK(tile(world, 1, 4) == TileType::Diamond);
    CHECK(tile(world, 3, 4) == TileType::Boulder);
}

TEST(prismWallIgnoresRestingThings) {
    World world = makeWorld({"o#1", "$", " "});
    wait(world, 3);
    CHECK(tile(world, 1, 1) == TileType::Boulder);
    CHECK(!world.prismActive());
}

TEST(prismWallDestroysWhatCantComeOut) {
    World world = makeWorld({"o#1", " ", "$", "."});
    wait(world, 2);
    CHECK(countTiles(world, TileType::Boulder) == 0);
    CHECK(countTiles(world, TileType::Emerald) == 0);
}

TEST(prismWallWearsOut) {
    World world = makeWorld({"o#1", " ", "$", " ", " "}, 1, "quota = 1\nprism = 1\n");
    wait(world, 2);
    CHECK(world.prismActive());
    wait(world, kTicksPerSecond);
    CHECK(!world.prismActive());
}

// --- Crumble walls and glowmoss ----------------------------------------------------------

TEST(crumbleWallDropsABoulderNowAndThen) {
    World world = makeWorld({"%#1", " ", " ", " "});
    CHECK(waitForEvent(world, EventType::Crumbled, 50 * kCrumbleOneIn));
    CHECK(tile(world, 1, 2) == TileType::Boulder);
}

TEST(crumbleTimeSetsHowOftenAWallCrumbles) {
    // Walls over long drops, so each boulder falls out of the way before the next.
    const std::vector<std::string> rows = {"%%%%%%%%%%#1", "          ", "          ", "          ",
                                           "          ", "          ", "~~~~~~~~~~"};
    World often = makeWorld(rows, 1, "quota = 0\ncrumble_time = 1\n");
    World seldom = makeWorld(rows, 1, "quota = 0\ncrumble_time = 30\n");
    int oftenCount = 0;
    int seldomCount = 0;
    for (int i = 0; i < 20 * kTicksPerSecond; i++) {
        step(often);
        step(seldom);
        oftenCount += countEvents(often, EventType::Crumbled);
        seldomCount += countEvents(seldom, EventType::Crumbled);
    }
    CHECK(oftenCount > 4 * seldomCount);
}

TEST(crumbleWallNeedsRoomBelow) {
    World world = makeWorld({"%#1", "."});
    CHECK(!waitForEvent(world, EventType::Crumbled, 10 * kCrumbleOneIn));
}

TEST(glowmossGrows) {
    World world = makeWorld({"m.......#1"});
    for (int i = 0; i < 20 * kMossGrowOneIn && countTiles(world, TileType::Glowmoss) < 2; i++) {
        step(world);
    }
    CHECK(countTiles(world, TileType::Glowmoss) == 2);
    CHECK(tile(world, 2, 1) == TileType::Glowmoss);  // into the dirt, the only way
}

TEST(dirtMossGrowsOnlyIntoDirt) {
    // Cave on one side, dirt on the other: it only ever takes the dirt.
    World world = makeWorld({"#  m.....#1", "#########"}, 1, "quota = 5\nmoss_grow = dirt\n");
    for (int i = 0; i < 20 * kMossGrowOneIn && countTiles(world, TileType::Glowmoss) < 3; i++) {
        step(world);
    }
    CHECK(countTiles(world, TileType::Glowmoss) == 3);
    CHECK(tile(world, 5, 1) == TileType::Glowmoss);
    CHECK(tile(world, 3, 1) == TileType::Empty);
}

TEST(dirtMossThatOnlyBordersCaveHardens) {
    // Nothing to grow into and no room to drip: enclosed.
    World world = makeWorld({"m #1"}, 1, "quota = 5\nmoss_grow = dirt\n");
    step(world);
    CHECK(tile(world, 1, 1) == TileType::Emerald);
}

TEST(mossTimeSlowsTheGrowth) {
    const std::string row = "m" + std::string(30, '.') + "#1";
    World fast = makeWorld({row});
    World slow = makeWorld({row}, 1, "quota = 5\nmoss_time = 120\n");
    for (int i = 0; i < 4 * kMossGrowOneIn; i++) {
        step(fast);
        step(slow);
    }
    CHECK(countTiles(slow, TileType::Glowmoss) < countTiles(fast, TileType::Glowmoss));
}

TEST(mossTimeZeroIsAFlood) {
    // Along a tunnel it takes a cell every few ticks, whatever the seed.
    World world = makeWorld({"m" + std::string(20, '.') + "#1"}, 1, "quota = 5\nmoss_time = 0\n");
    for (int i = 0; i < 20 * (kMossFloodCreepTicks + 1); i++) {
        step(world);
    }
    CHECK(countTiles(world, TileType::Glowmoss) + countTiles(world, TileType::Emerald) >= 19);
}

TEST(aFloodWashesOverGemsButNotRocks) {
    const std::vector<std::string> rows = {"m*d.o.#1", "#######"};
    World flood = makeWorld(rows, 1, "quota = 1\nmoss_time = 0\n");
    World slow = makeWorld(rows, 1, "quota = 1\n");
    for (int i = 0; i < 100; i++) {
        step(flood);
        step(slow);
    }
    CHECK(tile(flood, 4, 1) == TileType::Emerald);  // taken, and hardened at once
    CHECK(tile(flood, 3, 1) == TileType::Emerald);  // the diamond is gone
    CHECK(tile(flood, 5, 1) == TileType::Boulder);
    CHECK(tile(flood, 6, 1) == TileType::Dirt);
    CHECK(tile(slow, 3, 1) == TileType::Diamond);
}

TEST(aFloodGoesOnAfterABurstGlimmerbug) {
    // The blast right in front of the moss isn't a wall: once it clears, the tide goes on.
    World world = makeWorld({"m.... L ....#1", "##############"}, 1, "quota = 1\nmoss_time = 0\nmoss_harden = each\n");
    bool burst = false;
    for (int i = 0; i < 150; i++) {
        step(world);
        burst = burst || countEvents(world, EventType::Exploded) > 0;
    }
    CHECK(burst);
    CHECK(tile(world, 12, 1) == TileType::Emerald);
}

TEST(dripTimeSetsHowOftenMossDrips) {
    const std::vector<std::string> rows = {";;;;;;;;;;#1", "          ", "          ", "          ",
                                           "          ", "          ", "~~~~~~~~~~"};
    World often = makeWorld(rows, 1, "quota = 0\ndrip_time = 1\n");
    World seldom = makeWorld(rows, 1, "quota = 0\ndrip_time = 30\n");
    int oftenCount = 0;
    int seldomCount = 0;
    for (int i = 0; i < 20 * kTicksPerSecond; i++) {
        step(often);
        step(seldom);
        oftenCount += countEvents(often, EventType::Dripped);
        seldomCount += countEvents(seldom, EventType::Dripped);
    }
    CHECK(oftenCount > 4 * seldomCount);
}

TEST(enclosedGlowmossHardensIntoEmeralds) {
    World world = makeWorld({"m#1"});
    step(world);
    CHECK(tile(world, 1, 1) == TileType::Emerald);
    CHECK(countEvents(world, EventType::MossHardened) == 1);
    CHECK(countEvents(world, EventType::CellHardened) == 1);
}

TEST(everyHardenedMossCellIsReported) {
    // For drawing: each cell gets its own effect.
    World world = makeWorld({"mm#1", "##"});
    step(world);
    CHECK(tile(world, 1, 1) == TileType::Emerald);
    CHECK(tile(world, 2, 1) == TileType::Emerald);
    CHECK(countEvents(world, EventType::CellHardened) == 2);
}

TEST(glowmossSmothersAPlayerInItsWay) {
    World world = makeWorld({"m1 "});
    CHECK(waitForEvent(world, EventType::PlayerDied, 50 * kMossGrowOneIn));
    CHECK(tile(world, 2, 1) == TileType::Glowmoss);
    CHECK(world.player(0).status == PlayerStatus::Dead);
}

TEST(glowmossThatEnclosesAPlayerSmothersThemAndHardens) {
    // A player who is walled in by moss doesn't stay stuck in the gap.
    World world = makeWorld({"m1#"});
    CHECK(waitForEvent(world, EventType::MossHardened, 50 * kMossGrowOneIn));
    CHECK(!world.player(0).alive());
    CHECK(tile(world, 1, 1) == TileType::Emerald);
    CHECK(tile(world, 2, 1) == TileType::Emerald);
}

TEST(glowmossCreepsIntoACellBeforeTakingIt) {
    World world = makeWorld({"m..#1"});
    for (int i = 0; i < 20 * kMossGrowOneIn && world.mossCreeping().empty(); i++) {
        step(world);
    }
    CHECK(world.mossCreeping().size() == 1);
    CHECK(world.mossCreeping()[0].from == (GridPos{1, 1}));
    CHECK(world.mossCreeping()[0].to == (GridPos{2, 1}));
    CHECK(countEvents(world, EventType::MossCreeping) == 1);
    wait(world, kMossCreepTicks - 1);
    CHECK(tile(world, 2, 1) == TileType::Dirt);  // still creeping in
    CHECK(world.mossCreeping().size() == 1);
    step(world);
    CHECK(tile(world, 2, 1) == TileType::Glowmoss);
    CHECK(world.mossCreeping().empty());
    CHECK(countEvents(world, EventType::MossGrew) == 1);
}

TEST(aBuddyCanGetAwayFromCreepingMoss) {
    World world = makeWorld({"m1  "});
    for (int i = 0; i < 50 * kMossGrowOneIn && world.mossCreeping().empty(); i++) {
        step(world);
    }
    CHECK(!world.mossCreeping().empty());
    step(world, kRight);
    wait(world, kMossCreepTicks);
    CHECK(tile(world, 2, 1) == TileType::Glowmoss);
    CHECK(world.player(0).alive());
}

TEST(glowmossGrowsDownToo) {
    // A long shaft, so drops splash far below and only growing reaches (1, 2).
    World world = makeWorld({"m#1", " ", " ", " ", " ", " ", " ", " ", " ", " ", " ", " ", " ", " ", " "});
    for (int i = 0; i < 50 * kMossGrowOneIn && tile(world, 1, 2) != TileType::Glowmoss; i++) {
        step(world);
    }
    CHECK(tile(world, 1, 2) == TileType::Glowmoss);
    CHECK(countEvents(world, EventType::Splashed) == 0);  // grown, not splashed there
}

TEST(glowmossDripsIntoTheCaveBelow) {
    // A long shaft, so the drop has room to fall however far the moss grows first.
    World world = makeWorld({"m#1", " ", " ", " ", " ", " ", " ", " ", " ", " ", " ", " ", " ", " ", " "});
    CHECK(waitForEvent(world, EventType::Dripped, 50 * kMossDripOneIn));
    GridPos drop;
    for (const Event& event : world.events()) {
        if (event.type == EventType::Dripped) {
            drop = {event.x, event.y};
        }
    }
    CHECK(tile(world, drop.x, drop.y) == TileType::Drop);
    CHECK(tile(world, drop.x, drop.y - 1) == TileType::Glowmoss);
    CHECK(world.movedFrom(drop.x, drop.y) == (GridPos{0, 0}));  // appears below the moss, not out of it
    wait(world, kDropMoveInterval - 1);
    CHECK(tile(world, drop.x, drop.y) == TileType::Drop);  // hangs there for a moment
    step(world);
    CHECK(tile(world, drop.x, drop.y + 1) == TileType::Drop);
    CHECK(waitForEvent(world, EventType::Splashed, 15 * kDropMoveInterval));  // all the way down the shaft
}

TEST(dropGlidesOverBothTicksOfAMove) {
    World world = makeWorld({",#1", " ", " "});
    step(world);
    CHECK(world.movedFrom(1, 2) == (GridPos{0, -1}));
    step(world);
    CHECK(world.isHalfwayIn(1, 2));
    step(world);
    CHECK(world.movedFrom(1, 3) == (GridPos{0, -1}));
    step(world);
    CHECK(world.isHalfwayIn(1, 3));
    step(world);  // splashes on the bedrock: no longer on its way anywhere
    CHECK(!world.isHalfwayIn(1, 3));
}

TEST(theCaveGoesOnAfterTheLevelIsComplete) {
    World world = makeWorld({"1X", " ", "o", " ", " "}, 1, "quota = 0\n");
    step(world, kRight);
    CHECK(world.result() == LevelResult::Complete);
    CHECK(tile(world, 1, 4) == TileType::Boulder);
    step(world);
    CHECK(tile(world, 1, 5) == TileType::Boulder);
    CHECK(world.result() == LevelResult::Complete);
}

TEST(dropFallsAtHalfSpeed) {
    World world = makeWorld({",#1", " ", " ", " "});
    step(world);
    CHECK(tile(world, 1, 2) == TileType::Drop);
    for (int i = 1; i < kDropMoveInterval; i++) {
        step(world);
        CHECK(tile(world, 1, 2) == TileType::Drop);
    }
    step(world);
    CHECK(tile(world, 1, 3) == TileType::Drop);
}

// A seed under which new moss doesn't grow on the first ticks, for tests about drops
// that shouldn't depend on the luck of the moss.
constexpr const char* kQuietMoss = "quota = 5\nseed = 3\n";

TEST(dropSplashesIntoGlowmossWhereItLands) {
    World world = makeWorld({",#1", "."}, 1, kQuietMoss);
    step(world);
    CHECK(tile(world, 1, 1) == TileType::Glowmoss);
    CHECK(tile(world, 1, 2) == TileType::Dirt);
    CHECK(countEvents(world, EventType::Splashed) == 1);
}

TEST(dropBurnsAPlayerItFallsOnAndFallsOn) {
    World world = makeWorld({",", "1", " "});
    step(world);
    CHECK(!world.player(0).alive());
    CHECK(tile(world, 1, 1) == TileType::Drop);
    step(world);
    CHECK(tile(world, 1, 2) == TileType::Drop);
}

TEST(walkingIntoADropBurns) {
    World world = makeWorld({"1,", " #"});
    step(world, kRight);
    CHECK(!world.player(0).alive());
}

TEST(reachingIntoADropIsSafe) {
    World world = makeWorld({"1,", " #"}, 1, kQuietMoss);
    step(world, kRightAction);
    CHECK(world.player(0).alive());
}

TEST(aPushThatDoesntBudgeIsRememberedForTheTick) {
    // For drawing: the player strains against a boulder with something behind it.
    World world = makeWorld({"1o."});
    step(world, kRight);
    CHECK(world.player(0).strain == (GridPos{1, 0}));
    CHECK(tile(world, 2, 1) == TileType::Boulder);
    step(world);
    CHECK(world.player(0).strain == (GridPos{0, 0}));
    step(world, kRightAction);  // reaching to push counts too
    CHECK(world.player(0).strain == (GridPos{1, 0}));
}

TEST(aSuccessfulPushIsNoStrain) {
    World world = makeWorld({"1o "});
    step(world, kRight);
    CHECK(world.player(0).strain == (GridPos{0, 0}));
    CHECK(tile(world, 3, 1) == TileType::Boulder);
}

TEST(aReachIsRememberedForTheTick) {
    // For drawing: which way the player reached, even into nothing.
    World world = makeWorld({"1  "});
    step(world, kRightAction);
    CHECK(world.player(0).reach == (GridPos{1, 0}));
    CHECK(world.player(0).pos == (GridPos{1, 1}));
    step(world);
    CHECK(world.player(0).reach == (GridPos{0, 0}));
}

TEST(dropBurnsAnEnemyItFallsOn) {
    World world = makeWorld({",#1", "F"});
    step(world);
    CHECK(countEvents(world, EventType::Exploded) == 1);
}

TEST(gooSwallowsADrop) {
    World world = makeWorld({",#1", "~"});
    step(world);
    CHECK(countTiles(world, TileType::Drop) == 0);
    CHECK(countTiles(world, TileType::Glowmoss) == 0);
}

TEST(glowmossThatOnlyDripsNeverGrowsSideways) {
    World world = makeWorld({"#m  #1", "# ", "# ", "# ", "# ", "# ", "# ", "# "}, 1, "quota = 1\nmoss_grow = drip\n");
    bool dripped = false;
    for (int i = 0; i < 20 * kMossGrowOneIn; i++) {
        step(world);
        CHECK(countEvents(world, EventType::MossCreeping) == 0);
        dripped = dripped || countEvents(world, EventType::Dripped) > 0;
    }
    CHECK(dripped);
    CHECK(tile(world, 3, 1) == TileType::Empty);  // the cave beside it stays clear
}

TEST(glowmossThatOnlyDripsHardensWithNoRoomToDrip) {
    // Open cave beside it, but nowhere to drip: it can't spread, so it hardens.
    World world = makeWorld({"m   #1"}, 1, "quota = 1\nmoss_grow = drip\n");
    step(world);
    CHECK(tile(world, 1, 1) == TileType::Emerald);
}

TEST(aTrenchShutsInMossThatNeverDrips) {
    // A shaft runs down from the trench under the moss: it would drip there for ever,
    // but with drip_time = 0 it hardens.
    const std::vector<std::string> rows = {"  m  #1", "     ", "   . ", "## ##", "## ##", "## ##"};
    World world = makeWorld(rows, 1, "quota = 1\nmoss_grow = dirt\ndrip_time = 0\n");
    bool dripped = false;
    for (int i = 0; i < 100; i++) {
        step(world);
        dripped = dripped || countEvents(world, EventType::Dripped) > 0;
    }
    CHECK(!dripped);
    CHECK(tile(world, 3, 1) != TileType::Glowmoss);
}

TEST(drippingMossOnlyDripsWhereTheRestSpreads) {
    // The ordinary moss beside it grows; the dripping moss never does, but drips.
    World world = makeWorld({"#;  #1", "# ", "# ", "# ", "# ", "# ", "# ", "# "}, 1, "quota = 1\n");
    CHECK(tile(world, 2, 1) == TileType::Glowmoss);
    CHECK(world.at(2, 1).variant == kDrippingMoss);
    bool dripped = false;
    for (int i = 0; i < 20 * kMossGrowOneIn && !dripped; i++) {
        step(world);
        CHECK(tile(world, 3, 1) == TileType::Empty);  // the cave beside it stays clear
        dripped = countEvents(world, EventType::Dripped) > 0;
    }
    CHECK(dripped);
}

TEST(drippingMossWithNoRoomToDripHardens) {
    World world = makeWorld({";   #1"}, 1, "quota = 1\nmoss_harden = each\n");
    step(world);
    CHECK(tile(world, 1, 1) == TileType::Emerald);
}

TEST(aDropFromDrippingMossBecomesOrdinaryMoss) {
    World world = makeWorld({"#;#1", "# ", "# ", "# "}, 1, "quota = 1\n");
    CHECK(waitForEvent(world, EventType::Splashed, 50 * kMossDripOneIn));
    CHECK(world.at(2, 1).variant == kDrippingMoss);  // still there: its drop falling didn't shut it in
    bool ordinary = false;
    for (int y = 2; y < 5; y++) {
        ordinary = ordinary || (tile(world, 2, y) == TileType::Glowmoss && world.at(2, y).variant == 0);
    }
    CHECK(ordinary);
}

TEST(glowmossThatGrowsTooBigTurnsIntoBoulders) {
    World world = makeWorld({"m.........#1"}, 1, "quota = 1\nmoss_max = 3\n");
    CHECK(waitForEvent(world, EventType::MossHardened, 200 * kMossGrowOneIn));
    CHECK(countTiles(world, TileType::Glowmoss) == 0);
    CHECK(countTiles(world, TileType::Boulder) == 4);
}

TEST(allTheMossHardensTogetherByDefault) {
    // A patch walled in on its own waits while another can still grow.
    World world = makeWorld({"m#m.........#1"});
    step(world);
    CHECK(tile(world, 1, 1) == TileType::Glowmoss);
}

TEST(withEachPatchAnEnclosedOneHardensOnItsOwn) {
    World world = makeWorld({"m#m.........#1"}, 1, "quota = 5\nmoss_harden = each\n");
    step(world);
    CHECK(tile(world, 1, 1) == TileType::Emerald);
    CHECK(tile(world, 3, 1) == TileType::Glowmoss);  // the other grows on
}

TEST(withEachPatchOnlyTheOneThatGrowsTooBigTurnsToBoulders) {
    World world = makeWorld({"m.#m.........#1"}, 1, "quota = 5\nmoss_max = 3\nmoss_harden = each\n");
    // The small patch fills its gap and hardens; the big one overgrows.
    CHECK(waitForEvent(world, EventType::MossHardened, 200 * kMossGrowOneIn));
    for (int i = 0; i < 400 * kMossGrowOneIn && countTiles(world, TileType::Boulder) == 0; i++) {
        step(world);
    }
    CHECK(tile(world, 1, 1) == TileType::Emerald);
    CHECK(tile(world, 2, 1) == TileType::Emerald);
    CHECK(countTiles(world, TileType::Boulder) == 4);
}

// --- Time limit ------------------------------------------------------------------------------

TEST(whenTheTimeRunsOutTheLevelFails) {
    World world = makeWorld({"1  "}, 1, "quota = 1\ntime = 1\n");
    CHECK(world.ticksLeft() == kTicksPerSecond);
    wait(world, kTicksPerSecond - 1);
    CHECK(world.result() == LevelResult::Playing);
    step(world);
    CHECK(world.result() == LevelResult::Failed);
    CHECK(countEvents(world, EventType::TimeUp) == 1);
    step(world, kRight);
    CHECK(world.player(0).pos == (GridPos{1, 1}));  // no more moving
}

// --- Determinism -------------------------------------------------------------------

TEST(sameInputsGiveTheSameWorld) {
    const PlayerInput moves[] = {kRight, kRight, kDown, kDown, kLeft, kDown, kRight, kRight, kUp, kNone, kLeft};
    const std::vector<std::string> rows = {"12..o*..", "...o@o..", ".=.....d", "..n..T..", "........"};

    World a = makeWorld(rows, 2);
    World b = makeWorld(rows, 2);
    for (const PlayerInput& move : moves) {
        step(a, move, move);
        step(b, move, move);
    }

    for (int i = 0; i < kMaxPlayers; i++) {
        CHECK(a.player(i).alive() == b.player(i).alive());
        CHECK(a.player(i).pos == b.player(i).pos);
    }
    CHECK(a.gems() == b.gems());
    for (int y = 0; y < a.height(); y++) {
        for (int x = 0; x < a.width(); x++) {
            CHECK(a.at(x, y) == b.at(x, y));
        }
    }
}

// --- Lanterns ------------------------------------------------------------------

TEST(aLanternBurnsForItsTimeAndCanBeLitAgain) {
    World world = makeWorld({"1i"}, 1, "quota = 5\nlantern_time = 2\n");
    step(world, kRight);  // walking into it lights it, and it stays in the way
    CHECK(world.player(0).pos == (GridPos{1, 1}));
    CHECK(tile(world, 2, 1) == TileType::Lantern && world.at(2, 1).variant == 1);
    CHECK(world.lights().size() == 1);
    wait(world, 5);
    step(world, kRightAction);  // no stretching it while it burns
    wait(world, 4);
    CHECK(world.lights().size() == 1);
    wait(world, 1);
    CHECK(world.lights().empty() && world.at(2, 1).variant == 0);
    step(world, kRightAction);  // reaching lights it too
    CHECK(world.lights().size() == 1);
}

TEST(aTermiteGoesForTheLanternInsteadOfThePlayer) {
    // Past the lantern to the player; or to the cell under the lantern, and no further.
    const std::vector<std::string> cave = {"1i#######", "       T "};
    World dark = makeWorld(cave);
    wait(dark, 20);
    CHECK(!dark.player(0).alive());
    World lit = makeWorld(cave);
    step(lit, kRight);
    wait(lit, 20);
    CHECK(lit.player(0).alive());
    CHECK(tile(lit, 2, 2) == TileType::Termite);
}

TEST(aLanternDrawsAMothOffItsWallAndLetsItGo) {
    const std::vector<std::string> cave = {"1i        ", "          ", "          ", "          ", "         F"};
    World world = makeWorld(cave, 1, "quota = 5\nlantern_time = 5\nlantern_range = 12\n");
    step(world, kRight);
    wait(world, 20);
    // It hovers beside the light (below it, or on its far side) and stays there.
    CHECK(tile(world, 2, 2) == TileType::Flutter || tile(world, 3, 1) == TileType::Flutter);
    wait(world, 4);
    CHECK(tile(world, 2, 2) == TileType::Flutter || tile(world, 3, 1) == TileType::Flutter);
    wait(world, 16);  // out: back to flying round, not round the lantern
    CHECK(world.lights().empty());
    CHECK(tile(world, 2, 2) != TileType::Flutter && tile(world, 3, 1) != TileType::Flutter);
}

TEST(aLanternLuresOnlyWithinItsRange) {
    // A Glimmerbug outside the range keeps to its wall.
    World far = makeWorld({"1i          ", "           L"}, 1, "quota = 5\nlantern_range = 5\n");
    World dark = makeWorld({"1i          ", "           L"}, 1, "quota = 5\nlantern_range = 5\n");
    step(far, kRight);
    step(dark);
    for (int i = 0; i < 4; i++) {
        step(far);
        step(dark);
    }
    for (int x = 1; x <= 12; x++) {
        for (int y = 1; y <= 2; y++) {
            CHECK((tile(far, x, y) == TileType::Glimmerbug) == (tile(dark, x, y) == TileType::Glimmerbug));
        }
    }
}

TEST(aLanternLeavesNibblersAlone) {
    World lit = makeWorld({"1i       N"});
    World dark = makeWorld({"1i       N"});
    step(lit, kRight);
    step(dark);
    for (int i = 0; i < 30; i++) {
        step(lit);
        step(dark);
        for (int x = 3; x <= 10; x++) {
            CHECK(tile(lit, x, 1) == tile(dark, x, 1));
        }
    }
}

TEST(anExplosionBlowsUpABurningLantern) {
    World blast = makeWorld({"  @", "1i ", "###"});
    step(blast, kRight);
    CHECK(blast.lights().size() == 1);
    wait(blast, 8);  // the bomb falls beside it and goes off
    CHECK(blast.lights().empty());
    CHECK(tile(blast, 2, 2) == TileType::Empty);
}
