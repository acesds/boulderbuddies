/*
 * simconstants.h - Timing and sizing constants shared by the simulation and its callers.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

// Simulation steps per second. Every moving object moves at most one cell per tick,
// so this is also the players' walking speed in tiles per second.
constexpr int kTicksPerSecond = 6;

constexpr int kMaxPlayers = 2;

// The leash: both players must fit into an area this many tiles big (the screen minus
// a one-tile margin all round). A move that would pull them further apart is blocked.
constexpr int kLeashWidth = 24;
constexpr int kLeashHeight = 12;

// Placed dynamite explodes after this many ticks.
constexpr int kDynamiteFuseTicks = 3 * kTicksPerSecond;

// Termites are slower than players: they move every this many ticks.
constexpr int kTermiteMoveInterval = 2;

// How long a lantern burns once it's lit, and how far away it lures Termites, Flutters
// and Glimmerbugs, in tiles (a level can change them with lantern_time and lantern_range).
constexpr int kLanternSeconds = 10;
constexpr int kLanternRange = 8;

// Dwarfs: half ticks for each step, and on top of that for digging out a cell of dirt
// first. (Half ticks, as a whole one more or less makes too big a difference.)
constexpr int kDwarfStepHalfTicks = 3;
constexpr int kDwarfDigHalfTicks = 3;
// Cracking a nut, for each blow (a hard one takes two), and then he has a look at the gem
// before he takes it, which is a player's chance to be quicker.
constexpr int kDwarfNutHalfTicks = 6;
constexpr int kDwarfAdmireHalfTicks = 6;
// How many gems a dwarf collects before he takes them home.
constexpr int kDwarfSackGems = 5;
// But he also takes what lies in his way home, as long as there's room. All of it must fit
// into the 3x3 cells he leaves it in when he bursts.
constexpr int kDwarfSackRoom = 9;
// Having struck a player down with his pickaxe he stands still for this long.
constexpr int kDwarfStrikeTicks = 3;
// With a buddy in his only way he's angry for this long, then gives up for a while.
constexpr int kDwarfAngryTicks = 3 * kTicksPerSecond;
constexpr int kDwarfSulkTicks = 4 * kTicksPerSecond;
// With nothing to do, he looks whether there's something to collect every this many ticks,
// looking left and right for this long before he does anything else.
constexpr int kDwarfIdleTicks = 2;
constexpr int kDwarfLookTicks = 2 * kTicksPerSecond;
// Then he takes a walk through the open cave, up to this many cells away, and back again, or one
// time in so many a nap.
constexpr int kDwarfPatrolCells = 15;
constexpr int kDwarfNapOneIn = 4;
// After every delivery he has a nap, too: nobody knows how long, but for the last of it he stirs.
constexpr int kDwarfNapMinTicks = 3 * kTicksPerSecond;
constexpr int kDwarfNapMaxTicks = 8 * kTicksPerSecond;
constexpr int kDwarfStirTicks = kTicksPerSecond;
// Instead, one time in so many, he has a beer, if there's no other dwarf this near. Then not
// again for a while.
constexpr int kDwarfBeerOneIn = 6;
constexpr int kDwarfBeerRange = 8;
constexpr int kDwarfBeerTicks = 7 * kTicksPerSecond;
constexpr int kDwarfBeerPauseTicks = 60 * kTicksPerSecond;
// When he sees a player rob the chest he's furious: he stamps for a moment, then chases the
// player, as fast as they run, and strikes them down, until so many seconds have passed (a
// level can change that with dwarf_anger; 0: he never gives up).
constexpr int kDwarfAngerSeconds = 20;
constexpr int kDwarfWarnTicks = kTicksPerSecond;
constexpr int kDwarfFuryStepHalfTicks = 2;
// He sees whatever is on the screen with the player who does it, walls or not: so many
// tiles around them, moved to fit into the level.
constexpr int kScreenWidth = 27;
constexpr int kScreenHeight = 14;
// A monster in his way: he counts on it moving on, but would rather take a way this much
// longer (in half ticks). If it doesn't budge for so long, he goes round all of them for a while.
constexpr int kDwarfQueueHalfTicks = 9;
constexpr int kDwarfQueueTicks = 2 * kTicksPerSecond;
constexpr int kDwarfDetourTicks = 5 * kTicksPerSecond;
// One right beside him he pats on the head for this long, and it holds
// still for that; then not again for a while.
constexpr int kDwarfPatTicks = 9;
constexpr int kDwarfPatPauseTicks = 8 * kTicksPerSecond;
// Before a step he pictures what it sets rolling or falling, this many ticks ahead.
constexpr int kDwarfForesightTicks = 6;
// He takes his breaks at least this far from the chest, and this far from the other dwarfs, so
// they don't stand in the way there.
constexpr int kDwarfRestCells = 8;
constexpr int kDwarfRestApart = 4;
// The nap after a delivery he has nearer to it.
constexpr int kDwarfNapCells = 3;
constexpr int kDwarfNapApart = 2;
// Idle and in a player's way, he steps aside and comes back after this long.
constexpr int kDwarfAsideTicks = 2 * kTicksPerSecond;
// Shut in by rocks, with no more than so many cells to himself, he stamps his foot for a while,
// then pushes one of them away.
constexpr int kDwarfPocketCells = 8;
constexpr int kDwarfStuckTicks = 3 * kTicksPerSecond;
// When a player snatches the gem he was after, this near to him, he's cross for a moment.
constexpr int kDwarfCrossRange = 8;
constexpr int kDwarfCrossTicks = kTicksPerSecond;

// A rock landing or an explosion this near wakes a sleeping dwarf, walls or not, whether he's
// just taking a nap or slept from the start (dwarfs = asleep). He needs a moment to come round.
constexpr int kNoiseRange = 8;
constexpr int kDwarfWakeTicks = 3 * kTicksPerSecond / 2;

// In a flood of glowmoss (moss_time = 0), dwarfs keep this many cells away from it, and drop
// everything and run once it's this near.
constexpr int kDwarfFloodMargin = 3;
constexpr int kDwarfFleeCells = 5;

// A blocked Nibbler waits a random time, from a third of a second to two seconds,
// before it picks a new direction.
constexpr int kNibblerPauseMinTicks = kTicksPerSecond / 3;
constexpr int kNibblerPauseMaxTicks = 2 * kTicksPerSecond;
// If the way it then picks is blocked too, it only stops a moment (this many ticks,
// at random) before it picks again.
constexpr int kNibblerRetryMinTicks = 1;
constexpr int kNibblerRetryMaxTicks = kTicksPerSecond / 2;

// A Flutter or Glimmerbug shut in on all sides turns on the spot once every this
// many ticks, scrabbling at the walls in between.
constexpr int kSpinTicks = kTicksPerSecond / 2;

// An enemy that was shut in on all sides stays put this many ticks once it has a
// way out, so the buddy who dug it free has a moment to get away.
constexpr int kFreedWaitTicks = kTicksPerSecond / 2;

// How long an object takes to sink through one cell of quicksand.
constexpr int kSinkTicks = kTicksPerSecond / 2;

// A crumble wall with room below drops a boulder on average once in this many ticks
// (a level can change it with crumble_time).
constexpr int kCrumbleOneIn = 8 * kTicksPerSecond;

// Moss drops fall at half the speed of everything else: one cell every this many ticks.
constexpr int kDropMoveInterval = 2;

// A glowmoss cell with two cells of empty cave below it (room for a drop to fall)
// lets a drop fall on average once in this many ticks (on top of growing; a level
// can change it with drip_time).
constexpr int kMossDripOneIn = 6 * kTicksPerSecond;

// Each glowmoss cell grows on average once in this many ticks. Slow on purpose: a
// patch grows faster the bigger it gets, and it should stay a slow, creeping threat.
constexpr int kMossGrowOneIn = 12 * kTicksPerSecond;

// Before glowmoss takes a cell, it creeps into it for this many ticks (shown in the
// game, and heard), so a buddy standing there can still get away if they're quick.
constexpr int kMossCreepTicks = 5;

// Glowmoss in a flood (moss_time = 0): each cell grows once in this many ticks on
// average, and takes this many ticks to creep into the next cell (a level can change
// that with flood_ticks).
constexpr int kMossFloodOneIn = 1;
constexpr int kMossFloodCreepTicks = 2;
