/*
 * playscreen.cpp - Drawing a level: terrain, then objects, then players, then
 * explosions, then the HUD.
 *
 * Objects are drawn in their own pass over an empty background, rather than baked
 * into their cell, so they can slide across cell borders like the players do.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "playscreen.h"

#include <cstdio>
#include <cstdlib>
#include "enemyanim.h"
#include "language.h"
#include "layout.h"
#include "text.h"
#include "tileanim.h"

namespace {
    // Snaps to whole logical pixels: with integer scaling, a fractional position would
    // land between pixel-art pixels and look smeared.
    float lerpPixel(int from, int to, float alpha) {
        return SDL_floorf((static_cast<float>(from) + static_cast<float>(to - from) * alpha) * kTileSize);
    }

    constexpr float kHudTextY = (kHudHeight - kGlyphSize) / 2.0f;

    // After the level is won or lost: how long before the box shows (and the button
    // works), so a button still held from the last moment doesn't skip it.
    constexpr int kEndBoxDelayTicks = kTicksPerSecond;

    // The clock turns red when this little time is left.
    constexpr int kHurryTicks = 10 * kTicksPerSecond;

    // The level's name shows over the cave for a moment when it starts.
    constexpr int kLevelNameTicks = 5 * kTicksPerSecond / 2;
    // How far apart enemies' animations are, per step of their animPhase().
    constexpr uint64_t kEnemyPhaseMs = 37;

    // How fast the camera may glide, in pixels per second. Walking players move 128.
    constexpr float kCameraMaxSpeed = 22.5f * kTileSize;

    // A buddy grunts with effort at most once in this many ticks of pushing.
    constexpr int kEffortPauseTicks = 2 * kTicksPerSecond;

    // Moss creeping on is heard at most once in this many ticks (a big patch does it
    // all the time), except where it creeps into a buddy's cell.
    constexpr int kMossCreepPauseTicks = 2 * kTicksPerSecond;

    // Frames of dug dirt crumbling away (tileanim.h, rows 7..10). By frame f the front
    // has got kTileSize * (f + 1) / kCrumbleFrames into the cell, away from the buddy
    // (see dirt_crumble in tools/make_placeholder_tiles.py).
    constexpr int kCrumbleFrames = 8;

    // Glowmoss creeping into a cell takes this many frames (on the animation sheet)
    // over the ticks before it grows there (World::MossCreep::ticks).
    constexpr int kCreepFrames = 8;

    // When glowmoss takes a cell, its bud (kMossBud pixels out from the middle)
    // bursts out to fill it over kMossGrowFrames frames: by frame f it has got
    // kMossBud + (kMossGrowTo - kMossBud) * (f + 1) / kMossGrowFrames pixels out (see
    // moss_grow in tools/make_placeholder_tiles.py).
    constexpr int kMossBud = 12;
    constexpr int kMossGrowTo = 38;
    constexpr int kMossGrowFrames = 6;
    constexpr uint64_t kMossGrowMs = 150;

    // A stretch of side (0 top, 1 right, 2 bottom, 3 left) of a cell, spread pixels
    // either side of its middle: the part of the cell along it (inside), or the
    // parts beyond it (else), into parts. Returns how many parts.
    int sideStretch(int side, int spread, bool inside, SDL_Rect parts[2]) {
        const int half = kTileSize / 2;
        spread = SDL_clamp(spread, 0, half);
        const int low = half - spread;
        const int high = half + spread;
        const bool across = side % 2 == 0;  // top or bottom: the stretch runs across
        if (inside) {
            if (spread == 0) {
                return 0;
            }
            parts[0] = across ? SDL_Rect{low, 0, high - low, kTileSize} : SDL_Rect{0, low, kTileSize, high - low};
            return 1;
        }
        if (spread == half) {
            return 0;
        }
        if (spread == 0) {
            parts[0] = {0, 0, kTileSize, kTileSize};
            return 1;
        }
        parts[0] = across ? SDL_Rect{0, 0, low, kTileSize} : SDL_Rect{0, 0, kTileSize, low};
        parts[1] = across ? SDL_Rect{high, 0, kTileSize - high, kTileSize} : SDL_Rect{0, high, kTileSize, kTileSize - high};
        return 2;
    }

    bool isDug(TileAnim anim) {
        return (anim >= TileAnim::DugUp && anim <= TileAnim::DugLeft) || anim == TileAnim::DugOut;
    }

    // Dirt dug out by a buddy reaching in (without stepping in) bursts open from the
    // middle: by frame f of kCrumbleFrames the hole has got kBurstReach * (f + 1) /
    // kCrumbleFrames pixels out (see dirt_burst in tools/make_placeholder_tiles.py).
    // Quick, with a puff of dirt.
    constexpr int kBurstReach = 36;
    constexpr uint64_t kBurstMs = 200;
    constexpr uint64_t kDirtPuffMs = 320;
    constexpr int kLavaWaveDepth = 6;  // about how far below the top of its cell lava starts, in pixels

    // How long a door stands open for a buddy going through it: the tick they take
    // to cross it, and a moment more.
    constexpr uint64_t kDoorOpenMs = 2 * 1000 / kTicksPerSecond + 60;  // the two ticks of a pass
    constexpr uint64_t kDoorOpenDwarfMs = kDwarfStepHalfTicks * 1000 / kTicksPerSecond + 60;

    // A drop hanging from glowmoss is drawn this many pixels up, so its tip reaches
    // into the moss's ragged edge.
    constexpr float kDropHangLift = 8.0f;

    // A beetle or moth turns within this part of a tick.
    constexpr double kTurnPart = 0.3;

    // A boulder, nut, bomb or gem stopped before it was upright again (something moved
    // under it) settles back upright within this part of a tick.
    constexpr double kSettlePart = 0.6;

    // Whether a pushed object turns too (a whole turn per cell), or just slides.
    constexpr bool kTurnWhenPushed = false;

    // The objects that turn as they fall or roll. Bombs never turn: they stay upright,
    // fuse on top, however they move.
    bool rolls(TileType type) {
        return type == TileType::Boulder || type == TileType::Nut || type == TileType::Emerald ||
               type == TileType::Diamond || type == TileType::StarOpal || type == TileType::HardNut;
    }

    // A moving moth flutters every this many ticks (its sound lasts about that long).
    constexpr int kFlutterFlapTicks = 3;

    // Walking into a dwarf again and again, he only grumbles this often.
    constexpr int kGrumblePauseTicks = 2 * kTicksPerSecond;
    constexpr int kDwarfLaughTicks = 8;  // after he has struck a buddy down
    constexpr uint64_t kDwarfWalkMs = 110;  // per frame
    constexpr uint64_t kDwarfStampMs = 150;
    constexpr uint64_t kDwarfRageMs = 90;
    constexpr uint64_t kDwarfRunMs = 65;
    constexpr uint64_t kDwarfSipTicks = 7;  // per picture of his beer
    constexpr uint64_t kDwarfBeerPictures = 6;
    // The pictures he's heard with.
    constexpr uint64_t kDwarfDrinkPictures[] = {1, 3};
    constexpr uint64_t kDwarfAhhPicture = 4;
    constexpr uint64_t kDwarfHiccupPicture = 5;
    constexpr float kDwarfHuhAbove = 24.0f;  // over his head, when a noise has just woken him
    constexpr uint64_t kDwarfSnoreTicks = 14;  // breathing in and out
    constexpr uint64_t kDwarfBlinkTicks = 2;   // just before he wakes up
    constexpr int kDwarfPatEvery = 3;          // ticks: hand up, then on its head for the rest
    constexpr float kDwarfPatLean = 19.0f;     // pixels he moves up to the monster
    constexpr float kPattedDip = 2.0f;         // the monster ducks under his hand,
    constexpr float kPattedNuzzle = 2.0f;      // and snuggles up to him, twice as far then
    constexpr float kHeartTicks = 6.0f;        // it rises over the last ones

    int patTicks(const World::DwarfInfo& dwarf) {
        return kDwarfPatTicks - (dwarf.wait + 1) / 2;
    }

    // Still on his way through a door, two cells in one go.
    bool inDoorway(const World& world, const World::DwarfInfo& dwarf) {
        const World::DwarfGlide& glide = dwarf.glide;
        return abs(glide.to.x - glide.from.x) + abs(glide.to.y - glide.from.y) == 2 && glide.to == dwarf.pos &&
               2 * static_cast<int64_t>(world.tickCount()) < glide.start + glide.length;
    }

    bool patHandDown(const World::DwarfInfo& dwarf) {
        return patTicks(dwarf) % kDwarfPatEvery != 0;
    }

    // Nibblers on the move are heard now and then, not all the time: a pause of at least the
    // first, plus a random part that gets shorter the more of them there are.
    constexpr int kNibblerPauseTicks = kTicksPerSecond;
    constexpr int kNibblerRandomTicks = 3 * kTicksPerSecond;
    constexpr int kNibblerCrowdRandomTicks = kTicksPerSecond;

    // A player who comes back blinks for this long.
    constexpr int kDeathPuffTicks = 3;
    constexpr uint64_t kTickMs = 1000 / kTicksPerSecond;

    // The exit unlocking: its chains fade away over the open archway, with a burst.
    // A buddy going in walks into the archway in a tick, then fades into its light.
    constexpr uint64_t kLiftUnlockMs = 700;
    constexpr uint64_t kExitFadeMs = 450;
    // Hardening moss changes cell by cell, this much later per cell from where it
    // started, but all of it within the max.
    constexpr uint64_t kHardenWaveMs = 35;
    constexpr uint64_t kHardenWaveMaxMs = 700;
    // A struck buddy shakes this many pixels to either side, this often.
    constexpr int kShakePixels = 2;
    constexpr uint64_t kShakeMs = 50;

    // How far a player leans into a move the leash blocks, in pixels.
    constexpr float kBumpPixels = kTileSize * 3.0f / 16.0f;

    // HUD spacing (logical pixels).
    constexpr float kHudGap = 2.0f * kUiScale;

    // A burning lantern splutters for its last kLanternLowTicks, as a warning: its flame goes
    // out for a moment now and then, and for the last second it's out as often as not.
    constexpr int kLanternLowTicks = 3 * kTicksPerSecond;
    constexpr int kLanternDyingTicks = kTicksPerSecond;
    constexpr uint64_t kLanternSplutterMs = 130;

    bool lanternShowsLit(const World& world, int x, int y, uint64_t ms) {
        for (const World::Light& light : world.lights()) {
            if (light.pos == GridPos{x, y}) {
                const uint64_t beat = ms / kLanternSplutterMs;
                return light.ticksLeft > kLanternLowTicks ||
                       (light.ticksLeft > kLanternDyingTicks ? beat % 3 != 0 : beat % 2 != 0);
            }
        }
        return false;
    }
}

void PlayScreen::start(const Level& level, int playerCount, Character firstCharacter) {
    m_level = level;
    m_playerCount = playerCount;
    m_ticksSinceStart = 0;
    m_nameShown = true;
    m_endBoxClosed = false;
    m_nextNibblerTick = 0;
    m_lastGrumbleTick = -kGrumblePauseTicks;
    m_ticksSinceEnd = 0;
    m_endTick = 0;
    for (uint64_t& ms : m_exitMs) {
        ms = 0;
    }
    m_history.clear();
    for (bool& ignore : m_ignoreAction) {
        ignore = true;
    }
    m_lastCameraUpdateNs = 0;
    m_effects.clear();
    m_pendingSounds.clear();
    for (bool& blocked : m_leashBlocked) {
        blocked = false;
    }
    for (int& tick : m_lastEffortTick) {
        tick = -kEffortPauseTicks;
    }
    m_lastMossCreepTick = -kMossCreepPauseTicks;
    if (m_sounds) {
        m_sounds->stopLoops();
    }
    for (PlayerAnim& anim : m_anims) {
        anim.reset();
    }
    m_lastMoves.clear();
    m_rolls.clear();
    m_world.start(level, playerCount);
    m_characters[0] = playerCount == 1 ? firstCharacter : kFranka;
    m_characters[1] = kTilda;

    float targetX = 0;
    float targetY = 0;
    cameraTarget(1.0f, targetX, targetY);
    m_camera.reset(static_cast<float>(level.width * kTileSize), static_cast<float>(level.height * kTileSize), targetX,
                   targetY);
}

void PlayScreen::restart() {
    const Level level = m_level;
    start(level, m_playerCount, m_characters[0]);
}

bool PlayScreen::decided() const {
    return m_world.result() != LevelResult::Playing;
}

bool PlayScreen::endBoxShown() const {
    return decided() && m_ticksSinceEnd > kEndBoxDelayTicks;
}

bool PlayScreen::won() const {
    return m_world.result() == LevelResult::Complete;
}

bool PlayScreen::timeUp() const {
    return m_world.result() == LevelResult::Failed && m_level.timeLimit > 0 && m_world.ticksLeft() == 0;
}

std::vector<PlayerInput> PlayScreen::recording() const {
    std::vector<PlayerInput> ticks;
    if (m_playerCount == 1) {
        ticks.reserve(m_history.size());
        for (const TickInputs& tick : m_history) {
            ticks.push_back(tick.players[0]);
        }
    }
    return ticks;
}

// How many cells an object at (x, y) looks set to fall from here. A buddy or a falling
// object below doesn't stop it: the buddy moves on (or is crushed), and the object
// falls on ahead of it, as when a whole train comes down behind a diving buddy.
// (A buddy stands in an empty cell.)
int PlayScreen::freeBelow(int x, int y) const {
    int cells = 0;
    for (int below = y + 1; below < m_world.height(); below++) {
        const TileType type = m_world.at(x, below).type;
        if (isObject(type) && m_world.isFalling(x, below)) {
            continue;  // it takes up a cell wherever they come to rest, so it isn't counted
        }
        if (type != TileType::Empty) {
            break;
        }
        cells++;  // empty, or a buddy who'll be gone
    }
    return cells;
}

void PlayScreen::updateRolls() {
    const int width = m_world.width();
    std::vector<Roll> next(static_cast<size_t>(width * m_world.height()));
    if (m_rolls.size() == next.size()) {
        for (int y = 0; y < m_world.height(); y++) {
            for (int x = 0; x < width; x++) {
                if (!rolls(m_world.at(x, y).type)) {
                    continue;
                }
                const GridPos from = m_world.movedFrom(x, y);
                const Roll& was = m_rolls[static_cast<size_t>((y + from.y) * width + x + from.x)];
                Roll& roll = next[static_cast<size_t>(y * width + x)];
                // Where it was left at the end of last tick (upright again, if it was settling).
                const float start = was.settling ? 0.0f : SDL_fmodf(was.to, 360.0f);
                if (from.x == 0 && from.y == 0) {
                    // Stopped short of upright (something got in the way): it settles.
                    if (start != 0.0f) {
                        roll.from = start;
                        roll.dir = was.dir;
                        roll.settling = true;
                    }
                    continue;
                }
                // Only a sideways move sets it turning: rolling off something (or pushed,
                // if kTurnWhenPushed), and it keeps turning through the fall that follows.
                // A plain fall from rest doesn't turn it.
                const bool pushed = from.y == 0 && !m_world.isFalling(x, y);
                const bool starts = from.x != 0 && (!pushed || kTurnWhenPushed);
                const bool carriesOn = from.x == 0 && was.moved && was.turning;
                if (!starts && !carriesOn) {
                    roll.from = start;
                    roll.to = start;
                    roll.moved = true;
                    continue;
                }
                roll.dir = from.x > 0 ? -1 : from.x < 0 ? 1 : was.dir;
                roll.turning = true;
                // A quarter turn a cell over the cells it has left, rounded to whole turns
                // (at least one, from the cell where it starts), and spread evenly over them,
                // so it comes to rest upright.
                const int cells = 1 + freeBelow(x, y);
                const float turned = static_cast<float>(roll.dir) * start;  // so far, its own way round
                const float aim = turned + 90.0f * static_cast<float>(cells);
                const float least = starts && !(was.moved && was.turning) ? SDL_floorf(turned / 360.0f) + 1.0f
                                                                          : SDL_ceilf(turned / 360.0f);
                const float rest = 360.0f * SDL_max(least, SDL_floorf(aim / 360.0f + 0.25f));
                roll.from = start;
                roll.to = static_cast<float>(roll.dir) *
                          (cells == 1 ? rest : turned + (rest - turned) / static_cast<float>(cells));
                roll.moved = true;
            }
        }
    }
    m_rolls = std::move(next);
}

PlayScreen::Outcome PlayScreen::tick(const PlayerInput (&rawInputs)[kMaxPlayers]) {
    // The button that chose a restart doesn't count until it's let go.
    PlayerInput inputs[kMaxPlayers] = {rawInputs[0], rawInputs[1]};
    for (int i = 0; i < kMaxPlayers; i++) {
        if (!inputs[i].action) {
            m_ignoreAction[i] = false;
        } else if (m_ignoreAction[i]) {
            inputs[i].action = false;
        }
    }

    const LevelResult result = m_world.result();
    if (result != LevelResult::Playing) {
        m_ticksSinceEnd++;
        if (m_ticksSinceEnd == kEndBoxDelayTicks + 1 && m_sounds) {
            m_sounds->play(result == LevelResult::Complete ? Sound::LevelComplete : Sound::LevelFailed);
        }
        if (m_ticksSinceEnd > kEndBoxDelayTicks && (inputs[0].action || inputs[1].action)) {
            if (result == LevelResult::Complete) {
                return Outcome::Continue;
            }
            restart();
            return Outcome::Playing;
        }
    } else {
        m_history.push_back({{inputs[0], inputs[1]}});
    }

    // The world keeps going after everyone is out, so explosions and falling
    // boulders play out. The Termites' moves this tick are kept for the next one,
    // which they spend finishing the step.
    m_lastMoves.assign(static_cast<size_t>(m_world.width() * m_world.height()), GridPos{});
    for (int y = 0; y < m_world.height(); y++) {
        for (int x = 0; x < m_world.width(); x++) {
            if (m_world.at(x, y).type == TileType::Termite) {
                m_lastMoves[static_cast<size_t>(y * m_world.width() + x)] = m_world.movedFrom(x, y);
            }
        }
    }
    m_world.step(inputs);
    updateRolls();
    m_ticksSinceStart++;
    if (result == LevelResult::Playing && m_world.result() != LevelResult::Playing) {
        m_endTick = m_world.tickCount();
    }
    handleEvents(inputs);
    return result == LevelResult::Playing && m_world.result() == LevelResult::Complete ? Outcome::Completed
                                                                                       : Outcome::Playing;
}

void PlayScreen::handleEvents(const PlayerInput (&inputs)[kMaxPlayers]) {
    const uint64_t now = SDL_GetTicks();
    std::erase_if(m_effects, [now](const Effect& effect) { return now >= effect.startMs + effect.lengthMs; });
    for (const Event& event : m_world.events()) {
        addEffect(event, now);
        if (event.type == EventType::PlayerExited) {
            m_exitMs[event.player] = now;
        }
    }

    for (int i = 0; i < m_world.playerCount(); i++) {
        m_anims[i].update(m_world.player(i), i, m_world.events(), inputs[i]);
    }
    playSounds();
    updateLoops();
}

void PlayScreen::playSounds() {
    if (!m_sounds) {
        return;
    }
    bool played[static_cast<int>(Sound::Count)] = {};
    const auto play = [&](Sound sound) {
        if (!played[static_cast<int>(sound)]) {
            played[static_cast<int>(sound)] = true;
            m_sounds->play(sound);
        }
    };
    // A buddy's own voice: the Franka sound, or the Tilda one right after it.
    static_assert(static_cast<int>(Sound::TildaOops) == static_cast<int>(Sound::FrankaOops) + kTilda);
    const auto voice = [&](Sound frankaSound, int player) {
        if (player >= 0 && player < kMaxPlayers) {
            play(static_cast<Sound>(static_cast<int>(frankaSound) + m_characters[player]));
        }
    };

    for (const PendingSound& pending : m_pendingSounds) {
        if (pending.tick <= m_ticksSinceStart) {
            play(pending.sound);
        }
    }
    std::erase_if(m_pendingSounds, [this](const PendingSound& pending) { return pending.tick <= m_ticksSinceStart; });

    // The clock ticks each second of the last ten.
    const int ticksLeft = m_world.ticksLeft();
    if (m_level.timeLimit > 0 && m_world.result() == LevelResult::Playing && ticksLeft > 0 &&
        ticksLeft <= kHurryTicks && ticksLeft % kTicksPerSecond == 0) {
        play(Sound::ClockTick);
    }

    // What each player did this tick: a player who moved without digging, collecting
    // or pushing took a step.
    bool busy[kMaxPlayers] = {};
    bool leashBlocked[kMaxPlayers] = {};
    for (const Event& event : m_world.events()) {
        if (event.player < 0 || event.player >= kMaxPlayers) {
            continue;
        }
        if (event.type == EventType::Dug || event.type == EventType::Collected || event.type == EventType::Pushed) {
            busy[event.player] = true;
        } else if (event.type == EventType::LeashBlocked) {
            leashBlocked[event.player] = true;
        }
    }
    for (int i = 0; i < m_world.playerCount(); i++) {
        const PlayerState& player = m_world.player(i);
        const bool moved =
            player.pos.x != player.prevPos.x || player.pos.y != player.prevPos.y || player.doorTicks == 1;
        if (player.status == PlayerStatus::Alive && moved && !busy[i]) {
            play(Sound::Step);
        }
        if (leashBlocked[i] && !m_leashBlocked[i]) {
            play(Sound::LeashBump);
            voice(Sound::FrankaHmph, i);
        }
        m_leashBlocked[i] = leashBlocked[i];
    }

    // Dwarfs with nothing left to do, over their beer or asleep, or patting a monster.
    for (const World::DwarfInfo& dwarf : m_world.dwarfs()) {
        if (dwarf.mood == World::DwarfMood::Patting && onScreen(dwarf.pos.x, dwarf.pos.y) &&
            patTicks(dwarf) % kDwarfPatEvery == 1) {
            play(Sound::DwarfPat);  // each time his hand comes down
        }
        if (dwarf.mood != World::DwarfMood::Idle || !onScreen(dwarf.pos.x, dwarf.pos.y)) {
            continue;
        }
        const uint64_t since = m_world.tickCount() - dwarf.idleSince;
        const uint64_t part = since / kDwarfSipTicks;
        if (dwarf.pastime == World::kNap && since % kDwarfSnoreTicks == 0 && !World::stirring(dwarf)) {
            play(Sound::DwarfSnore);
        }
        if (dwarf.pastime == World::kBeer && since % kDwarfSipTicks == 0) {
            const uint64_t picture = part % kDwarfBeerPictures;
            if (picture == kDwarfDrinkPictures[0] || picture == kDwarfDrinkPictures[1]) {
                play(Sound::DwarfGulp);
            } else if (picture == kDwarfAhhPicture) {
                play(Sound::DwarfAhh);
            } else if (picture == kDwarfHiccupPicture) {
                play(Sound::DwarfHiccup);
            }
        }
    }

    for (const Event& event : m_world.events()) {
        // The players are always heard, and what concerns the whole level (the exit
        // opening, the time running out); the rest only on screen.
        const bool everywhere = event.type == EventType::LiftOpened || event.type == EventType::TimeUp;
        if (event.player < 0 && !everywhere && !onScreen(event.x, event.y)) {
            continue;
        }
        if (event.type == EventType::Landed) {
            switch (event.tile) {
                case TileType::Emerald:
                    play(Sound::EmeraldLand);
                    break;
                case TileType::Diamond:
                case TileType::StarOpal:
                    play(Sound::DiamondLand);
                    break;
                case TileType::Boulder:
                    play(Sound::BoulderLand);
                    break;
                case TileType::Nut:
                case TileType::HardNut:
                    play(Sound::NutLand);
                    break;
                default:
                    break;
            }
            continue;
        }
        switch (event.type) {
            case EventType::Dug: {
                // Digging on the way is a soft crunch underfoot; digging without
                // moving (a reach) gets the full scoop.
                const PlayerState& player = m_world.player(event.player);
                play(player.reach.x != 0 || player.reach.y != 0 ? Sound::Dig : Sound::DigWalk);
                break;
            }
            case EventType::Pushed:
                play(Sound::Push);
                // Now and then a grunt of effort, not with every push.
                if (event.player >= 0 && event.player < kMaxPlayers &&
                    m_ticksSinceStart - m_lastEffortTick[event.player] >= kEffortPauseTicks && SDL_rand(2) == 0) {
                    m_lastEffortTick[event.player] = m_ticksSinceStart;
                    voice(Sound::FrankaEffort, event.player);
                }
                break;
            case EventType::DynamitePlaced:
                play(Sound::DynamitePlace);
                break;
            case EventType::LanternLit:
                play(Sound::LanternLight);
                break;
            case EventType::LanternOut:
                play(Sound::LanternOut);
                break;
            case EventType::PlayerDied:
                // "Whoa!" as she's struck; the puff once she has shown struck (see
                // addEffect).
                voice(Sound::FrankaOops, event.player);
                m_pendingSounds.push_back({Sound::DeathPoof, m_ticksSinceStart + kShockTicks});
                break;
            case EventType::PlayerExited:
                play(Sound::ExitEnter);
                voice(Sound::FrankaCheer, event.player);
                break;
            case EventType::Collected:
                switch (event.tile) {
                    case TileType::Emerald:
                        play(Sound::CollectEmerald);
                        break;
                    case TileType::Diamond:
                        play(Sound::CollectDiamond);
                        break;
                    case TileType::StarOpal:
                        play(Sound::CollectOpal);
                        break;
                    case TileType::Key:
                        play(Sound::CollectKey);
                        break;
                    case TileType::Dynamite:
                        play(Sound::CollectDynamite);
                        break;
                    default:
                        break;
                }
                break;
            case EventType::Cracked:
                // A hard nut takes two knocks: a clonk, then the shell gives way.
                play(event.tile == TileType::HardNut    ? Sound::NutKnock
                     : event.tile == TileType::StarOpal ? Sound::NutOpen
                                                        : Sound::NutCrack);
                break;
            case EventType::Smashed:
                play(Sound::DiamondSmash);
                break;
            case EventType::Eaten:
                play(Sound::NibblerEat);
                break;
            case EventType::DwarfDug:
                play(Sound::Dig);
                break;
            case EventType::DwarfTook:
                play(Sound::EmeraldLand);
                break;
            case EventType::DwarfStruck:
                play(Sound::DwarfStrike);
                m_pendingSounds.push_back({Sound::DwarfHa, m_ticksSinceStart + kDwarfLaughTicks});
                break;
            case EventType::DwarfDied:
                play(Sound::DwarfDeath);
                break;
            case EventType::DwarfGrumbled:
                if (m_ticksSinceStart - m_lastGrumbleTick >= kGrumblePauseTicks) {
                    m_lastGrumbleTick = m_ticksSinceStart;
                    play(Sound::DwarfGrumble);
                }
                break;
            case EventType::DwarfWoke:
                play(Sound::DwarfGrumble);
                break;
            case EventType::DwarfRobbed:
                play(Sound::DwarfRobbed);
                break;
            case EventType::DwarfFurious:
                play(Sound::DwarfHey);
                break;
            case EventType::DwarfSetOff:
                play(Sound::DwarfCharge);
                break;
            case EventType::ChestFilled:
                play(Sound::ChestFill);
                break;
            case EventType::ChestEmptied:
                play(Sound::ChestEmpty);
                break;
            case EventType::Exploded:
                // Chain reactions set off many at once: one boom a tick. A Glimmerbug
                // also showers gems.
                play(Sound::Explosion);
                if (event.tile == TileType::Glimmerbug) {
                    play(Sound::GlimmerbugBurst);
                }
                break;
            case EventType::Crumbled:
                play(Sound::Crumble);
                break;
            case EventType::GhostRevealed:
                play(Sound::GhostReveal);
                break;
            case EventType::Sank:
                play(Sound::Sink);
                break;
            case EventType::Swallowed:
                play(Sound::GooSwallow);
                break;
            case EventType::Transformed:
                play(Sound::PrismTransform);
                break;
            case EventType::Dripped:
                play(Sound::MossDrip);
                break;
            case EventType::Splashed:
                play(Sound::MossSplash);
                break;
            case EventType::MossCreeping: {
                bool buddyThere = false;
                for (int i = 0; i < m_world.playerCount(); i++) {
                    const PlayerState& player = m_world.player(i);
                    buddyThere = buddyThere || (player.status == PlayerStatus::Alive && player.pos.x == event.x &&
                                                player.pos.y == event.y);
                }
                if (buddyThere || m_ticksSinceStart - m_lastMossCreepTick >= kMossCreepPauseTicks) {
                    m_lastMossCreepTick = m_ticksSinceStart;
                    play(Sound::MossCreep);
                }
                break;
            }
            case EventType::MossHardened:
                play(event.tile == TileType::Emerald ? Sound::MossHardenGems : Sound::MossHardenStone);
                break;
            case EventType::WentThroughDoor:
                play(Sound::DoorOpen);
                break;
            case EventType::LiftOpened:
                play(Sound::ExitOpen);
                break;
            case EventType::TimeUp:
                play(Sound::TimeUp);
                break;
            default:
                break;
        }
    }
}

void PlayScreen::updateLoops() {
    if (!m_sounds) {
        return;
    }
    bool fuse = false;
    bool glimmerbugMoved = false;
    bool termiteMoved = false;
    bool flutterMoved = false;
    int nibblersMoved = 0;
    const int firstX = SDL_max(0, m_camera.x() / kTileSize);
    const int firstY = SDL_max(0, m_camera.y() / kTileSize);
    const int lastX = SDL_min(m_world.width() - 1, (m_camera.x() + kPlayfieldWidth - 1) / kTileSize);
    const int lastY = SDL_min(m_world.height() - 1, (m_camera.y() + kPlayfieldHeight - 1) / kTileSize);
    for (int y = firstY; y <= lastY; y++) {
        for (int x = firstX; x <= lastX; x++) {
            const TileType type = m_world.at(x, y).type;
            const GridPos from = m_world.movedFrom(x, y);
            // One shut in scrabbles at the walls, so it's heard like one on the move
            // (a Termite at its own pace: it only steps every kTermiteMoveInterval).
            const bool scrabbling =
                isEnemy(type) && m_world.isShutIn(x, y) &&
                (type != TileType::Termite || m_world.termiteStepsNow(x, y));
            const bool moved = from.x != 0 || from.y != 0 || scrabbling;
            fuse = fuse || (type == TileType::Dynamite && m_world.isLit(x, y));
            glimmerbugMoved = glimmerbugMoved || (type == TileType::Glimmerbug && moved);
            termiteMoved = termiteMoved || (type == TileType::Termite && moved);
            flutterMoved = flutterMoved || (type == TileType::Flutter && moved);
            nibblersMoved += type == TileType::Nibbler && moved ? 1 : 0;
        }
    }
    m_sounds->setLoop(Loop::Fuse, fuse);
    // Enemies on the move (or scrabbling, shut in): beetles scuttle and termites click
    // their jaws with every step; moths flutter every third, and one of the Nibblers says something
    // now and then.
    if (glimmerbugMoved) {
        m_sounds->play(Sound::GlimmerbugPatter);
    }
    if (termiteMoved) {
        m_sounds->play(Sound::TermiteWalk);
    }
    if (flutterMoved && m_ticksSinceStart % kFlutterFlapTicks == 0) {
        m_sounds->play(Sound::FlutterFlap);
    }
    if (nibblersMoved > 0 && m_ticksSinceStart >= m_nextNibblerTick) {
        m_sounds->play(Sound::NibblerYam);
        const int random = SDL_max(kNibblerCrowdRandomTicks, kNibblerRandomTicks - nibblersMoved);
        m_nextNibblerTick = m_ticksSinceStart + kNibblerPauseTicks + SDL_rand(random + 1);
    }
}

bool PlayScreen::onScreen(int x, int y) const {
    const int left = x * kTileSize - m_camera.x();
    const int top = y * kTileSize - m_camera.y();
    return left + kTileSize > 0 && left < kPlayfieldWidth && top + kTileSize > 0 && top < kPlayfieldHeight;
}

const PlayScreen::Effect* PlayScreen::crumbling(GridPos pos, uint64_t ms) const {
    for (const Effect& effect : m_effects) {
        if (isDug(effect.anim) && effect.pos.x == pos.x && effect.pos.y == pos.y && ms >= effect.startMs &&
            ms < effect.startMs + effect.lengthMs) {
            return &effect;
        }
    }
    return nullptr;
}

const PlayScreen::Effect* PlayScreen::mossGrowing(GridPos pos, uint64_t ms) const {
    for (const Effect& effect : m_effects) {
        if (effect.anim == TileAnim::MossGrow && effect.pos.x == pos.x && effect.pos.y == pos.y &&
            ms >= effect.startMs && ms < effect.startMs + effect.lengthMs) {
            return &effect;
        }
    }
    return nullptr;
}

int PlayScreen::crumbleFrame(const Effect& effect, uint64_t ms) {
    const uint64_t elapsed = ms - effect.startMs;
    return SDL_min(kCrumbleFrames - 1, static_cast<int>(elapsed * kCrumbleFrames / effect.lengthMs));
}

bool PlayScreen::edgeShown(int side, const Effect* next, uint64_t ms, SDL_Rect& part) {
    part = {0, 0, kTileSize, kTileSize};
    if (!next) {
        return true;
    }
    // Next to dirt that's still crumbling away, the bite opens up as the front gets
    // there, so no dark seam runs ahead of it: beyond it, once it's all gone; beside
    // it, as far as the front has got.
    const int frame = crumbleFrame(*next, ms);
    if (next->anim == TileAnim::DugOut) {
        // Bursting open from the middle: along the stretch of this side the hole has
        // reached (it's round), and all of it once it's all gone.
        if (frame == kCrumbleFrames - 1) {
            return true;
        }
        const float reach = static_cast<float>(kBurstReach * (frame + 1)) / kCrumbleFrames;
        const float half = static_cast<float>(kTileSize) / 2;
        if (reach <= half) {
            return false;
        }
        const int spread = static_cast<int>(SDL_sqrtf(reach * reach - half * half));
        const int low = SDL_max(0, kTileSize / 2 - spread);
        if (side % 2 == 0) {  // top or bottom: the stretch runs across
            part.x = low;
            part.w = kTileSize - 2 * low;
        } else {
            part.y = low;
            part.h = kTileSize - 2 * low;
        }
        return true;
    }
    const int dir = static_cast<int>(next->dir);
    if ((side + 2) % 4 == dir) {
        return frame == kCrumbleFrames - 1;
    }
    if (side == dir) {
        return true;  // where the buddy is
    }
    const int front = SDL_min(kTileSize, kTileSize * (frame + 1) / kCrumbleFrames + 1);
    switch (next->dir) {
        case Direction::Up:
            part.y = kTileSize - front;
            part.h = front;
            break;
        case Direction::Right:
            part.w = front;
            break;
        case Direction::Down:
            part.h = front;
            break;
        case Direction::Left:
            part.x = kTileSize - front;
            part.w = front;
            break;
    }
    return true;
}

void PlayScreen::addEffect(const Event& event, uint64_t now) {
    Effect effect;
    effect.pos = {event.x, event.y};
    effect.startMs = now;
    const auto frames = [&effect](TileAnim anim, int count, uint64_t lengthMs) {
        effect.anim = anim;
        effect.frames = count;
        effect.lengthMs = lengthMs;
    };
    switch (event.type) {
        case EventType::PlayerDied:
            // The buddy shows struck for a moment first (see playeranim.h).
            frames(TileAnim::Poof, 6, kTickMs * kDeathPuffTicks);
            effect.startMs = now + kTickMs * kShockTicks;
            effect.overPlayers = true;
            // Struck walking into an enemy, the buddy lunges half into its cell.
            if (event.player >= 0 && event.player < m_world.playerCount()) {
                const GridPos lunge = m_world.player(event.player).lunge;
                effect.offsetX = lunge.x * kTileSize / 2;
                effect.offsetY = lunge.y * kTileSize / 2;
            }
            break;
        case EventType::Dug: {
            // A buddy walking in slides across the cell in a tick, so the front must
            // keep ahead of them, or they'd leave a strip of dirt behind them that
            // only crumbles once they've passed. Reaching in, the dirt bursts open
            // from the middle in a puff of dirt.
            const bool walkedIn = event.player >= 0 && event.player < m_world.playerCount() &&
                                  m_world.player(event.player).pos.x == event.x &&
                                  m_world.player(event.player).pos.y == event.y;
            effect.dir = static_cast<Direction>(event.variant & 3);
            if (walkedIn) {
                frames(static_cast<TileAnim>(static_cast<int>(TileAnim::DugUp) + (event.variant & 3)),
                       kCrumbleFrames, kTickMs * 4 / 5);
                break;
            }
            Effect puff = effect;
            puff.anim = TileAnim::DirtPuff;
            puff.frames = 6;
            puff.lengthMs = kDirtPuffMs;
            m_effects.push_back(puff);
            frames(TileAnim::DugOut, kCrumbleFrames, kBurstMs);
            break;
        }
        case EventType::DwarfDug:
            effect.dir = static_cast<Direction>(event.variant & 3);
            frames(static_cast<TileAnim>(static_cast<int>(TileAnim::DugUp) + (event.variant & 3)), kCrumbleFrames,
                   kTickMs * 4 / 5);
            break;
        case EventType::Collected:
        case EventType::DwarfTook:
        case EventType::ChestFilled:
        case EventType::ChestEmptied:
        case EventType::Eaten:
            frames(TileAnim::Burst, 5, 320);
            effect.overPlayers = true;
            break;
        case EventType::WentThroughDoor: {
            // The door stands open while the buddy goes through it, then shuts behind
            // them. Its front (the arch, the leaf, the step) is drawn over them, so
            // they pass behind it.
            effect.sprite = static_cast<Sprite>(static_cast<int>(Sprite::DoorOpenRed) + event.variant);
            effect.lengthMs = event.player < 0 ? kDoorOpenDwarfMs : kDoorOpenMs;
            Effect front = effect;
            front.sprite = static_cast<Sprite>(static_cast<int>(Sprite::DoorFrontRed) + event.variant);
            front.overPlayers = true;
            m_effects.push_back(front);
            break;
        }
        case EventType::Splashed:
            effect.offsetY = 8 - kTileSize;  // up off the new moss, not lost against it
            frames(TileAnim::Splash, 8, 480);
            break;
        case EventType::MossGrew:
            frames(TileAnim::MossGrow, kMossGrowFrames, kMossGrowMs);
            effect.tile = event.tile;
            break;
        case EventType::Swallowed:
            effect.pos.y -= 1;  // up out of the waves, into the cave above
            effect.offsetY = kLavaWaveDepth;
            frames(TileAnim::Gulp, 8, 520);
            break;
        case EventType::Cracked:
            frames(TileAnim::Rubble, 6, 380);
            break;
        case EventType::Smashed:
            frames(TileAnim::Shatter, 6, 380);
            effect.overPlayers = true;
            break;
        case EventType::MossHardened:
            m_hardenOrigin = effect.pos;
            return;
        case EventType::CellHardened: {
            // A wave across the patch, outward from where it started.
            const int distance = abs(event.x - m_hardenOrigin.x) + abs(event.y - m_hardenOrigin.y);
            effect.startMs = now + SDL_min(distance * kHardenWaveMs, kHardenWaveMaxMs);
            frames(TileAnim::Harden, 5, 450);
            break;
        }
        case EventType::Sank:
            frames(TileAnim::SandPuff, 6, 380);
            break;
        case EventType::Crumbled:
            effect.pos.y--;  // at the wall, as the boulder drops out of it
            frames(TileAnim::Rubble, 6, 380);
            break;
        case EventType::LiftOpened:
            // At every exit: the chains and padlock fade away over the open archway
            // (drawn under it already), in a burst of sparkles.
            for (int y = 0; y < m_world.height(); y++) {
                for (int x = 0; x < m_world.width(); x++) {
                    if (m_world.at(x, y).type != TileType::Lift) {
                        continue;
                    }
                    Effect chains = effect;
                    chains.pos = {x, y};
                    chains.sprite = Sprite::LiftClosed;
                    chains.fade = true;
                    chains.lengthMs = kLiftUnlockMs;
                    m_effects.push_back(chains);
                    Effect burst = effect;
                    burst.pos = {x, y};
                    burst.anim = TileAnim::Burst;
                    burst.frames = 5;
                    burst.lengthMs = kLiftUnlockMs;
                    m_effects.push_back(burst);
                }
            }
            return;
        case EventType::PlayerExited:
            // Stars round the buddy as they fade into the light (see render).
            frames(TileAnim::Sprinkle, 8, kExitFadeMs);
            effect.startMs = now + kTickMs;
            effect.overPlayers = true;
            break;
        default:
            return;
    }
    m_effects.push_back(effect);
}

void PlayScreen::renderEffects(SDL_Renderer* renderer, const Tileset& tileset, const Tileset& anims, bool overPlayers,
                               int cameraX, int cameraY, uint64_t ms) const {
    for (const Effect& effect : m_effects) {
        if (effect.overPlayers != overPlayers || ms < effect.startMs || ms >= effect.startMs + effect.lengthMs) {
            continue;
        }
        if (isDug(effect.anim) || effect.anim == TileAnim::MossGrow) {
            continue;  // drawn with the terrain (see render)
        }
        const float sx = static_cast<float>(effect.pos.x * kTileSize + effect.offsetX - cameraX);
        const float sy = static_cast<float>(kHudHeight + effect.pos.y * kTileSize + effect.offsetY - cameraY);
        const float progress = static_cast<float>(ms - effect.startMs) / static_cast<float>(effect.lengthMs);
        if (effect.frames > 0) {
            if (anims.loaded()) {
                const int frame = SDL_min(effect.frames - 1, static_cast<int>(progress * effect.frames));
                anims.drawCell(renderer, frame, static_cast<int>(effect.anim), sx, sy);
            }
        } else {
            tileset.draw(renderer, effect.sprite, sx, sy, 0.0, effect.fade ? 1.0f - progress : 1.0f);
        }
    }
}

void PlayScreen::updateCamera(float alpha) {
    float targetX = 0;
    float targetY = 0;
    cameraTarget(alpha, targetX, targetY);

    const Uint64 now = SDL_GetTicksNS();
    const float seconds = m_lastCameraUpdateNs == 0 ? 0.0f : static_cast<float>(now - m_lastCameraUpdateNs) / 1e9f;
    m_lastCameraUpdateNs = now;
    m_camera.follow(targetX, targetY, m_world.playerCount() == 1, kCameraMaxSpeed * SDL_min(seconds, 0.1f));
}

void PlayScreen::playerPixel(int index, float alpha, float& x, float& y) const {
    const PlayerState& player = m_world.player(index);
    if (player.alive() && player.doorTicks > 0) {
        // Through a door: one cell a tick, like walking. The sim has the buddy on
        // the far side already; draw them reaching the door, then the far side.
        const GridPos& d = player.doorDir;
        const int behind = player.doorTicks;  // cells still to go at the tick's start
        x = lerpPixel(player.pos.x - behind * d.x, player.pos.x - (behind - 1) * d.x, alpha);
        y = lerpPixel(player.pos.y - behind * d.y, player.pos.y - (behind - 1) * d.y, alpha);
    } else {
        x = lerpPixel(player.prevPos.x, player.pos.x, alpha);
        y = lerpPixel(player.prevPos.y, player.pos.y, alpha);
    }

    // Leaning into a move the leash blocked, and back.
    const float lean = SDL_floorf(SDL_sinf(alpha * SDL_PI_F) * kBumpPixels);
    x += static_cast<float>(player.bump.x) * lean;
    y += static_cast<float>(player.bump.y) * lean;
}

// The centre of the players still in play: one player, or the midpoint of two.
void PlayScreen::cameraTarget(float alpha, float& x, float& y) const {
    float sumX = 0;
    float sumY = 0;
    int count = 0;
    for (int i = 0; i < m_world.playerCount(); i++) {
        if (m_world.player(i).alive()) {
            float px = 0;
            float py = 0;
            playerPixel(i, alpha, px, py);
            sumX += px + kTileSize / 2.0f;
            sumY += py + kTileSize / 2.0f;
            count++;
        }
    }

    if (count > 0) {
        x = sumX / static_cast<float>(count);
        y = sumY / static_cast<float>(count);
    } else {
        x = static_cast<float>(m_camera.x() + kPlayfieldWidth / 2);
        y = static_cast<float>(m_camera.y() + kPlayfieldHeight / 2);
    }
}

bool PlayScreen::drawAnimatedTerrain(SDL_Renderer* renderer, const Tileset& anims, const Cell& cell, int x, int y,
                                     float sx, float sy, uint64_t ms) const {
    if (!anims.loaded()) {
        return false;
    }
    TileAnim anim = TileAnim::GooPool;
    if (cell.type == TileType::GooPool) {
        anims.drawCell(renderer, tileAnimFrame(TileAnim::GooPool, x, y, ms), lavaPoolRow(x, y), sx, sy);
        return true;
    } else if (cell.type == TileType::PrismWall && m_world.prismActive()) {
        anim = TileAnim::PrismWall;
    } else if (cell.type == TileType::Lift && m_world.liftOpen()) {
        anim = TileAnim::Lift;
    } else {
        return false;
    }
    anims.drawCell(renderer, tileAnimFrame(anim, x, y, ms), static_cast<int>(anim), sx, sy);
    for (int k = 0; anim == TileAnim::PrismWall && k < kPrismGlints; k++) {
        float dx = 0;
        float dy = 0;
        const int glint = prismGlint(x, y, k, ms, dx, dy);
        if (glint >= 0) {
            anims.drawCell(renderer, glint, static_cast<int>(TileAnim::Twinkle), sx + dx, sy + dy);
        }
    }
    return true;
}

bool PlayScreen::lavaAt(int x, int y) const {
    return x >= 0 && y >= 0 && x < m_world.width() && y < m_world.height() && m_world.at(x, y).type == TileType::GooPool;
}

void PlayScreen::drawLavaSurface(SDL_Renderer* renderer, const Tileset& anims, int x, int y, float sx, float sy,
                                 uint64_t ms) const {
    const auto typeAt = [this](int cx, int cy) {
        const bool inside = cx >= 0 && cy >= 0 && cx < m_world.width() && cy < m_world.height();
        return inside ? m_world.at(cx, cy).type : TileType::Bedrock;
    };
    // Bubbles only where they have room: open cave, or something in it.
    const auto openAt = [&typeAt](int cx, int cy) {
        const TileType type = typeAt(cx, cy);
        return type == TileType::Empty || type == TileType::Explosion || isObject(type) || isEnemy(type);
    };

    if (!anims.loaded() || !lavaAt(x, y) || lavaAt(x, y - 1) || typeAt(x, y - 1) == TileType::Bedrock) {
        return;
    }
    // The pool's surface, under anything but rock: whatever moves or gets dug away above,
    // it stays the same.
    anims.drawCell(renderer, tileAnimFrame(TileAnim::LavaSurface, x, y, ms),
                   static_cast<int>(TileAnim::LavaSurface) + x % 2, sx, sy);
    if (openAt(x, y - 1)) {
        TileAnim bubble = TileAnim::LavaBubble;
        const int frame = lavaBubbleFrame(x, y - 1, ms, bubble);
        if (frame >= 0) {
            anims.drawCell(renderer, frame, static_cast<int>(bubble), sx, sy - kTileSize + kLavaWaveDepth);
        }
    }
}

void PlayScreen::render(SDL_Renderer* renderer, const Tileset& tileset, const Tileset& players, const Tileset& enemies,
                        const Tileset& anims, float alpha) const {
    const uint64_t ms = SDL_GetTicks();
    const int cameraX = m_camera.x();
    const int cameraY = m_camera.y();

    // Only the cells at least partly on screen.
    // (A cave narrower or lower than the screen is centred: the camera is then at a
    // negative position.)
    const int firstX = SDL_max(0, cameraX / kTileSize);
    const int firstY = SDL_max(0, cameraY / kTileSize);
    const int lastX = SDL_min(m_world.width() - 1, (cameraX + kPlayfieldWidth - 1) / kTileSize);
    const int lastY = SDL_min(m_world.height() - 1, (cameraY + kPlayfieldHeight - 1) / kTileSize);

    const auto screenX = [&](int levelPixelX) { return static_cast<float>(levelPixelX - cameraX); };
    const auto screenY = [&](int levelPixelY) { return static_cast<float>(kHudHeight + levelPixelY - cameraY); };

    const SDL_Rect playfield = {0, kHudHeight, kPlayfieldWidth, kPlayfieldHeight};
    SDL_SetRenderClipRect(renderer, &playfield);

    const bool liftOpen = m_world.liftOpen();
    const bool prismActive = m_world.prismActive();

    // Whether the cell at (x, y) is open, so soft terrain next to it shows a ragged
    // edge: cave, or what stands in it (doors and the exit stand in cave too), or a
    // ghost wall nobody has found yet, which must look just like cave.
    constexpr int kSideDx[] = {0, 1, 0, -1};  // top, right, bottom, left (as Direction)
    constexpr int kSideDy[] = {-1, 0, 1, 0};
    constexpr int kCornerDx[] = {-1, 1, 1, -1};  // top left, top right, bottom right, bottom left
    constexpr int kCornerDy[] = {-1, -1, 1, 1};
    const auto opensOnto = [this](int x, int y) {
        if (x < 0 || y < 0 || x >= m_world.width() || y >= m_world.height()) {
            return false;
        }
        const Cell& cell = m_world.at(x, y);
        const TileType type = cell.type;
        return type == TileType::Empty || type == TileType::Explosion || type == TileType::Door ||
               type == TileType::Lift || isObject(type) || isEnemy(type) ||
               (type == TileType::GhostWall && cell.variant == 0);
    };
    // Glowmoss creeping into the cell at (x, y), or null.
    const auto creepInto = [this](int x, int y) -> const World::MossCreep* {
        for (const World::MossCreep& creep : m_world.mossCreeping()) {
            if (creep.to.x == x && creep.to.y == y) {
                return &creep;
            }
        }
        return nullptr;
    };
    // The frame of the moss swelling in a cell it's about to take; on the last one
    // the cell looks just like the moss it becomes.
    const auto creepFrame = [alpha](const World::MossCreep& creep) {
        const float crept = static_cast<float>(creep.ticks - creep.ticksLeft) + alpha;
        return SDL_clamp(static_cast<int>(crept * kCreepFrames / creep.ticks), 0, kCreepFrames - 1);
    };
    // Moss bursting out to fill a cell: how far either side of the middle of each
    // side it has reached that side, in pixels (kTileSize / 2 once it's full).
    const auto growSpread = [ms](const Effect& grow) {
        const int frame =
            SDL_min(kMossGrowFrames - 1, static_cast<int>((ms - grow.startMs) * kMossGrowFrames / grow.lengthMs));
        if (frame == kMossGrowFrames - 1) {
            return kTileSize / 2;
        }
        const float reach = kMossBud + static_cast<float>((kMossGrowTo - kMossBud) * (frame + 1)) / kMossGrowFrames;
        const float half = static_cast<float>(kTileSize) / 2;
        return reach <= half ? 0 : static_cast<int>(SDL_sqrtf(reach * reach - half * half));
    };
    // What's at (x, y), as the edges of the terrain next to it see it.
    const auto surround = [&](int x, int y) {
        Surround around;
        if (x >= 0 && y >= 0 && x < m_world.width() && y < m_world.height()) {
            const TileType type = m_world.at(x, y).type;
            around.type = type;
            around.open = opensOnto(x, y);
        }
        return around;
    };

    // Pass 1: terrain, and the empty cave behind objects and enemies. Whatever sinks
    // into quicksand shows only its top, less and less, and once it has gone under
    // it's hidden, like whatever lies sunk in the sand from the start.
    for (int y = firstY; y <= lastY; y++) {
        for (int x = firstX; x <= lastX; x++) {
            const Cell& cell = m_world.at(x, y);
            const bool onBackground = isObject(cell.type) || isEnemy(cell.type);
            const Sprite sprite = onBackground ? Sprite::Empty : spriteForCell(cell, liftOpen, prismActive);
            const float sx = screenX(x * kTileSize);
            const float sy = screenY(y * kTileSize);
            const Effect* grew = cell.type == TileType::Glowmoss ? mossGrowing({x, y}, ms) : nullptr;
            if (cell.type == TileType::Door || cell.type == TileType::Lift) {
                // Their arches stand in the cave, which shows round them.
                tileset.draw(renderer, terrainVariant(Sprite::Empty, x, y), sx, sy);
            }
            if (grew) {
                // Moss bursting out to fill the cell: what it was underneath.
                tileset.draw(renderer, terrainVariant(grew->tile == TileType::Dirt ? Sprite::Dirt : Sprite::Empty, x, y),
                             sx, sy);
            } else if (!drawAnimatedTerrain(renderer, anims, cell, x, y, sx, sy, ms)) {
                if (cell.type == TileType::Glowmoss) {
                    tileset.drawDimmed(renderer, sprite, sx, sy, glowmossBrightness(ms));
                } else {
                    tileset.draw(renderer, terrainVariant(sprite, x, y), sx, sy);
                }
            }
            drawLavaSurface(renderer, anims, x, y, sx, sy, ms);
            // Dirt just dug out crumbles away in front of the buddy: its own dirt, with
            // the ragged edges it had, eaten away by the crumble frames (which hold
            // only what's gone). With the terrain, so whatever drops into the hole is
            // drawn over it.
            const Effect* dug = crumbling({x, y}, ms);
            if (dug && anims.loaded()) {
                tileset.draw(renderer, terrainVariant(Sprite::Dirt, x, y), sx, sy);
                for (int side = 0; side < 4; side++) {
                    const int nx = x + kSideDx[side];
                    const int ny = y + kSideDy[side];
                    // Not towards dirt dug after this one: that edge wasn't there yet.
                    const Effect* next = crumbling({nx, ny}, ms);
                    const Sprite edge = edgeToward(TileType::Dirt, surround(nx, ny));
                    if (edge != Sprite::Empty && (!next || next->startMs <= dug->startMs)) {
                        tileset.draw(renderer, raggedEdge(edge, side, x, y), sx, sy);
                    }
                }
                anims.drawCell(renderer, crumbleFrame(*dug, ms), static_cast<int>(dug->anim), sx, sy);
            }
            // Dirt and glowmoss are ragged where they meet open cave (or what stands in
            // it), and moss where it meets dirt or quicksand; they're packed against
            // walls (see edgeToward), which stay straight, as does quicksand.
            const TileType soft = cell.type;
            Sprite bite = Sprite::Empty;  // the edges towards open cave
            Sprite rim = Sprite::Empty;   // drawn separately, pulsing with the moss
            if (soft == TileType::Dirt || (soft == TileType::Glowmoss && !grew)) {
                bite = edgeToward(soft, {TileType::Empty, true});
                rim = soft == TileType::Glowmoss ? Sprite::MossRimTop : Sprite::Empty;
            }
            if (bite != Sprite::Empty) {
                const float brightness = glowmossBrightness(ms);
                // Each side's edge is drawn in up to two parts of the cell.
                SDL_Rect parts[4][2];
                int partCount[4] = {};
                Sprite bites[4] = {};
                // Towards dirt still crumbling away, the bite it had towards the dirt,
                // whole, under the cave's as that opens up (see edgeShown).
                Sprite under[4] = {};
                // Sides drawn as they'll stay, so their corners can be rounded off.
                bool settled[4] = {};
                for (int side = 0; side < 4; side++) {
                    const int nx = x + kSideDx[side];
                    const int ny = y + kSideDy[side];
                    // Next to moss bursting out to fill its cell, the edge this cell
                    // had towards it stays where the moss hasn't got to yet.
                    if (const Effect* growing = mossGrowing({nx, ny}, ms)) {
                        const Sprite before = growing->tile == TileType::Empty
                                                  ? bite
                                                  : edgeToward(soft, {growing->tile, false});
                        if (before != Sprite::Empty) {
                            bites[side] = before;
                            partCount[side] = sideStretch(side, growSpread(*growing), false, parts[side]);
                        }
                        continue;
                    }
                    bites[side] = edgeToward(soft, surround(nx, ny));
                    if (bites[side] == Sprite::Empty) {
                        settled[side] = true;
                        continue;
                    }
                    if (bites[side] != bite) {  // towards softer terrain: all along
                        parts[side][partCount[side]++] = {0, 0, kTileSize, kTileSize};
                        settled[side] = true;
                        continue;
                    }
                    const Effect* next = crumbling({nx, ny}, ms);
                    if (next) {
                        under[side] = edgeToward(soft, {TileType::Dirt, false});
                    } else {
                        settled[side] = true;
                    }
                    if (edgeShown(side, next, ms, parts[side][0])) {
                        partCount[side] = 1;
                    }
                }
                // The moss's rims first, so no rim pixel lands in the bite of the next
                // side round a corner; then the bites.
                for (int side = 0; side < 4 && rim != Sprite::Empty; side++) {
                    if (under[side] != Sprite::Empty) {
                        tileset.drawDimmed(renderer, raggedEdge(rim, side, x, y), sx, sy, brightness);
                        continue;
                    }
                    for (int i = 0; i < partCount[side]; i++) {
                        tileset.drawPart(renderer, raggedEdge(rim, side, x, y), sx, sy, parts[side][i], brightness);
                    }
                }
                for (int side = 0; side < 4; side++) {
                    if (under[side] != Sprite::Empty) {
                        tileset.draw(renderer, raggedEdge(under[side], side, x, y), sx, sy);
                    }
                    for (int i = 0; i < partCount[side]; i++) {
                        tileset.drawPart(renderer, raggedEdge(bites[side], side, x, y), sx, sy, parts[side][i]);
                    }
                }
                // The corners, rounded off where both sides by them are drawn as they'll
                // stay and nothing across the corner is still crumbling or growing.
                Surround around[3][3];
                for (int dy = -1; dy <= 1; dy++) {
                    for (int dx = -1; dx <= 1; dx++) {
                        around[dy + 1][dx + 1] = surround(x + dx, y + dy);
                    }
                }
                for (int corner = 0; corner < 4; corner++) {
                    const int sideB = (corner + 3) % 4;
                    const GridPos across = {x + kCornerDx[corner], y + kCornerDy[corner]};
                    if (!settled[corner] || !settled[sideB] || crumbling(across, ms) || mossGrowing(across, ms)) {
                        continue;
                    }
                    const EdgeCorner round = edgeCorner(around, corner);
                    if (round.set == Sprite::Empty) {
                        continue;
                    }
                    if (rim != Sprite::Empty) {
                        tileset.drawDimmed(renderer, cornerPiece(rim, round.inner, corner), sx, sy, brightness);
                    }
                    tileset.draw(renderer, cornerPiece(round.set, round.inner, corner), sx, sy);
                }
            }
            // Glowmoss bursting out to fill the cell as it takes it: over what the cell
            // was (with the edges it had, where the moss hasn't got to yet), and with
            // the moss's own ragged edges along the stretches it has reached.
            if (grew && anims.loaded()) {
                const float brightness = glowmossBrightness(ms);
                const int spread = growSpread(*grew);
                SDL_Rect parts[2];
                if (grew->tile == TileType::Dirt) {
                    for (int side = 0; side < 4; side++) {
                        const Sprite edge = edgeToward(TileType::Dirt, surround(x + kSideDx[side], y + kSideDy[side]));
                        if (edge != Sprite::Empty) {
                            const int count = sideStretch(side, spread, false, parts);
                            for (int i = 0; i < count; i++) {
                                tileset.drawPart(renderer, raggedEdge(edge, side, x, y), sx, sy, parts[i]);
                            }
                        }
                    }
                }
                const int frame =
                    SDL_min(kMossGrowFrames - 1, static_cast<int>((ms - grew->startMs) * kMossGrowFrames / grew->lengthMs));
                anims.drawCell(renderer, frame, static_cast<int>(TileAnim::MossGrow), sx, sy, false, 0.0, 1.0f,
                               brightness);
                for (int pass = 0; pass < 2; pass++) {  // rims first, then the bites
                    for (int side = 0; side < 4; side++) {
                        const Sprite edge =
                            edgeToward(TileType::Glowmoss, surround(x + kSideDx[side], y + kSideDy[side]));
                        if (edge == Sprite::Empty) {
                            continue;
                        }
                        const int count = sideStretch(side, spread, true, parts);
                        for (int i = 0; i < count; i++) {
                            if (pass == 0) {
                                tileset.drawPart(renderer, raggedEdge(Sprite::MossRimTop, side, x, y), sx, sy, parts[i],
                                                 brightness);
                            } else {
                                tileset.drawPart(renderer, raggedEdge(edge, side, x, y), sx, sy, parts[i]);
                            }
                        }
                    }
                }
            }
            // Glowmoss about to take this cell: a bud of moss swells in the middle, so
            // a buddy standing here can see it coming.
            if (const World::MossCreep* creep = creepInto(x, y); creep && anims.loaded()) {
                anims.drawCell(renderer, creepFrame(*creep), static_cast<int>(TileAnim::Creep), sx, sy, false, 0.0,
                               1.0f, glowmossBrightness(ms));
            }
            // A door that can be entered sparkles: a key door whose key the buddies
            // hold, or the open exit.
            const bool enterable =
                (cell.type == TileType::Door && m_world.hasKey(static_cast<KeyColor>(cell.variant))) ||
                (cell.type == TileType::Lift && liftOpen);
            if (enterable && anims.loaded()) {
                anims.drawCell(renderer, tileAnimFrame(TileAnim::Sprinkle, x, y, ms),
                               static_cast<int>(TileAnim::Sprinkle), sx, sy);
            }

            const Cell& sunk = m_world.quicksandContent(x, y);
            const bool atSurface = y > 0 && m_world.at(x, y - 1).type != TileType::Quicksand;
            const int rows = kTileSize * m_world.timerAt(x, y) / kSinkTicks;
            if (sunk.type != TileType::Empty && atSurface && rows > 0) {
                tileset.drawSunk(renderer, spriteForCell(sunk, liftOpen), screenX(x * kTileSize),
                                 screenY(y * kTileSize), rows);
                if (anims.loaded()) {
                    anims.drawCell(renderer, tileAnimFrame(TileAnim::SandRipple, x, y, ms),
                                   static_cast<int>(TileAnim::SandRipple), screenX(x * kTileSize),
                                   screenY(y * kTileSize));
                }
            }
        }
    }

    // Pass 2: objects and enemies, sliding in from where they were last tick. One row
    // and column beyond the screen too, since those may be sliding into view.
    const int objectFirstX = SDL_max(0, firstX - 1);
    const int objectFirstY = SDL_max(0, firstY - 1);
    const int objectLastX = SDL_min(m_world.width() - 1, lastX + 1);
    const int objectLastY = SDL_min(m_world.height() - 1, lastY + 1);
    for (int y = objectFirstY; y <= objectLastY; y++) {
        for (int x = objectFirstX; x <= objectLastX; x++) {
            const Cell& cell = m_world.at(x, y);
            if (isObject(cell.type) || isEnemy(cell.type)) {
                GridPos from = m_world.movedFrom(x, y);
                float progress = alpha;
                if (cell.type == TileType::Termite) {
                    // A Termite steps only every kTermiteMoveInterval ticks, so it takes
                    // that long to walk over: half way the tick it moves, the rest the
                    // next, legs going all the while, instead of stop and go.
                    const size_t i = static_cast<size_t>(y * m_world.width() + x);
                    if (from.x != 0 || from.y != 0) {
                        progress = alpha / kTermiteMoveInterval;
                    } else if (i < m_lastMoves.size() && (m_lastMoves[i].x != 0 || m_lastMoves[i].y != 0)) {
                        from = m_lastMoves[i];
                        progress = (1.0f + alpha) / kTermiteMoveInterval;
                    }
                }
                float px = lerpPixel(x + from.x, x, progress);
                float py = lerpPixel(y + from.y, y, progress);
                if (isEnemy(cell.type)) {
                    if (const World::DwarfInfo* friendly = m_world.pattedBy(x, y)) {
                        const bool down = patHandDown(*friendly);
                        py += down ? kPattedDip : 0.0f;
                        px += (friendly->pos.x < x ? -kPattedNuzzle : kPattedNuzzle) * (down ? 2.0f : 1.0f);
                    }
                }
                const bool dropFalling = cell.type == TileType::Drop && (from.y < 0 || m_world.isHalfwayIn(x, y));
                if (dropFalling) {
                    // A drop takes kDropMoveInterval ticks per cell, so it glides
                    // over all of them: the tick it moves, it covers the first part
                    // of the way; while it waits, the rest. A drop that isn't on its
                    // way anywhere just hangs in its cell.
                    const int waited = kDropMoveInterval - 1 - m_world.timerAt(x, y);
                    const float progress = (static_cast<float>(waited) + alpha) / kDropMoveInterval;
                    py = SDL_floorf((static_cast<float>(y - 1) + progress) * kTileSize);
                    // Just let go by the moss: it starts from where it hung.
                    if (y >= 2 && m_world.at(x, y - 2).type == TileType::Glowmoss) {
                        py -= SDL_floorf(kDropHangLift * (1.0f - progress));
                    }
                } else if (cell.type == TileType::Drop && y >= 1 && m_world.at(x, y - 1).type == TileType::Glowmoss) {
                    py -= kDropHangLift;  // hanging from the moss, its tip in the moss's ragged edge
                }

                if (isEnemy(cell.type) && enemies.loaded()) {
                    // Its legs (or jaws) only go while it actually moves: one that's
                    // blocked, pausing or shut in stands still.
                    const bool moving = from.x != 0 || from.y != 0;
                    const Direction facing = m_world.facing(x, y);
                    // Each at its own point in its cycle, so a crowd doesn't move in step.
                    const uint64_t own = ms + static_cast<uint64_t>(m_world.animPhase(x, y)) * kEnemyPhaseMs;
                    const SheetCell frame = enemyFrame(cell.type, moving, facing, own);
                    const int turned = m_world.turnedBy(x, y);
                    // A quick quarter turn at the start of the tick, easing out.
                    const double turn = SDL_min(1.0, static_cast<double>(alpha) / kTurnPart);
                    const double angle = frame.angle - 90.0 * turned * (1.0 - turn) * (1.0 - turn);
                    enemies.drawCell(renderer, frame.column, frame.row, screenX(static_cast<int>(px)),
                                     screenY(static_cast<int>(py)), frame.flip, angle);
                    continue;
                }

                if (cell.type == TileType::Dwarf) {
                    for (const World::DwarfInfo& dwarf : m_world.dwarfs()) {
                        if (dwarf.pos.x == x && dwarf.pos.y == y && dwarf.mood != World::DwarfMood::Patting &&
                            !inDoorway(m_world, dwarf)) {
                            const SDL_FPoint place = dwarfPlace(dwarf, alpha);
                            drawDwarf(renderer, tileset, dwarf, screenX(static_cast<int>(place.x)),
                                      screenY(static_cast<int>(place.y)), ms, alpha);
                        }
                    }
                    continue;
                }

                Sprite sprite = spriteForCell(cell, liftOpen);
                if (cell.type == TileType::Dynamite && m_world.isLit(x, y)) {
                    // The fuse sparks, faster as it burns down.
                    const int period = m_world.timerAt(x, y) > kTicksPerSecond ? 2 : 1;
                    sprite = (m_world.timerAt(x, y) / period) % 2 ? Sprite::DynamiteLit : Sprite::Dynamite;
                }
                double angle = 0.0;
                if (rolls(cell.type) && static_cast<size_t>(y * m_world.width() + x) < m_rolls.size()) {
                    const Roll& roll = m_rolls[static_cast<size_t>(y * m_world.width() + x)];
                    if (roll.moved) {
                        angle = roll.from + (roll.to - roll.from) * alpha;
                    } else if (roll.settling) {
                        // Back upright the short way, easing out.
                        double from = SDL_fmod(static_cast<double>(roll.from), 360.0);
                        if (from < 0.0) {
                            from += 360.0;
                        }
                        if (from > 180.0 || (from == 180.0 && roll.dir < 0)) {
                            from -= 360.0;
                        }
                        const double t = SDL_min(1.0, static_cast<double>(alpha) / kSettlePart);
                        angle = from * (1.0 - t) * (1.0 - t);
                    }
                }
                const float sx = screenX(static_cast<int>(px));
                const float sy = screenY(static_cast<int>(py));
                if (anims.loaded() && cell.type == TileType::Drop) {
                    // Stretched and rippling as it falls; swelling and settling as it hangs.
                    const int wobble = tileAnimFrame(TileAnim::Drop, x, y, ms);
                    anims.drawCell(renderer, dropFalling ? wobble : 4 + wobble, static_cast<int>(TileAnim::Drop), sx,
                                   sy);
                    continue;
                }
                if (anims.loaded() && cell.type == TileType::Bomb) {
                    anims.drawCell(renderer, tileAnimFrame(TileAnim::Bomb, x, y, ms), static_cast<int>(TileAnim::Bomb),
                                   sx, sy, false, angle);
                    continue;
                }
                if (cell.type == TileType::Lantern && cell.variant != 0) {
                    if (!lanternShowsLit(m_world, x, y, ms)) {
                        tileset.draw(renderer, Sprite::Lantern, sx, sy);
                        continue;
                    }
                    if (anims.loaded()) {
                        anims.drawCell(renderer, tileAnimFrame(TileAnim::Lantern, x, y, ms),
                                       static_cast<int>(TileAnim::Lantern), sx, sy);
                        continue;
                    }
                }
                if (cell.type == TileType::StarOpal && anims.loaded()) {
                    drawStarOpal(renderer, anims, x, y, ms, sx, sy, angle);
                } else {
                    tileset.draw(renderer, sprite, sx, sy, angle);
                }
                float glintX = 0;
                float glintY = 0;
                for (int k = 0; cell.type == TileType::StarOpal && anims.loaded() && k < kOpalGlints; k++) {
                    const int sparkle = opalGlint(x, y, k, ms, glintX, glintY);
                    if (sparkle >= 0) {
                        anims.drawCell(renderer, sparkle, static_cast<int>(TileAnim::Twinkle), sx + glintX, sy + glintY);
                    }
                }
                const int glint = twinkleFrame(x, y, ms);
                // A gem only twinkles while upright: the glint sits on one of its facets.
                if (anims.loaded() && glint >= 0 && angle == 0.0 && twinkleOffset(cell.type, glintX, glintY)) {
                    anims.drawCell(renderer, glint, static_cast<int>(TileAnim::Twinkle), sx + glintX, sy + glintY);
                }
            }
        }
    }

    // Dwarfs patting a monster: over it, as their arm reaches across.
    for (const World::DwarfInfo& dwarf : m_world.dwarfs()) {
        if (dwarf.mood != World::DwarfMood::Patting) {
            continue;
        }
        const bool left = m_world.facing(dwarf.pos.x, dwarf.pos.y) == Direction::Left;
        const float side = left ? -1.0f : 1.0f;
        const SDL_FPoint place = dwarfPlace(dwarf, alpha);
        const float sx = screenX(static_cast<int>(place.x)) + side * kDwarfPatLean;
        const float sy = screenY(static_cast<int>(place.y));
        const bool down = patHandDown(dwarf);
        const auto his = [&](Sprite sprite) { return dwarf.king ? kingSprite(sprite) : sprite; };
        tileset.drawFlipped(renderer, his(down ? Sprite::DwarfPatB : Sprite::DwarfPat), sx, sy, left);
        tileset.drawFlipped(renderer, his(down ? Sprite::DwarfPatArmB : Sprite::DwarfPatArm), sx + side * kTileSize, sy,
                            left);
        if (dwarf.gems > 0) {
            tileset.drawFlipped(renderer, Sprite::DwarfSack, sx, sy, left);
        }
        const float since = static_cast<float>(patTicks(dwarf)) + alpha - (kDwarfPatTicks - kHeartTicks);
        if (since >= 0.0f) {
            const float rise = since / kHeartTicks;
            tileset.draw(renderer, Sprite::Heart, screenX((dwarf.pos.x + (left ? -1 : 1)) * kTileSize),
                         sy - SDL_floorf(kTileSize * (0.6f + 0.35f * rise)), 0.0, SDL_min(1.0f, 3.0f * (1.0f - rise)));
        }
    }

    renderEffects(renderer, tileset, anims, false, cameraX, cameraY, ms);

    // Dwarfs on their way through a door: in the open doorway, not behind it.
    for (const World::DwarfInfo& dwarf : m_world.dwarfs()) {
        if (inDoorway(m_world, dwarf)) {
            const SDL_FPoint place = dwarfPlace(dwarf, alpha);
            drawDwarf(renderer, tileset, dwarf, screenX(static_cast<int>(place.x)), screenY(static_cast<int>(place.y)),
                      ms, alpha);
        }
    }

    // Pass 3: players, sliding smoothly between cells and walking (see playeranim.h).
    // One who just died shows struck, shaking, where it happened; one who just came
    // back fades in among sprinkling stars.
    for (int i = 0; i < m_world.playerCount(); i++) {
        const PlayerAnim& anim = m_anims[i];
        const bool struck = !m_world.player(i).alive() && anim.struck();
        // Going into the exit: walking in for a tick, then fading into its light.
        const bool exiting = m_world.player(i).status == PlayerStatus::Exited && m_exitMs[i] != 0 &&
                             ms < m_exitMs[i] + kTickMs + kExitFadeMs;
        if (!m_world.player(i).alive() && !struck && !exiting) {
            continue;
        }
        float px = 0;
        float py = 0;
        if (struck) {
            // Where they died; walking into an enemy, lunging half into its cell.
            const GridPos where = m_world.player(i).pos;
            const GridPos lunge = m_world.player(i).lunge;
            const float into = anim.lunge(alpha) * static_cast<float>(kTileSize / 2);
            px = static_cast<float>(where.x * kTileSize) + static_cast<float>(lunge.x) * into +
                 static_cast<float>((ms / kShakeMs) % 2 == 0 ? -kShakePixels : kShakePixels);
            py = static_cast<float>(where.y * kTileSize) + static_cast<float>(lunge.y) * into;
        } else {
            playerPixel(i, alpha, px, py);
        }
        const float sx = screenX(static_cast<int>(px));
        const float sy = screenY(static_cast<int>(py));
        if (players.loaded()) {
            const SheetCell cell = anim.frame(m_characters[i], alpha);
            float opacity = 1.0f;
            if (exiting) {
                const uint64_t since = ms - m_exitMs[i];
                opacity = since < kTickMs ? 1.0f
                                          : 1.0f - static_cast<float>(since - kTickMs) / static_cast<float>(kExitFadeMs);
            }
            players.drawCell(renderer, cell.column, cell.row, sx, sy, cell.flip, 0.0, SDL_clamp(opacity, 0.0f, 1.0f));
        } else if (!struck) {
            tileset.draw(renderer, spriteForCharacter(m_characters[i]), screenX(static_cast<int>(px)),
                         screenY(static_cast<int>(py)));
        }
    }

    // Pass 4: explosion clouds, over everything they swallow. A cloud plays its
    // animation once over the ticks it lasts; neighbouring cells are mirrored, so a
    // blast doesn't look stamped.
    for (int y = firstY; y <= lastY; y++) {
        for (int x = firstX; x <= lastX; x++) {
            if (m_world.at(x, y).type != TileType::Explosion) {
                continue;
            }
            const int timer = m_world.timerAt(x, y);
            const float sx = screenX(x * kTileSize);
            const float sy = screenY(y * kTileSize);
            if (anims.loaded()) {
                const float progress = (static_cast<float>(kExplosionTicks - timer) + alpha) / kExplosionTicks;
                const int frame = SDL_clamp(static_cast<int>(progress * kExplosionFrames), 0, kExplosionFrames - 1);
                anims.drawCell(renderer, frame, static_cast<int>(TileAnim::Explosion), sx, sy, (x + y) % 2 != 0);
            } else {
                tileset.draw(renderer, timer > 1 ? Sprite::ExplosionFresh : Sprite::ExplosionFading, sx, sy);
            }
        }
    }

    renderEffects(renderer, tileset, anims, true, cameraX, cameraY, ms);

    SDL_SetRenderClipRect(renderer, nullptr);
    renderHud(renderer, tileset);

    if (m_nameShown && m_ticksSinceStart < kLevelNameTicks) {
        renderLevelName(renderer);
    }
    if (endBoxShown() && !m_endBoxClosed) {
        renderEndBox(renderer);
    }
}

// Where a dwarf is drawn, in pixels in the cave: his steps don't start and end with the
// ticks, so he glides from one into the next by his own clock.
SDL_FPoint PlayScreen::dwarfPlace(const World::DwarfInfo& dwarf, float alpha) const {
    const auto along = [](SDL_FPoint from, const World::DwarfGlide& glide, float time) {
        const float done = SDL_clamp((time - static_cast<float>(glide.start)) / static_cast<float>(glide.length), 0.0f, 1.0f);
        return SDL_FPoint{from.x + (static_cast<float>(glide.to.x) - from.x) * done,
                          from.y + (static_cast<float>(glide.to.y) - from.y) * done};
    };
    SDL_FPoint place = {static_cast<float>(dwarf.pos.x), static_cast<float>(dwarf.pos.y)};
    if (dwarf.glide.start > 0) {
        const float now = 2.0f * (static_cast<float>(m_world.tickCount()) + alpha);
        place = {static_cast<float>(dwarf.glide.from.x), static_cast<float>(dwarf.glide.from.y)};
        if (dwarf.glideBefore.start > 0) {  // it may still be under way
            const SDL_FPoint before = {static_cast<float>(dwarf.glideBefore.from.x),
                                       static_cast<float>(dwarf.glideBefore.from.y)};
            place = along(before, dwarf.glideBefore, SDL_min(now, static_cast<float>(dwarf.glide.start)));
        }
        place = along(place, dwarf.glide, now);
    }
    return {SDL_floorf(place.x * kTileSize), SDL_floorf(place.y * kTileSize)};
}

void PlayScreen::drawDwarf(SDL_Renderer* renderer, const Tileset& tileset, const World::DwarfInfo& dwarf, float sx,
                           float sy, uint64_t ms, float alpha) const {
    // How he moves, from the side (heading right), from the front and from behind.
    enum { kSide, kFront, kBack, kNumViews };
    using S = Sprite;
    struct View {
        Sprite stand;
        Sprite walk[4];
        Sprite dig[4];
    };
    static constexpr View kCalm[kNumViews] = {
        {S::DwarfStand,
         {S::DwarfWalk, S::DwarfWalkB, S::DwarfWalkC, S::DwarfWalkD},
         {S::DwarfDig, S::DwarfDigB, S::DwarfDigC, S::DwarfDigD}},
        {S::DwarfFrontStand,
         {S::DwarfFrontWalk, S::DwarfFrontStand, S::DwarfFrontWalkB, S::DwarfFrontStand},
         {S::DwarfFrontDig, S::DwarfFrontDigB, S::DwarfFrontDigC, S::DwarfFrontDigD}},
        {S::DwarfBackStand,
         {S::DwarfBackWalk, S::DwarfBackStand, S::DwarfBackWalkB, S::DwarfBackStand},
         {S::DwarfBackDig, S::DwarfBackDigB, S::DwarfBackDigC, S::DwarfBackDigD}}};
    static constexpr View kFurious[kNumViews] = {
        {S::DwarfFuryRun,
         {S::DwarfFuryRun, S::DwarfFuryRunB, S::DwarfFuryRunC, S::DwarfFuryRunD},
         {S::DwarfFuryDig, S::DwarfFuryDigB, S::DwarfFuryDigC, S::DwarfFuryDigD}},
        {S::DwarfFuryFrontRun,
         {S::DwarfFuryFrontRun, S::DwarfFuryFrontRun, S::DwarfFuryFrontRunB, S::DwarfFuryFrontRunB},
         {S::DwarfFuryFrontDig, S::DwarfFuryFrontDigB, S::DwarfFuryFrontDigC, S::DwarfFuryFrontDigD}},
        {S::DwarfFuryBackRun,
         {S::DwarfFuryBackRun, S::DwarfFuryBackRun, S::DwarfFuryBackRunB, S::DwarfFuryBackRunB},
         {S::DwarfFuryBackDig, S::DwarfFuryBackDigB, S::DwarfFuryBackDigC, S::DwarfFuryBackDigD}}};
    // His beer, now and then, when no other dwarf's looking.
    static constexpr Sprite kEvening[] = {S::DwarfBeer,  S::DwarfDrink, S::DwarfBeer,
                                          S::DwarfDrink, S::DwarfFoam,  S::DwarfHiccup};

    static_assert(std::size(kEvening) == kDwarfBeerPictures);

    using Mood = World::DwarfMood;
    const Direction facing = m_world.facing(dwarf.pos.x, dwarf.pos.y);
    int view = facing == Direction::Down ? kFront : facing == Direction::Up ? kBack : kSide;
    Sprite sprite;
    if (dwarf.mood == Mood::Idle) {
        view = kFront;
        const uint64_t since = m_world.tickCount() - dwarf.idleSince;
        sprite = World::stirring(dwarf) && since / kDwarfBlinkTicks % 2 != 0 ? S::DwarfFrontStand
                 : dwarf.pastime == World::kNap
                     ? (since % kDwarfSnoreTicks < kDwarfSnoreTicks / 2 ? S::DwarfNap : S::DwarfNapB)
                     : kEvening[since / kDwarfSipTicks % std::size(kEvening)];
    } else if (dwarf.furious && (dwarf.mood == Mood::Angry || dwarf.mood == Mood::Waiting)) {
        view = kFront;  // shaking his fists
        sprite = ms / kDwarfRageMs % 2 ? S::DwarfFuryStampB : S::DwarfFuryStamp;
    } else if (dwarf.mood == Mood::Angry) {
        const bool second = ms / kDwarfStampMs % 2 != 0;
        if (view == kSide) {
            sprite = second ? S::DwarfAngryB : S::DwarfAngry;
        } else {
            view = kFront;
            sprite = second ? S::DwarfFrontAngryB : S::DwarfFrontAngry;
        }
    } else {
        const View& pictures = (dwarf.furious ? kFurious : kCalm)[view];
        sprite = pictures.stand;
        if (dwarf.mood == Mood::Walking) {
            sprite = pictures.walk[ms / (dwarf.furious ? kDwarfRunMs : kDwarfWalkMs) % 4];
        } else if (dwarf.mood == Mood::Digging) {
            // One stroke for each cell of dirt: raised, down, and the dirt flies.
            const float done = (static_cast<float>(kDwarfDigHalfTicks - dwarf.wait) + 2.0f * alpha) / kDwarfDigHalfTicks;
            sprite = pictures.dig[done < 0.35f ? 0 : done < 0.5f ? 1 : done < 0.85f ? 2 : 3];
        } else if (dwarf.mood == Mood::Striking) {
            sprite = pictures.dig[dwarf.wait > kDwarfStrikeTicks ? 2 : 3];
        }
    }

    if (dwarf.king) {
        sprite = kingSprite(sprite);
    }
    const bool flip = view == kSide && facing == Direction::Left;
    if (dwarf.gems > 0 && view == kFront) {
        tileset.draw(renderer, S::DwarfSackFront, sx, sy);
    }
    tileset.drawFlipped(renderer, sprite, sx, sy, flip);
    if (dwarf.gems > 0 && view != kFront) {
        tileset.drawFlipped(renderer, view == kBack ? S::DwarfSackBack : S::DwarfSack, sx, sy, flip);
    }
    if (dwarf.wokeAt > 0 && m_world.tickCount() - dwarf.wokeAt < static_cast<uint64_t>(kDwarfWakeTicks)) {
        drawTextShadowed(renderer, sx + kTileSize / 2.0f, sy - kDwarfHuhAbove, "?!", kUiHighlight, 1, Align::Center);
    }
}

// The box once the level is decided: well done, everyone was struck, or out of time.
void PlayScreen::renderEndBox(SDL_Renderer* renderer) const {
    const bool won = m_world.result() == LevelResult::Complete;
    const bool outOfTime = timeUp();
    const char* heading = tr(won ? Str::WellDone : outOfTime ? Str::TimeUp : Str::Oops);

    const float centreY = kHudHeight + kPlayfieldHeight / 2.0f;
    const float height = (won ? 56.0f : 44.0f) * kUiScale;
    const SDL_FRect box = {kLogicalWidth / 4.0f, centreY - height / 2, kLogicalWidth / 2.0f, height};
    drawPanel(renderer, box.x, box.y, box.w, box.h);

    float y = box.y + 8 * kUiScale;
    drawTextShadowed(renderer, kLogicalWidth / 2.0f, y, heading, kUiHighlight, 1, Align::Center);
    y += 18 * kUiScale;
    if (won) {
        // The cave plays on behind the box, so this is when the level was won.
        const int seconds = static_cast<int>(m_endTick) / kTicksPerSecond;
        char line[48];
        snprintf(line, sizeof(line), tr(Str::ResultFormat), m_world.gems(), seconds / 60, seconds % 60);
        drawText(renderer, kLogicalWidth / 2.0f, y, line, kUiText, 1, Align::Center);
        y += 12 * kUiScale;
    }
    const char* help = tr(won ? Str::ContinueHelp : Str::TryAgainHelp);
    drawText(renderer, kLogicalWidth / 2.0f, y, help, kUiText, 1, Align::Center);
}

void PlayScreen::renderLevelName(SDL_Renderer* renderer) const {
    const float y = kHudHeight + 12 * kUiScale;
    drawTextShadowed(renderer, kLogicalWidth / 2.0f, y, levelName(m_level).c_str(), kUiHighlight, 1, Align::Center);
}

// Left: the shared inventory (keys, dynamite).
// Right: time limit and gems collected out of the quota.
void PlayScreen::renderHud(SDL_Renderer* renderer, const Tileset& tileset) const {
    setDrawColor(renderer, kUiBackground);
    const SDL_FRect hud = {0, 0, kLogicalWidth, kHudHeight};
    SDL_RenderFillRect(renderer, &hud);

    float x = kHudGap;
    for (int color = 0; color < kNumKeyColors; color++) {
        if (m_world.hasKey(static_cast<KeyColor>(color))) {
            tileset.draw(renderer, spriteForCell({TileType::Key, static_cast<uint8_t>(color)}, false), x, 0);
            x += kTileSize - kHudGap;
        }
    }

    if (m_world.dynamite() > 0) {
        x += 2 * kHudGap;
        tileset.draw(renderer, Sprite::Dynamite, x, 0);
        char sticks[8];
        snprintf(sticks, sizeof(sticks), "%d", SDL_min(m_world.dynamite(), 99));
        drawText(renderer, x + kTileSize, kHudTextY, sticks, kUiText);
    }

    char gems[16];
    snprintf(gems, sizeof(gems), "%d/%d", SDL_min(m_world.gems(), 999), m_level.quota);
    const float gemsX = kLogicalWidth - 2 * kHudGap;
    drawText(renderer, gemsX, kHudTextY, gems, m_world.liftOpen() ? kUiHighlight : kUiText, 1, Align::Right);

    const float gemsWidth = textWidth(gems);
    const float iconX = gemsX - gemsWidth - kTileSize - kHudGap;
    tileset.draw(renderer, Sprite::Emerald, iconX, 0);

    float leftX = iconX;
    if (m_world.hasDwarfChest()) {
        // Lit up as soon as robbing the chest would do.
        const int inChest = m_world.chestValue();
        char chest[16];
        snprintf(chest, sizeof(chest), "%d", SDL_min(inChest, 999));
        const float chestX = iconX - 4 * kHudGap;
        const bool enough = inChest > 0 && m_world.gems() + inChest >= m_level.quota;
        drawText(renderer, chestX, kHudTextY, chest, enough ? kUiHighlight : kUiText, 1, Align::Right);
        leftX = chestX - textWidth("999") - kTileSize - kHudGap;
        tileset.draw(renderer, inChest > 0 ? Sprite::ChestFull : Sprite::Chest, leftX, 0);
    }

    if (m_level.timeLimit > 0) {
        // Rounded up, so it shows 0:00 only once the time is really up.
        const int ticksLeft = m_world.ticksLeft();
        const int seconds = (ticksLeft + kTicksPerSecond - 1) / kTicksPerSecond;
        char time[16];
        snprintf(time, sizeof(time), "%d:%02d", seconds / 60, seconds % 60);
        drawText(renderer, leftX - 6 * kHudGap, kHudTextY, time, ticksLeft < kHurryTicks ? kUiError : kUiText, 1,
                 Align::Right);
    }
}
