/*
 * world.cpp - The running level: players, gravity, crushing, explosions, enemies and
 * the special terrain.
 *
 * The rules here are the ones in the design doc, sections 5 to 7. The tests in
 * tests/worldtests.cpp pin them down case by case, so a rule change shows up there.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "world.h"

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <queue>
#include <tuple>

namespace {
    constexpr GridPos kSteps[4] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};  // by Direction

    GridPos stepOf(Direction direction) {
        return kSteps[static_cast<int>(direction)];
    }

    Direction turnLeft(Direction direction) {
        return static_cast<Direction>((static_cast<int>(direction) + 3) % 4);
    }

    Direction turnRight(Direction direction) {
        return static_cast<Direction>((static_cast<int>(direction) + 1) % 4);
    }

    Direction turnAround(Direction direction) {
        return static_cast<Direction>((static_cast<int>(direction) + 2) % 4);
    }

    // Things an explosion doesn't destroy but sets off: they explode one tick later.
    bool explodesWhenCaught(TileType type) {
        return type == TileType::Bomb || type == TileType::Dynamite || type == TileType::Dwarf || isEnemy(type);
    }

    // Whether nothing of what an explosion leaves behind can end up there.
    bool withstandsBlast(TileType type) {
        return type == TileType::Bedrock || type == TileType::Lift || type == TileType::Door ||
               type == TileType::StarOpal || type == TileType::Chest || type == TileType::HardNut ||
               explodesWhenCaught(type);
    }

    // What a falling object turns into on its way through an active prism wall.
    TileType throughPrism(TileType type) {
        switch (type) {
            case TileType::Boulder:
                return TileType::Emerald;
            case TileType::Emerald:
                return TileType::Diamond;
            case TileType::Diamond:
                return TileType::Boulder;
            default:
                return type;
        }
    }

    int distanceSquared(GridPos a, GridPos b) {
        const int dx = a.x - b.x;
        const int dy = a.y - b.y;
        return dx * dx + dy * dy;
    }

    int sign(int value) {
        return (value > 0) - (value < 0);
    }
}

void World::start(const Level& level, int playerCount) {
    m_width = level.width;
    m_height = level.height;
    m_cells = level.cells;
    m_state.assign(m_cells.size(), CellState{});
    // Boulders hidden in quicksand by the level.
    for (size_t i = 0; i < m_cells.size(); i++) {
        if (m_cells[i].type == TileType::Quicksand && m_cells[i].variant == kLoadedSand) {
            m_cells[i].variant = 0;
            m_state[i].after = {TileType::Boulder, 0};
        }
    }
    // A boulder (or anything heavy) placed on quicksand starts out sunk in it, out of
    // sight, and sinks on through from there.
    for (int y = 0; y + 1 < m_height; y++) {
        for (int x = 0; x < m_width; x++) {
            if (isHeavy(cellAt(x, y).type) && cellAt(x, y + 1).type == TileType::Quicksand &&
                stateAt(x, y + 1).after.type == TileType::Empty) {
                stateAt(x, y + 1).after = cellAt(x, y);
                cellAt(x, y) = {};
            }
        }
    }
    // Every enemy gets its own animation phase, from where it starts (not from the
    // random numbers, which the rules use).
    for (int y = 0; y < m_height; y++) {
        for (int x = 0; x < m_width; x++) {
            if (isEnemy(cellAt(x, y).type)) {
                stateAt(x, y).phase = static_cast<uint8_t>((static_cast<uint32_t>(x) * 2654435761u ^
                                                            static_cast<uint32_t>(y) * 40503u) >> 13);
            }
        }
    }
    // Every dwarf's home is the chest nearest to where he starts.
    m_dwarfs.clear();
    m_chests.clear();
    for (int y = 0; y < m_height; y++) {
        for (int x = 0; x < m_width; x++) {
            if (cellAt(x, y).type == TileType::Chest) {
                m_chests.push_back({{x, y}, level.chestGems});
                cellAt(x, y).variant = level.chestGems > 0 ? 1 : 0;
            } else if (cellAt(x, y).type == TileType::Dwarf) {
                DwarfInfo dwarf;
                dwarf.pos = {x, y};
                dwarf.king = cellAt(x, y).variant == kDwarfKing;
                cellAt(x, y).variant = 0;
                if (level.dwarfsAsleep) {
                    dwarf.sleeping = true;
                    dwarf.mood = DwarfMood::Idle;
                    dwarf.pastime = kNap;
                    dwarf.idleSince -= 5 * m_dwarfs.size();  // so they don't all snore at once
                }
                m_dwarfs.push_back(dwarf);
            }
        }
    }
    m_floodCells.clear();
    m_hasDwarfChest = !m_dwarfs.empty() && !m_chests.empty();
    for (DwarfInfo& dwarf : m_dwarfs) {
        for (size_t i = 0; i < m_chests.size(); i++) {
            if (i == 0 || distanceSquared(m_chests[i].pos, dwarf.pos) < distanceSquared(dwarf.chest, dwarf.pos)) {
                dwarf.chest = m_chests[i].pos;
            }
        }
    }
    for (int y = 0; y < kSurpriseSize; y++) {
        for (int x = 0; x < kSurpriseSize; x++) {
            m_surprise[y][x] = level.surprise[y][x];
        }
    }

    // xorshift32 must not start at 0; scrambling the seed a little also keeps
    // neighbouring seeds from starting out alike.
    m_random = level.seed * 2654435761u ^ 0x9E3779B9u;
    if (m_random == 0) {
        m_random = 1;
    }

    m_playerCount = playerCount;
    for (int i = 0; i < kMaxPlayers; i++) {
        PlayerState& player = m_players[i];
        player = {};
        if (i < playerCount) {
            player.status = PlayerStatus::Alive;
        }
        player.pos = level.starts[i];
        player.prevPos = level.starts[i];
    }

    m_gems = 0;
    m_quota = level.quota;
    m_keys = 0;
    m_dynamite = 0;

    m_ticksLeft = level.timeLimit * kTicksPerSecond;
    m_timeUp = false;
    m_mossMax = level.mossMax;
    m_mossDripsOnly = level.mossDripsOnly;
    m_mossDirtOnly = level.mossDirtOnly;
    m_mossEachPatch = level.mossEachPatch;
    m_mossGrowOneIn = level.mossGrowSeconds * kTicksPerSecond;
    m_mossDripOneIn = level.dripSeconds * kTicksPerSecond;
    m_crumbleOneIn = level.crumbleSeconds * kTicksPerSecond;
    m_lanternTicks = level.lanternSeconds * kTicksPerSecond;
    m_floodTicks = level.floodTicks;
    m_lanternRange = level.lanternRange;
    m_dwarfAngerTicks = level.dwarfAngerSeconds * kTicksPerSecond;
    m_termitesSideways = level.termitesSideways;
    m_prismTicks = level.prismSeconds * kTicksPerSecond;
    m_prismTicksLeft = 0;
    m_prism = PrismState::Dormant;

    m_lights.clear();
    m_explodeNow.clear();
    m_explodeNext.clear();
    m_events.clear();
    m_tickCount = 0;
}

void World::step(const PlayerInput (&inputs)[kMaxPlayers]) {
    m_events.clear();

    // Once everyone is through the lift the cave still goes on (drops fall, boulders
    // land) behind the "well done" box; nobody is left in it to get hurt.
    m_tickCount++;
    const bool liftWasOpen = liftOpen();
    for (CellState& state : m_state) {
        state.handled = false;
        state.halfway = false;
        state.fromX = 0;
        state.fromY = 0;
        state.turned = 0;
        state.stuck = false;
    }

    // Whatever an explosion caught last tick goes off this tick.
    m_explodeNow.swap(m_explodeNext);
    m_explodeNext.clear();

    // 1. Player 1 acts first, then Player 2.
    for (int i = 0; i < m_playerCount; i++) {
        movePlayer(i, inputs[i]);
    }

    // 2. Objects, enemies and active terrain, bottom to top, left to right. The border
    //    is always bedrock, so the scan (and every neighbour it looks at) stays inside
    //    the map.
    for (int y = m_height - 2; y >= 1; y--) {
        for (int x = 1; x < m_width - 1; x++) {
            const TileType type = cellAt(x, y).type;
            const CellState& state = stateAt(x, y);
            if (state.handled || state.fused) {
                continue;
            }
            if (isHeavy(type)) {
                updateObject(x, y);
            } else if (type == TileType::Drop) {
                updateDrop(x, y);
            } else if (isEnemy(type)) {
                updateEnemy(x, y);
            } else if (type == TileType::Dwarf) {
                updateDwarf(x, y);
            } else if (type == TileType::Quicksand && state.after.type != TileType::Empty) {
                updateQuicksand(x, y);
            } else if (type == TileType::CrumbleWall) {
                updateCrumbleWall(x, y);
            }
        }
    }
    settleTouches();
    growMoss();
    measureFlood();

    // 3. Explosions. Each one may queue more for the next tick, never for this one.
    for (const GridPos& pos : m_explodeNow) {
        explode(pos.x, pos.y);
    }
    m_explodeNow.clear();

    // 4. Timers.
    updateTimers();

    if (!liftWasOpen && liftOpen()) {
        addEvent(EventType::LiftOpened, 0, 0);
    }
}

LevelResult World::result() const {
    if (m_timeUp) {
        return LevelResult::Failed;
    }
    // It goes on while anyone is still in the cave: in 2P, when one buddy dies, the
    // other plays on alone. Once nobody is, it's won if somebody got out through the
    // lift, and lost if everybody died.
    bool anyExited = false;
    for (int i = 0; i < m_playerCount; i++) {
        if (m_players[i].alive()) {
            return LevelResult::Playing;
        }
        anyExited |= m_players[i].status == PlayerStatus::Exited;
    }
    return anyExited ? LevelResult::Complete : LevelResult::Failed;
}

// xorshift32: small, fast, and the same on every machine.
uint32_t World::random() {
    m_random ^= m_random << 13;
    m_random ^= m_random >> 17;
    m_random ^= m_random << 5;
    return m_random;
}

// --- Players -------------------------------------------------------------------

void World::movePlayer(int index, const PlayerInput& input) {
    PlayerState& player = m_players[index];
    player.prevPos = player.pos;
    player.doorTicks = std::max(0, player.doorTicks - 1);
    player.bump = {};
    player.blockedBy = {};
    player.touching = {};
    player.reach = {};
    player.strain = {};
    const bool actionReleased = player.action && !input.action;
    if (input.action && !player.action) {
        player.actionUsed = false;  // a new press
    }
    player.action = input.action;
    // Action with a direction held is a reach, even when the player can't move this
    // tick (still on the way through a door): letting go of it never drops dynamite.
    if (input.action && (input.up || input.down || input.left || input.right)) {
        player.actionUsed = true;
    }

    if (!player.alive() || result() != LevelResult::Playing) {
        return;
    }
    if (player.doorTicks > 0) {
        return;  // still on the way through a door
    }

    // Action alone lights a stick of dynamite from the shared inventory and drops it
    // right here; the player then walks away from it (or doesn't...). It happens when
    // the button is let go, so a press that turns into a reach (action + direction)
    // never drops dynamite by accident.
    if (actionReleased && !player.actionUsed && m_dynamite > 0 &&
        at(player.pos.x, player.pos.y).type == TileType::Empty) {
        cellAt(player.pos.x, player.pos.y) = {TileType::Dynamite, 0};
        CellState& fuse = stateAt(player.pos.x, player.pos.y);
        fuse = {};
        fuse.lit = true;
        fuse.timer = kDynamiteFuseTicks;
        m_dynamite--;
        addEvent(EventType::DynamitePlaced, player.pos.x, player.pos.y, index);
    }

    // One step per tick, one direction at a time. Vertical wins over horizontal.
    int dx = 0;
    int dy = 0;
    if (input.up) {
        dy = -1;
    } else if (input.down) {
        dy = 1;
    } else if (input.left) {
        dx = -1;
    } else if (input.right) {
        dx = 1;
    }

    if (dx == 0 && dy == 0) {
        return;
    }

    // Action + direction is a reach: dig, collect or push the neighbouring cell
    // without stepping into it.
    const bool reach = input.action;
    if (reach) {
        player.actionUsed = true;
        player.reach = {dx, dy};
    }

    // The bedrock border guarantees the target is inside the map.
    const int x = player.pos.x + dx;
    const int y = player.pos.y + dy;
    if (playerAt(x, y) >= 0) {
        return;
    }
    if (!reach && !leashAllows(index, x, y)) {
        player.bump = {dx, dy};
        addEvent(EventType::LeashBlocked, player.pos.x, player.pos.y, index);
        return;
    }

    Cell& target = cellAt(x, y);
    CellState& state = stateAt(x, y);
    switch (target.type) {
        case TileType::Empty:
            break;

        case TileType::Dirt:
            target = {};
            {
                const Direction dir = dy < 0 ? Direction::Up : dy > 0 ? Direction::Down : dx > 0 ? Direction::Right
                                                                                             : Direction::Left;
                addEvent(EventType::Dug, x, y, index, TileType::Dirt, static_cast<uint8_t>(dir));
            }
            break;

        case TileType::Emerald:
        case TileType::Diamond:
        case TileType::StarOpal:
            m_gems += gemValue(target.type);
            addEvent(EventType::Collected, x, y, index, target.type);
            gemSnatched(x, y, index);
            target = {};
            state = {};
            break;

        case TileType::Key:
            m_keys |= 1u << target.variant;
            addEvent(EventType::Collected, x, y, index, target.type);
            target = {};
            break;

        case TileType::Dynamite:
            if (state.fused || state.lit) {
                return;  // burning dynamite stays where it is
            }
            m_dynamite++;
            addEvent(EventType::Collected, x, y, index, target.type);
            target = {};
            break;

        case TileType::Boulder:
        case TileType::Bomb:
        case TileType::Nut:
        case TileType::HardNut:
            // Pushed sideways only, one cell, into empty cave, and not while it falls.
            // Nor when it's about to drop: pushed over a gap, it stood still for the
            // rest of that tick, and players act before objects, so without this,
            // holding the direction would carry it across the gap.
            if (dy == 0 && aboutToDrop(x, y)) {
                return;
            }
            if (dy != 0 || state.falling || state.fused || !isFree(x + dx, y)) {
                if (dy == 0) {
                    player.strain = {dx, 0};  // pushing hard, but it won't budge
                }
                return;
            }
            moveObject(x, y, x + dx, y);
            addEvent(EventType::Pushed, x + dx, y, index, cellAt(x + dx, y).type);
            // Pushed out over an enemy, it tips onto it: it counts as falling, so next
            // tick it crushes it if it's still there (and drops in after it if not).
            // That tick the player can step back from the bang.
            if (isEnemy(at(x + dx, y + 1).type)) {
                stateAt(x + dx, y).falling = true;
            }
            break;

        case TileType::Door: {
            // Keys are shared and never used up: whoever holds the colour goes
            // through, onto the cell beyond, if it's empty cave. The door stays.
            if (reach || !hasKey(static_cast<KeyColor>(target.variant))) {
                return;
            }
            const int beyondX = x + dx;
            const int beyondY = y + dy;
            if (!isFree(beyondX, beyondY) || !leashAllows(index, beyondX, beyondY)) {
                player.bump = {dx, dy};
                return;
            }
            player.pos = {beyondX, beyondY};
            player.doorTicks = 2;
            player.doorDir = {dx, dy};
            addEvent(EventType::WentThroughDoor, x, y, index, target.type, target.variant);
            return;
        }

        case TileType::GhostWall:
            if (target.variant == 0) {
                target.variant = 1;  // seen now, and stays seen
                addEvent(EventType::GhostRevealed, x, y, index);
            }
            return;

        case TileType::Lantern:
            // It burns for a while and goes out; only then can it be lit again.
            if (target.variant == 0) {
                target.variant = 1;
                m_lights.push_back({{x, y}, m_lanternTicks});
                addEvent(EventType::LanternLit, x, y, index);
            }
            return;

        case TileType::Dwarf: {
            // He's in the way, and grumbles. If he has nothing to do he steps aside, so he
            // can't shut anyone in for good.
            if (reach) {
                return;
            }
            player.blockedBy = {dx, dy};
            DwarfInfo& dwarf = dwarfAt(x, y);
            if (dwarf.furious) {
                return;
            }
            if (dwarf.sleeping) {
                wake(dwarf);
                return;
            }
            addEvent(EventType::DwarfGrumbled, x, y, index);
            if (dwarf.mood == DwarfMood::Idle || dwarf.looked > 0) {
                for (const GridPos& step : {GridPos{dy, dx}, GridPos{-dy, -dx}, GridPos{dx, dy}}) {
                    if (isFree(x + step.x, y + step.y) && !isHeavy(at(x + step.x, y + step.y - 1).type)) {
                        moveDwarf(dwarf, {x + step.x, y + step.y}, 2 * static_cast<int64_t>(m_tickCount),
                                  kDwarfStepHalfTicks);
                        dwarf.mood = DwarfMood::Waiting;
                        dwarf.looked = 0;
                        dwarf.wait = 2 * kDwarfAsideTicks;
                        break;
                    }
                }
            }
            return;
        }

        case TileType::Chest:
            for (ChestInfo& chest : m_chests) {
                if (chest.pos == GridPos{x, y} && chest.value > 0) {
                    m_gems += chest.value;
                    chest.value = 0;
                    target.variant = 0;
                    addEvent(EventType::ChestEmptied, x, y, index);
                    witness(index);
                }
            }
            return;

        case TileType::Lift:
            if (!liftOpen() || reach) {
                return;
            }
            player.status = PlayerStatus::Exited;
            player.pos = {x, y};
            addEvent(EventType::PlayerExited, x, y, index);
            return;

        case TileType::GooPool:
        case TileType::Drop:  // moss slime burns like goo
            if (!reach) {
                player.pos = {x, y};
                killPlayer(index);
            }
            return;

        default:
            // Touching an enemy is deadly, whoever walks into whom. (Reaching out
            // towards it is not touching it.) Players go first, so whether this one
            // gets there is settled once the enemies have moved: see settleTouches().
            if (isEnemy(target.type) && !reach) {
                player.touching = {dx, dy};
            }
            return;
    }

    if (!reach) {
        player.pos = {x, y};
    }
}

// The leash keeps both players within kLeashWidth x kLeashHeight tiles of each other.
// A move that would take them further apart than that is blocked; any other move is
// fine, even when they're already too far apart (it can't make things worse).
bool World::leashAllows(int index, int x, int y) const {
    if (m_playerCount < kMaxPlayers) {
        return true;
    }
    const PlayerState& self = m_players[index];
    const PlayerState& buddy = m_players[1 - index];
    if (!buddy.alive()) {
        return true;
    }

    const int newDx = abs(x - buddy.pos.x);
    const int newDy = abs(y - buddy.pos.y);
    const int oldDx = abs(self.pos.x - buddy.pos.x);
    const int oldDy = abs(self.pos.y - buddy.pos.y);
    if (newDx > kLeashWidth - 1 && newDx > oldDx) {
        return false;
    }
    if (newDy > kLeashHeight - 1 && newDy > oldDy) {
        return false;
    }
    return true;
}

// A player who walked into an enemy this tick touches it if it's still there now
// the enemies have moved (or another one moved in): they die, lunging into it. If it
// got away, they just bump into the cell it left. Without the wait, following a
// Nibbler that runs off would kill you while it's already a cell away.
void World::settleTouches() {
    for (int i = 0; i < m_playerCount; i++) {
        PlayerState& player = m_players[i];
        const GridPos d = player.touching;
        if (!player.alive() || (d.x == 0 && d.y == 0)) {
            continue;
        }
        if (isEnemy(at(player.pos.x + d.x, player.pos.y + d.y).type)) {
            player.lunge = d;
            killPlayer(i);
        } else {
            player.bump = d;
        }
    }
}

void World::killPlayer(int index) {
    PlayerState& player = m_players[index];
    if (!player.alive()) {
        return;
    }
    player.status = PlayerStatus::Dead;
    addEvent(EventType::PlayerDied, player.pos.x, player.pos.y, index);
}

// --- Objects -------------------------------------------------------------------

bool World::aboutToDrop(int x, int y) const {
    // The same checks as the start of updateObject: goo, quicksand, a free cell.
    const TileType below = at(x, y + 1).type;
    return below == TileType::GooPool ||
           (below == TileType::Quicksand && m_state[index(x, y + 1)].after.type == TileType::Empty) || isFree(x, y + 1);
}

void World::updateObject(int x, int y) {
    const TileType type = cellAt(x, y).type;
    const TileType below = cellAt(x, y + 1).type;
    CellState& state = stateAt(x, y);

    // 1. Goo swallows whatever falls into it.
    if (below == TileType::GooPool) {
        cellAt(x, y) = {};
        state = {};
        addEvent(EventType::Swallowed, x, y + 1, -1, type);
        return;
    }

    // 2. Quicksand takes it in, if it isn't already holding something.
    if (below == TileType::Quicksand && stateAt(x, y + 1).after.type == TileType::Empty) {
        CellState& sand = stateAt(x, y + 1);
        sand.after = cellAt(x, y);
        sand.timer = kSinkTicks;
        sand.handled = true;
        cellAt(x, y) = {};
        state = {};
        addEvent(EventType::Sank, x, y + 1, -1, type);
        return;
    }

    // 3. Nothing below: fall one cell.
    if (isFree(x, y + 1)) {
        moveObject(x, y, x, y + 1);
        stateAt(x, y + 1).falling = true;
        return;
    }

    // 4. Something below, and this object was already falling: it hits it.
    if (state.falling) {
        // A prism wall wakes up when something falls onto it, and lets falling things
        // through, transformed, until its time is up. If there's no room below, the
        // object is lost.
        if (below == TileType::PrismWall && m_prism != PrismState::Spent) {
            if (m_prism == PrismState::Dormant) {
                m_prism = PrismState::Active;
                m_prismTicksLeft = m_prismTicks;
            }
            const TileType becomes = throughPrism(type);
            const uint8_t variant = becomes == type ? cellAt(x, y).variant : uint8_t{0};
            cellAt(x, y) = {};
            state = {};
            if (y + 2 < m_height && isFree(x, y + 2)) {
                cellAt(x, y + 2) = {becomes, variant};
                CellState& out = stateAt(x, y + 2);
                out = {};
                out.falling = true;
                out.handled = true;
                out.fromY = -2;
                addEvent(EventType::Transformed, x, y + 2, -1, becomes);
            } else {
                addEvent(EventType::Transformed, x, y + 1, -1, TileType::Empty);
            }
            return;
        }

        if (type == TileType::Bomb) {
            setOff(x, y, m_explodeNow);
            return;
        }

        // It stays falling: once the cell below is clear, it carries on down.
        const int crushed = playerAt(x, y + 1);
        if (crushed >= 0) {
            killPlayer(crushed);
            return;
        }
        if (isEnemy(below) || below == TileType::Dwarf || below == TileType::Bomb) {
            setOff(x, y + 1, m_explodeNow);
            return;
        }

        // A falling boulder smashes a diamond to dust (emeralds are tougher), and
        // carries on falling into where it was.
        if (type == TileType::Boulder && below == TileType::Diamond) {
            cellAt(x, y + 1) = {};
            stateAt(x, y + 1) = {};
            addEvent(EventType::Smashed, x, y + 1);
            return;
        }

        state.falling = false;
        addEvent(EventType::Landed, x, y, -1, type);
        if (type == TileType::Boulder || isNut(type)) {
            noise(x, y);  // gems hardly make any
        }
        if (type == TileType::Boulder && isNut(below)) {
            knockNut(x, y + 1);
            return;
        }
    }

    // 5. Resting on something rounded: roll off it, left first, if there is room to
    //    the side and below that. A rolling object counts as falling.
    if (isRounded(below)) {
        for (int side : {-1, 1}) {
            if (isFree(x + side, y) && isFree(x + side, y + 1)) {
                moveObject(x, y, x + side, y);
                stateAt(x + side, y).falling = true;
                return;
            }
        }
    }
}

// One knock opens a nut. A hard one it only cracks, and the second opens it.
void World::knockNut(int x, int y) {
    Cell& nut = cellAt(x, y);
    nut = nut.type == TileType::Nut ? Cell{TileType::Emerald, 0}
          : nut.variant == 0        ? Cell{TileType::HardNut, 1}
                                    : Cell{TileType::StarOpal, 0};
    addEvent(EventType::Cracked, x, y, -1, nut.type);
}

// Something sinks slowly through quicksand and drops out below once it's through, if
// there's room. Through several cells of quicksand it sinks from one to the next. If
// the way out is blocked, it waits inside.
void World::updateQuicksand(int x, int y) {
    CellState& sand = stateAt(x, y);
    if (sand.timer > 0 && --sand.timer > 0) {
        return;
    }

    const Cell content = sand.after;
    const TileType below = cellAt(x, y + 1).type;
    if (isFree(x, y + 1)) {
        cellAt(x, y + 1) = content;
        CellState& out = stateAt(x, y + 1);
        out = {};
        out.falling = true;
        out.handled = true;
        out.fromY = -1;
        sand.after = {};
    } else if (below == TileType::Quicksand && stateAt(x, y + 1).after.type == TileType::Empty) {
        CellState& next = stateAt(x, y + 1);
        next.after = content;
        next.timer = kSinkTicks;
        next.handled = true;
        sand.after = {};
    } else if (below == TileType::GooPool) {
        sand.after = {};
        addEvent(EventType::Swallowed, x, y + 1, -1, content.type);
    }
}

// A drop of moss slime falls one cell every kDropMoveInterval ticks; its timer counts
// the ticks until its next move. It burns a player or enemy it falls onto, and once
// something stops it, it splashes and becomes glowmoss right there.
void World::updateDrop(int x, int y) {
    CellState& state = stateAt(x, y);
    if (state.timer > 0) {
        state.timer--;
        state.halfway = state.falling;
        return;
    }

    const TileType below = cellAt(x, y + 1).type;
    if (below == TileType::GooPool) {
        cellAt(x, y) = {};
        stateAt(x, y) = {};
        addEvent(EventType::Swallowed, x, y + 1, -1, TileType::Drop);
        return;
    }
    if (isFree(x, y + 1)) {
        moveObject(x, y, x, y + 1);
        stateAt(x, y + 1).falling = true;
        stateAt(x, y + 1).timer = kDropMoveInterval - 1;
        return;
    }

    // From here on it stays put this tick.
    state.falling = false;
    if (below == TileType::Drop) {
        return;  // another drop, still on its way down: follow it once it's gone
    }

    // Burning someone doesn't stop it: next time it falls on into the free cell.
    const int victim = playerAt(x, y + 1);
    if (victim >= 0) {
        killPlayer(victim);
        return;
    }
    if (isEnemy(below) || below == TileType::Dwarf) {
        setOff(x, y + 1, m_explodeNow);
        return;
    }

    cellAt(x, y) = {TileType::Glowmoss, 0};
    stateAt(x, y) = {};
    stateAt(x, y).handled = true;
    addEvent(EventType::Splashed, x, y);
}

// Now and then a crumble wall drops a boulder into the free cell below it.
void World::updateCrumbleWall(int x, int y) {
    if (!isFree(x, y + 1) || random() % static_cast<uint32_t>(m_crumbleOneIn) != 0) {
        return;
    }
    cellAt(x, y + 1) = {TileType::Boulder, 0};
    CellState& boulder = stateAt(x, y + 1);
    boulder = {};
    boulder.falling = true;
    boulder.handled = true;
    boulder.fromY = -1;
    addEvent(EventType::Crumbled, x, y + 1);
}

// Glowmoss grows into empty cave and dirt next to it, in any direction. It creeps
// into a cell for kMossCreepTicks first, and takes it only if the cell is still
// empty cave or dirt then (and the moss it grows from is still there). A player
// standing in its way by then is smothered, so moss can't trap anyone for good. Where there
// are two cells of empty cave below it, it also drips now and then: a drop falls from it and
// becomes moss where it lands. Once it can't grow any more it hardens into emeralds;
// if it gets bigger than the level allows, it turns into boulders. A level can make it
// only drip (moss_grow = drip), or grow only into dirt (moss_grow = dirt), and set how
// slowly it grows (moss_time) and how often it drips, if at all (drip_time). Dripping
// moss (kDrippingMoss) only ever drips.
void World::growMoss() {
    // A flood (moss_time = 0) hardly waits before it takes the next cell, and washes
    // over gems, so a burst Glimmerbug can't plug its way.
    const bool flood = m_mossGrowOneIn == 0;
    const auto canGrowInto = [&](int x, int y) {
        const TileType type = at(x, y).type;
        if (flood && !m_mossDirtOnly && (type == TileType::Emerald || type == TileType::Diamond)) {
            return true;
        }
        return type == TileType::Dirt || (type == TileType::Empty && !m_mossDirtOnly);
    };

    // Moss that has crept far enough takes its cell.
    for (size_t i = 0; i < m_mossCreeping.size();) {
        MossCreep& creep = m_mossCreeping[i];
        if (--creep.ticksLeft > 0) {
            i++;
            continue;
        }
        const GridPos grow = creep.to;
        if (at(creep.from.x, creep.from.y).type == TileType::Glowmoss && canGrowInto(grow.x, grow.y)) {
            const int victim = playerAt(grow.x, grow.y);
            if (victim >= 0) {
                killPlayer(victim);
            }
            addEvent(EventType::MossGrew, grow.x, grow.y, -1, at(grow.x, grow.y).type);
            cellAt(grow.x, grow.y) = {TileType::Glowmoss, 0};
            stateAt(grow.x, grow.y) = {};
        }
        m_mossCreeping.erase(m_mossCreeping.begin() + static_cast<std::ptrdiff_t>(i));
    }
    // Moss that has crept into a cell now taken by something else gives up on it.
    for (size_t i = 0; i < m_mossCreeping.size();) {
        const MossCreep& creep = m_mossCreeping[i];
        if (at(creep.from.x, creep.from.y).type != TileType::Glowmoss || !canGrowInto(creep.to.x, creep.to.y)) {
            m_mossCreeping.erase(m_mossCreeping.begin() + static_cast<std::ptrdiff_t>(i));
        } else {
            i++;
        }
    }
    const auto creepingInto = [&](int x, int y) {
        for (const MossCreep& creep : m_mossCreeping) {
            if (creep.to.x == x && creep.to.y == y) {
                return true;
            }
        }
        return false;
    };

    std::vector<GridPos> moss;
    for (int y = 1; y < m_height - 1; y++) {
        for (int x = 1; x < m_width - 1; x++) {
            if (at(x, y).type == TileType::Glowmoss) {
                moss.push_back({x, y});
            }
        }
    }
    if (moss.empty()) {
        return;
    }

    const uint32_t growOneIn = static_cast<uint32_t>(flood ? kMossFloodOneIn : m_mossGrowOneIn);
    const int creepTicks = flood ? m_floodTicks : kMossCreepTicks;
    const auto dripsOnly = [&](const GridPos& pos) {
        return m_mossDripsOnly || at(pos.x, pos.y).variant == kDrippingMoss;
    };
    for (const GridPos& pos : moss) {
        // Moss that only drips never grows into the cells next to it.
        if (dripsOnly(pos) || random() % growOneIn != 0) {
            // Only where the drop has room to fall: not into a gap it would just
            // fill, nor into a cell the moss is already creeping into.
            if (m_mossDripOneIn > 0 && isFree(pos.x, pos.y + 1) && at(pos.x, pos.y + 2).type == TileType::Empty &&
                !creepingInto(pos.x, pos.y + 1) && random() % static_cast<uint32_t>(m_mossDripOneIn) == 0) {
                // The drop hangs in the cell below for a moment, then falls.
                cellAt(pos.x, pos.y + 1) = {TileType::Drop, 0};
                CellState& drop = stateAt(pos.x, pos.y + 1);
                drop = {};
                drop.handled = true;
                drop.timer = kDropMoveInterval - 1;
                addEvent(EventType::Dripped, pos.x, pos.y + 1);
            }
            continue;
        }
        GridPos options[4];
        int count = 0;
        for (const GridPos& step : kSteps) {
            const int x = pos.x + step.x;
            const int y = pos.y + step.y;
            if (canGrowInto(x, y) && !creepingInto(x, y)) {
                options[count++] = {x, y};
            }
        }
        if (count == 0) {
            continue;
        }
        const GridPos to = options[random() % static_cast<uint32_t>(count)];
        m_mossCreeping.push_back({pos, to, creepTicks, creepTicks});
        addEvent(EventType::MossCreeping, to.x, to.y);
    }

    // All the moss together (or, with moss_harden = each, each patch of it, cells
    // joined side by side, on its own) hardens into emeralds once it's enclosed, or
    // turns into boulders once it has grown too big. Enclosed means it can't spread
    // any more: nothing next to any of it that it can grow into, and where it only
    // drips (or only grows into dirt), no room to drip anywhere either (whoever
    // stands there). A drop it just let go, or one still falling from it, leaves the gap open.
    std::vector<std::vector<GridPos>> patches;
    if (!m_mossEachPatch) {
        patches.push_back(moss);
    } else {
        std::vector<bool> seen(m_cells.size(), false);
        for (const GridPos& start : moss) {
            if (seen[index(start.x, start.y)]) {
                continue;
            }
            std::vector<GridPos> patch = {start};
            seen[index(start.x, start.y)] = true;
            for (size_t k = 0; k < patch.size(); k++) {
                for (const GridPos& step : kSteps) {
                    const int x = patch[k].x + step.x;
                    const int y = patch[k].y + step.y;
                    if (at(x, y).type == TileType::Glowmoss && !seen[index(x, y)]) {
                        seen[index(x, y)] = true;
                        patch.push_back({x, y});
                    }
                }
            }
            patches.push_back(std::move(patch));
        }
    }
    for (const std::vector<GridPos>& patch : patches) {

        bool enclosed = true;
        for (const GridPos& pos : patch) {
            for (const GridPos& step : kSteps) {
                const TileType type = at(pos.x + step.x, pos.y + step.y).type;
                // A flood waits for an enemy, a dwarf or a blast in its way to clear, too.
                const bool passing = type == TileType::Explosion || type == TileType::Dwarf || isEnemy(type);
                if (type == TileType::Drop || (flood && passing) ||
                    (!dripsOnly(pos) && canGrowInto(pos.x + step.x, pos.y + step.y))) {
                    enclosed = false;
                }
            }
            const auto clear = [&](int x, int y) {
                return at(x, y).type == TileType::Empty || at(x, y).type == TileType::Drop;
            };
            if (m_mossDripOneIn > 0 && (dripsOnly(pos) || m_mossDirtOnly) && clear(pos.x, pos.y + 1) &&
                clear(pos.x, pos.y + 2)) {
                enclosed = false;
            }
        }
        const bool tooBig = m_mossMax > 0 && static_cast<int>(patch.size()) > m_mossMax;
        if (!tooBig && !enclosed) {
            continue;
        }
        const TileType becomes = tooBig ? TileType::Boulder : TileType::Emerald;
        addEvent(EventType::MossHardened, patch[0].x, patch[0].y, -1, becomes);
        for (const GridPos& pos : patch) {
            cellAt(pos.x, pos.y) = {becomes, 0};
            stateAt(pos.x, pos.y) = {};
            addEvent(EventType::CellHardened, pos.x, pos.y, -1, becomes);
        }
    }
    // Whatever was creeping out of moss that's gone now gives up.
    for (size_t k = 0; k < m_mossCreeping.size();) {
        const GridPos from = m_mossCreeping[k].from;
        if (at(from.x, from.y).type != TileType::Glowmoss) {
            m_mossCreeping.erase(m_mossCreeping.begin() + static_cast<std::ptrdiff_t>(k));
        } else {
            k++;
        }
    }
}

void World::moveObject(int x, int y, int toX, int toY) {
    cellAt(toX, toY) = cellAt(x, y);
    cellAt(x, y) = {};

    CellState moved = stateAt(x, y);
    moved.handled = true;
    moved.fromX = static_cast<int8_t>(x - toX);
    moved.fromY = static_cast<int8_t>(y - toY);
    stateAt(toX, toY) = moved;
    stateAt(x, y) = {};
}

bool World::isFree(int x, int y) const {
    return at(x, y).type == TileType::Empty && playerAt(x, y) < 0;
}

int World::playerAt(int x, int y) const {
    for (int i = 0; i < m_playerCount; i++) {
        if (m_players[i].alive() && m_players[i].pos == GridPos{x, y}) {
            return i;
        }
    }
    return -1;
}

// --- Enemies -------------------------------------------------------------------

void World::updateEnemy(int x, int y) {
    const TileType enemy = cellAt(x, y).type;
    CellState& state = stateAt(x, y);
    // Something falling onto it hits it before it can get away. The scan runs
    // bottom to top, so the enemy would otherwise always move before whatever
    // falls on its head. One pushed (or rolled) over it this tick only lands next
    // tick: the player who pushed it has a moment to step back from the bang.
    const CellState& above = m_state[index(x, y - 1)];
    if (isHeavy(at(x, y - 1).type) && above.falling && above.fromX == 0) {
        setOff(x, y, m_explodeNow);
        return;
    }
    // Glimmerbugs can't stand glowmoss: touching it, they burst into gems. (Nibblers
    // don't mind it, as in the original.)
    if (enemy == TileType::Glimmerbug) {
        for (const GridPos& step : kSteps) {
            if (at(x + step.x, y + step.y).type == TileType::Glowmoss) {
                setOff(x, y, m_explodeNow);
                return;
            }
        }
    }
    if (pattedBy(x, y)) {
        return;  // it holds still, and enjoys it
    }
    bool wayOut = false;
    for (const GridPos& step : kSteps) {
        wayOut = wayOut || enemyCanEnter(x + step.x, y + step.y, enemy);
    }
    // Just freed, it stays put a moment before it's off: the buddy who dug it out
    // would otherwise be caught before they could step back.
    if (!wayOut) {
        state.trapped = true;
        state.freedWait = 0;
    } else if (state.trapped) {
        state.trapped = false;
        state.freedWait = kFreedWaitTicks;
    }
    if (state.freedWait > 0) {
        state.freedWait--;
        return;
    }
    // Walled in on all sides, it scrabbles at the walls (and is heard doing it).
    // Wall followers work this out themselves, as they turn on the spot then.
    if (enemy == TileType::Termite || enemy == TileType::Nibbler) {
        state.stuck = !wayOut;
    }
    switch (enemy) {
        case TileType::Termite:
            updateTermite(x, y);
            break;
        case TileType::Flutter:
            updateWallFollower(x, y, true);
            break;
        case TileType::Glimmerbug:
            updateWallFollower(x, y, false);
            break;
        case TileType::Nibbler:
            updateNibbler(x, y);
            break;
        default:
            break;
    }
}

// Where an enemy may step: empty cave, or a player (who doesn't survive that).
// Termites chase blindly, even into goo; Nibblers eat gems, but star opals are too hard.
bool World::enemyCanEnter(int x, int y, TileType enemy) const {
    if (playerAt(x, y) >= 0) {
        return true;
    }
    const TileType type = at(x, y).type;
    return type == TileType::Empty || (enemy == TileType::Termite && type == TileType::GooPool) ||
           (enemy == TileType::Nibbler && gemValue(type) > 0 && type != TileType::StarOpal);
}

void World::moveEnemy(int x, int y, int toX, int toY) {
    const TileType enemy = cellAt(x, y).type;

    const int victim = playerAt(toX, toY);
    if (victim >= 0) {
        killPlayer(victim);
    }
    const TileType target = cellAt(toX, toY).type;
    if (target == TileType::GooPool) {
        cellAt(x, y) = {};
        stateAt(x, y) = {};
        addEvent(EventType::Swallowed, toX, toY, -1, enemy);
        return;
    }
    if (gemValue(target) > 0) {
        addEvent(EventType::Eaten, toX, toY, -1, target);
    }
    moveObject(x, y, toX, toY);
}

const World::Light* World::lureOf(int x, int y) const {
    const Light* nearest = nullptr;
    for (const Light& light : m_lights) {
        const int distance = distanceSquared(light.pos, {x, y});
        if (distance <= m_lanternRange * m_lanternRange &&
            (!nearest || distance < distanceSquared(nearest->pos, {x, y}))) {
            nearest = &light;
        }
    }
    return nearest;
}

// Termite: chases the nearest player, or a burning lantern near it. It's slower than the
// players.
void World::updateTermite(int x, int y) {
    // Each steps at its own beat (by its phase), so a crowd doesn't march in step.
    if (!termiteStepsNow(x, y)) {
        return;
    }

    const GridPos self = {x, y};
    bool found = false;
    GridPos target;
    for (int i = 0; i < m_playerCount; i++) {
        if (m_players[i].alive() &&
            (!found || distanceSquared(m_players[i].pos, self) < distanceSquared(target, self))) {
            target = m_players[i].pos;
            found = true;
        }
    }
    if (const Light* light = lureOf(x, y)) {
        target = light->pos;
        found = true;
    }
    if (!found) {
        return;
    }
    const GridPos step = wayTowards(x, y, target);
    if (step.x != 0 || step.y != 0) {
        moveEnemy(x, y, x + step.x, y + step.y);
    }
}

GridPos World::wayTowards(int x, int y, GridPos target) const {
    const TileType enemy = at(x, y).type;
    const int dx = target.x - x;
    const int dy = target.y - y;
    const GridPos horizontal = {sign(dx), 0};
    const GridPos vertical = {0, sign(dy)};
    // In some levels Termites go left or right first, until they're straight above or below
    // it: easy to foresee, so it's easier to drop something on them.
    const bool sideways = (enemy == TileType::Termite && m_termitesSideways) || abs(dx) >= abs(dy);
    const GridPos first = sideways ? horizontal : vertical;
    const GridPos second = sideways ? vertical : horizontal;
    for (const GridPos& step : {first, second}) {
        const int toX = x + step.x;
        const int toY = y + step.y;
        // A hole with a boulder (or gem, nut, bomb) right above it is about to be
        // filled: a Termite waits for that instead of climbing in. That cell is only ever
        // empty in the tick the buddy dug it out, so this decides the race for the
        // hole on every tick, not just when the Termite happens to rest.
        if (enemy == TileType::Termite && playerAt(toX, toY) < 0 && isHeavy(at(toX, toY - 1).type)) {
            continue;
        }
        if ((step.x != 0 || step.y != 0) && enemyCanEnter(toX, toY, enemy)) {
            return step;
        }
    }
    return {};
}

// Flutter keeps a wall on its left, Glimmerbug on its right, one step each tick. A buddy
// right next to it, on any side, it grabs: nobody gets past one. It doesn't chase, though:
// a buddy who runs is out of its reach by the time it moves, so it's back to its wall.
//
// Where its wall ends, it turns round the corner; else it goes straight on; if it can't,
// it turns away from its wall on the spot and tries again next tick, so turning back
// takes two quarter turns. Only a corner (the cell behind it, on its wall side) makes it
// turn towards its wall side: with no wall there it flies straight on until it finds one,
// instead of circling on the spot.
// Shut in on all sides, it scrabbles at the walls and every kSpinTicks turns on the
// spot; its timer counts the ticks until that turn.
void World::updateWallFollower(int x, int y, bool leftHand) {
    const TileType enemy = cellAt(x, y).type;
    CellState& state = stateAt(x, y);
    const Direction facing = state.dir;
    const Direction wallSide = leftHand ? turnLeft(facing) : turnRight(facing);
    const Direction openSide = leftHand ? turnRight(facing) : turnLeft(facing);
    const int8_t towardsWall = static_cast<int8_t>(leftHand ? -1 : 1);  // in quarter turns clockwise

    const auto go = [&](Direction direction) {
        const GridPos step = stepOf(direction);
        state.dir = direction;
        state.timer = 0;
        state.turned = direction == wallSide ? towardsWall
                       : direction == openSide ? static_cast<int8_t>(-towardsWall)
                                               : static_cast<int8_t>(0);
        moveEnemy(x, y, x + step.x, y + step.y);
    };

    for (Direction direction : {facing, wallSide, openSide, turnAround(facing)}) {
        const GridPos step = stepOf(direction);
        if (playerAt(x + step.x, y + step.y) >= 0) {
            go(direction);
            return;
        }
    }

    // A burning lantern near it draws it away from its wall, straight to the light.
    if (const Light* light = lureOf(x, y)) {
        state.timer = 0;
        const GridPos to = wayTowards(x, y, light->pos);
        for (Direction direction : {facing, wallSide, openSide, turnAround(facing)}) {
            if (stepOf(direction) == to) {
                go(direction);
                return;
            }
        }
        return;
    }

    const GridPos side = stepOf(wallSide);
    const GridPos ahead = stepOf(facing);
    // A lantern is no wall to it: else, once out, it would keep the bugs circling it.
    const bool corner = !enemyCanEnter(x + side.x - ahead.x, y + side.y - ahead.y, enemy) &&
                        at(x + side.x - ahead.x, y + side.y - ahead.y).type != TileType::Lantern;
    if (corner && enemyCanEnter(x + side.x, y + side.y, enemy)) {
        go(wallSide);
        return;
    }
    if (enemyCanEnter(x + ahead.x, y + ahead.y, enemy)) {
        go(facing);
        return;
    }

    bool anyWayOut = false;
    for (Direction direction : {wallSide, openSide, turnAround(facing)}) {
        const GridPos step = stepOf(direction);
        anyWayOut = anyWayOut || enemyCanEnter(x + step.x, y + step.y, enemy);
    }
    if (anyWayOut) {
        state.timer = 0;
    } else {
        state.stuck = true;
        if (++state.timer < kSpinTicks) {
            return;
        }
        state.timer = 0;
    }
    state.dir = openSide;
    state.turned = static_cast<int8_t>(-towardsWall);
}

// Nibbler: runs in a straight line until something blocks it. Then it pauses for
// a random time and picks one of the four directions at random (both from the
// level's seeded generator). That may be a blocked one again, the way it came
// included: then it only stops a moment and picks again. So you can't count on
// when it comes back.
void World::updateNibbler(int x, int y) {
    CellState& state = stateAt(x, y);
    if (state.timer > 0) {
        if (--state.timer == 0) {
            state.dir = static_cast<Direction>(random() % 4);
            state.picked = true;
        }
        return;
    }

    const GridPos step = stepOf(state.dir);
    if (enemyCanEnter(x + step.x, y + step.y, TileType::Nibbler)) {
        state.picked = false;
        moveEnemy(x, y, x + step.x, y + step.y);
    } else if (state.picked) {
        state.timer = kNibblerRetryMinTicks +
                      static_cast<int>(random() % static_cast<uint32_t>(kNibblerRetryMaxTicks - kNibblerRetryMinTicks + 1));
    } else {
        state.timer = kNibblerPauseMinTicks +
                      static_cast<int>(random() % static_cast<uint32_t>(kNibblerPauseMaxTicks - kNibblerPauseMinTicks + 1));
    }
}

// --- Dwarfs --------------------------------------------------------------------

World::DwarfInfo& World::dwarfAt(int x, int y) {
    size_t i = 0;
    while (i + 1 < m_dwarfs.size() && !(m_dwarfs[i].pos == GridPos{x, y})) {
        i++;
    }
    return m_dwarfs[i];
}

void World::moveDwarf(DwarfInfo& dwarf, GridPos to, int64_t start, int length) {
    dwarf.glideBefore = dwarf.glide;
    dwarf.glide = {dwarf.pos, to, start, length};
    moveObject(dwarf.pos.x, dwarf.pos.y, to.x, to.y);
    dwarf.pos = to;
}

bool World::goodForABreak(const DwarfInfo& dwarf, GridPos pos) const {
    const auto apart = [&](GridPos other) { return abs(other.x - pos.x) + abs(other.y - pos.y); };
    if (apart(dwarf.chest) < (dwarf.napDue ? kDwarfNapCells : kDwarfRestCells)) {
        return false;
    }
    const int room = dwarf.napDue ? kDwarfNapApart : kDwarfRestApart;
    for (const DwarfInfo& other : m_dwarfs) {
        if (&other != &dwarf &&
            (apart(other.pos) < room || (other.patrol.x > 0 && apart(other.patrol) < room))) {
            return false;
        }
    }
    return true;
}

bool World::alone(const DwarfInfo& dwarf) const {
    for (const DwarfInfo& other : m_dwarfs) {
        if (&other != &dwarf && distanceSquared(other.pos, dwarf.pos) <= kDwarfBeerRange * kDwarfBeerRange) {
            return false;
        }
    }
    return true;
}

void World::takeNap(DwarfInfo& dwarf) {
    dwarf.napDue = false;
    dwarf.looked = 0;
    dwarf.idleSince = m_tickCount;
    dwarf.pastime = kNap;
    dwarf.mood = DwarfMood::Idle;
    dwarf.wait = 2 * (kDwarfNapMinTicks +
                      static_cast<int>(random() % static_cast<uint32_t>(kDwarfNapMaxTicks - kDwarfNapMinTicks + 1)));
}

bool World::onScreenOf(int player, GridPos pos) const {
    const GridPos centre = m_players[player].pos;
    const int left = std::clamp(centre.x - kScreenWidth / 2, 0, std::max(0, m_width - kScreenWidth));
    const int top = std::clamp(centre.y - kScreenHeight / 2, 0, std::max(0, m_height - kScreenHeight));
    return pos.x >= left && pos.x < left + kScreenWidth && pos.y >= top && pos.y < top + kScreenHeight;
}

void World::witness(int player) {
    for (DwarfInfo& dwarf : m_dwarfs) {
        if (onScreenOf(player, dwarf.pos) && !asleep(dwarf)) {
            provoke(dwarf, player);
        }
    }
}

void World::wake(DwarfInfo& dwarf) {
    dwarf.sleeping = false;
    dwarf.wokeAt = m_tickCount;
    dwarf.napDue = false;
    dwarf.mood = DwarfMood::Waiting;
    dwarf.wait = 2 * kDwarfWakeTicks;
    stateAt(dwarf.pos.x, dwarf.pos.y).dir = Direction::Down;
    addEvent(EventType::DwarfWoke, dwarf.pos.x, dwarf.pos.y);
}

void World::noise(int x, int y) {
    for (DwarfInfo& dwarf : m_dwarfs) {
        if (asleep(dwarf) && distanceSquared(dwarf.pos, {x, y}) <= kNoiseRange * kNoiseRange) {
            wake(dwarf);
        }
    }
}

bool World::underCrumbleWall(int x, int y) const {
    int above = y - 1;
    while (at(x, above).type == TileType::Empty) {
        above--;
    }
    return above < y - 1 && at(x, above).type == TileType::CrumbleWall;
}

int World::pushFrom(const DwarfInfo& dwarf, GridPos pos) const {
    for (const int dx : {-1, 1}) {
        const GridPos rock = {pos.x + dx, pos.y};
        const int beyond = rock.x + dx;
        const TileType type = at(rock.x, rock.y).type;
        const CellState& state = m_state[index(rock.x, rock.y)];
        if ((type != TileType::Boulder && type != TileType::Bomb) || state.falling || state.fused ||
            aboutToDrop(rock.x, rock.y) || !isFree(beyond, pos.y) || underCrumbleWall(rock.x, rock.y) ||
            bringsDown(dwarf, &pos, 1, rock)) {
            continue;
        }
        // A bomb only where it stays put.
        const TileType floor = at(beyond, pos.y + 1).type;
        if (type == TileType::Bomb && (isFree(beyond, pos.y + 1) || playerAt(beyond, pos.y + 1) >= 0 ||
                                       isRounded(floor) || isEnemy(floor))) {
            continue;
        }
        // Nobody may be where it drops, or rolls off to, nor a bomb.
        bool safe = true;
        for (int y = pos.y + 1; safe && y < m_height; y++) {
            for (int x = beyond - 1; x <= beyond + 1; x++) {
                const TileType there = x > 0 && x < m_width ? at(x, y).type : TileType::Bedrock;
                safe = safe && playerAt(x, y) < 0 && !isEnemy(there) && there != TileType::Dwarf &&
                       there != TileType::Bomb;
            }
            const TileType below = at(beyond, y).type;
            if (below != TileType::Empty && !isRounded(below)) {
                break;
            }
        }
        if (safe) {
            return dx;
        }
    }
    return 0;
}

// Now he has had enough of the player.
void World::provoke(DwarfInfo& dwarf, int player) {
    dwarf.anger = m_dwarfAngerTicks > 0 ? kDwarfWarnTicks + m_dwarfAngerTicks : -1;
    if (dwarf.furious) {
        return;
    }
    dwarf.furious = true;
    dwarf.looked = 0;
    dwarf.napDue = false;
    dwarf.cross = kDwarfWarnTicks;
    dwarf.thief = player;
    dwarf.blocked = 0;
    dwarf.sulk = 0;
    dwarf.target = {};
    dwarf.patrol = {};
    addEvent(EventType::DwarfFurious, dwarf.pos.x, dwarf.pos.y, player);
}

// He has caught the player. One blow of the pickaxe will do.
void World::strikePlayer(DwarfInfo& dwarf) {
    const GridPos pos = m_players[dwarf.thief].pos;
    for (int i = 0; i < 4; i++) {
        if (kSteps[i] == GridPos{pos.x - dwarf.pos.x, pos.y - dwarf.pos.y}) {
            stateAt(dwarf.pos.x, dwarf.pos.y).dir = static_cast<Direction>(i);
        }
    }
    addEvent(EventType::DwarfStruck, pos.x, pos.y, dwarf.thief);
    killPlayer(dwarf.thief);
    dwarf.mood = DwarfMood::Striking;
    dwarf.wait = 2 * kDwarfStrikeTicks;
}

const World::DwarfInfo* World::pattedBy(int x, int y) const {
    for (const DwarfInfo& dwarf : m_dwarfs) {
        const GridPos step = stepOf(facing(dwarf.pos.x, dwarf.pos.y));
        if (dwarf.mood == DwarfMood::Patting && GridPos{dwarf.pos.x + step.x, dwarf.pos.y + step.y} == GridPos{x, y}) {
            return &dwarf;
        }
    }
    return nullptr;
}

bool World::patMonster(DwarfInfo& dwarf) {
    if (dwarf.patPause > 0 || dwarf.furious) {
        return false;
    }
    const auto [x, y] = dwarf.pos;
    for (const Direction side : {Direction::Left, Direction::Right}) {
        const int nextX = x + stepOf(side).x;
        const TileType type = at(nextX, y).type;
        if (!isEnemy(type) || stateAt(nextX, y).fused || pattedBy(nextX, y)) {
            continue;
        }
        stateAt(x, y).dir = side;
        dwarf.mood = DwarfMood::Patting;
        dwarf.wait = 2 * kDwarfPatTicks;
        dwarf.patPause = kDwarfPatTicks + kDwarfPatPauseTicks;
        dwarf.queued = 0;
        dwarf.looked = 0;
        addEvent(EventType::DwarfPatted, x, y);
        return true;
    }
    return false;
}

// A player took the gem at (x, y): a dwarf who was after it and sees it is cross, and turns
// to them.
void World::gemSnatched(int x, int y, int player) {
    for (DwarfInfo& dwarf : m_dwarfs) {
        if (!(dwarf.target == GridPos{x, y}) || dwarf.furious) {
            continue;
        }
        dwarf.target = {};
        if (distanceSquared(dwarf.pos, {x, y}) > kDwarfCrossRange * kDwarfCrossRange) {
            continue;
        }
        dwarf.cross = kDwarfCrossTicks;
        if (x != dwarf.pos.x) {
            stateAt(dwarf.pos.x, dwarf.pos.y).dir = x < dwarf.pos.x ? Direction::Left : Direction::Right;
        }
        addEvent(EventType::DwarfRobbed, dwarf.pos.x, dwarf.pos.y, player);
    }
}

// Plays the heavy things around him a few ticks ahead, by the rules of updateObject(), with
// everything else standing still.
bool World::bringsDown(const DwarfInfo& dwarf, const GridPos* dug, int count, GridPos to) const {
    // Most steps can't set anything off: nothing lies above or beside the cells they clear.
    const auto heavyAt = [&](int x, int y) {
        return x > 0 && y > 0 && x < m_width && y < m_height && isHeavy(at(x, y).type);
    };
    const auto loose = [&](GridPos pos) {
        return heavyAt(pos.x - 1, pos.y - 1) || heavyAt(pos.x, pos.y - 1) || heavyAt(pos.x + 1, pos.y - 1) ||
               heavyAt(pos.x - 1, pos.y) || heavyAt(pos.x + 1, pos.y);
    };
    bool any = loose(to);
    for (int i = 0; i < count; i++) {
        any |= loose(dug[i]);
    }
    for (int y = to.y - 1; !any && y > 0 && y >= to.y - kDwarfForesightTicks; y--) {
        if (at(to.x, y).type != TileType::Empty) {
            any = isHeavy(at(to.x, y).type);
            break;
        }
    }
    if (!any) {
        return false;
    }

    enum : uint8_t { Free, Solid, Round, Mate, Resting, Falling };
    struct Spot {
        uint8_t kind = Solid;
        bool bomb = false;
        bool handled = false;
    };
    constexpr int kWidth = 9;
    constexpr int kHeight = kDwarfForesightTicks + 4;
    Spot spots[kHeight][kWidth];
    const int left = to.x - kWidth / 2;
    const int top = to.y - (kHeight - 3);
    for (int row = 0; row < kHeight; row++) {
        for (int column = 0; column < kWidth; column++) {
            const int x = left + column;
            const int y = top + row;
            if (x < 0 || y < 0 || x >= m_width || y >= m_height) {
                continue;
            }
            const TileType type = at(x, y).type;
            spots[row][column].bomb = type == TileType::Bomb;
            spots[row][column].kind = type == TileType::Empty ? (playerAt(x, y) >= 0 ? Solid : Free)
                                      : type == TileType::Dwarf ? Mate
                                      : isHeavy(type)           ? (m_state[index(x, y)].falling ? Falling : Resting)
                                      : isRounded(type)         ? Round
                                                                : Solid;
        }
    }
    const auto set = [&](GridPos pos, uint8_t kind) {
        const int row = pos.y - top;
        const int column = pos.x - left;
        if (row >= 0 && row < kHeight && column >= 0 && column < kWidth) {
            spots[row][column] = {kind, false, false};
        }
    };
    set(dwarf.pos, Free);
    for (int i = 0; i < count; i++) {
        set(dug[i], Free);
    }
    set(to, Mate);

    const auto blastAt = [&](int row, int column) {
        for (int y = std::max(0, row - 1); y <= std::min(kHeight - 1, row + 1); y++) {
            for (int x = std::max(0, column - 1); x <= std::min(kWidth - 1, column + 1); x++) {
                if (spots[y][x].kind == Mate) {
                    return true;
                }
            }
        }
        return false;
    };
    for (int tick = 0; tick < kDwarfForesightTicks; tick++) {
        for (auto& row : spots) {
            for (Spot& spot : row) {
                spot.handled = false;
            }
        }
        for (int row = kHeight - 2; row >= 0; row--) {
            for (int column = 0; column < kWidth; column++) {
                Spot& spot = spots[row][column];
                if (spot.kind < Resting || spot.handled) {
                    continue;
                }
                const auto moveTo = [&](Spot& next) {
                    next = {Falling, spot.bomb, true};
                    spot = {Free, false, false};
                };
                Spot& below = spots[row + 1][column];
                if (below.kind == Free) {
                    moveTo(below);
                    continue;
                }
                if (spot.kind == Falling) {
                    if (below.kind == Mate || (spot.bomb && blastAt(row, column)) ||
                        (below.bomb && blastAt(row + 1, column))) {
                        return true;
                    }
                    spot.kind = Resting;
                }
                if (below.kind >= Round) {
                    for (const int side : {column - 1, column + 1}) {
                        if (side >= 0 && side < kWidth && spots[row][side].kind == Free &&
                            spots[row + 1][side].kind == Free) {
                            moveTo(spots[row][side]);
                            break;
                        }
                    }
                }
            }
        }
    }
    return false;
}

void World::measureFlood() {
    if (m_mossGrowOneIn != 0 || (m_dwarfs.empty() && m_chests.empty())) {
        return;
    }
    // Where moss can grow, sooner or later.
    const auto floods = [](TileType type) {
        return type == TileType::Empty || type == TileType::Dirt || type == TileType::Explosion ||
               type == TileType::Dwarf || gemValue(type) > 0 || isEnemy(type);
    };
    m_floodCells.assign(m_cells.size(), kFloodFar);
    std::vector<GridPos> queue;
    for (int y = 1; y < m_height - 1; y++) {
        for (int x = 1; x < m_width - 1; x++) {
            if (at(x, y).type == TileType::Glowmoss) {
                m_floodCells[index(x, y)] = 0;
                queue.push_back({x, y});
            }
        }
    }
    for (size_t i = 0; i < queue.size(); i++) {
        const GridPos pos = queue[i];
        const uint8_t next = static_cast<uint8_t>(floodAt(pos.x, pos.y) + 1);
        for (const GridPos& step : kSteps) {
            const int x = pos.x + step.x;
            const int y = pos.y + step.y;
            if (floods(at(x, y).type) && next < floodAt(x, y)) {
                m_floodCells[index(x, y)] = next;
                queue.push_back({x, y});
            }
        }
    }
    // What's in a chest is lost once the moss is all round it.
    for (ChestInfo& chest : m_chests) {
        bool moss = false;
        bool open = false;
        for (const GridPos& step : kSteps) {
            const TileType type = at(chest.pos.x + step.x, chest.pos.y + step.y).type;
            moss |= type == TileType::Glowmoss;
            open |= floods(type);
        }
        if (moss && !open) {
            chest.value = 0;
            cellAt(chest.pos.x, chest.pos.y).variant = 0;
        }
    }
}

// Whether there's still a dry place beside the chest.
bool World::dryChest(GridPos chest) const {
    for (const GridPos& step : kSteps) {
        const TileType type = at(chest.x + step.x, chest.y + step.y).type;
        const bool wall = type == TileType::Bedrock || type == TileType::BrickWall;
        if (!wall && floodAt(chest.x + step.x, chest.y + step.y) >= kDwarfFloodMargin) {
            return true;
        }
    }
    return false;
}

// Dijkstra's algorithm: digging takes longer than walking, so the way round a lump of
// dirt can be the quicker one. A nut is as good as a gem to him, but takes longer. Of two equally quick ways he takes the one found first, in
// the order of the directions, so nothing about him is random. roundPlayers: only ways
// with no player in them. Unless he's furious he takes no step that brings something down.
bool World::dwarfWay(const DwarfInfo& dwarf, DwarfGoal to, bool roundPlayers, GridPos& step, GridPos& goal) const {
    constexpr int kUnseen = 1 << 30;
    std::vector<int> costs(m_cells.size(), kUnseen);
    std::vector<uint8_t> firstSteps(m_cells.size(), 0);
    std::vector<uint8_t> steps(m_cells.size(), 0);  // the one into each cell
    using Entry = std::tuple<int, int, int, int>;  // cost, the order they were found in, x, y
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> open;
    const bool patrol = to == DwarfGoal::Patrol || to == DwarfGoal::Farthest || to == DwarfGoal::Rest;
    int farthest = 0;
    int driest = floodAt(dwarf.pos.x, dwarf.pos.y);
    int found = 0;
    int visited = 0;
    costs[index(dwarf.pos.x, dwarf.pos.y)] = 0;
    open.push({0, found++, dwarf.pos.x, dwarf.pos.y});
    while (!open.empty()) {
        const auto [cost, order, x, y] = open.top();
        open.pop();
        if (cost > costs[index(x, y)]) {
            continue;
        }
        const bool start = dwarf.pos == GridPos{x, y};
        if (to == DwarfGoal::Farthest) {
            if (cost > farthest && at(x, y).type == TileType::Empty && cost <= kDwarfPatrolCells * kDwarfStepHalfTicks) {
                farthest = cost;
                goal = {x, y};
            }
        }
        if (to == DwarfGoal::Dry && floodAt(x, y) > driest) {
            // As far from the flood as he can get, if nowhere is out of its reach.
            driest = floodAt(x, y);
            goal = {x, y};
            step = kSteps[firstSteps[index(x, y)]];
        }
        const auto nextTo = [&](GridPos pos) { return abs(x - pos.x) + abs(y - pos.y) == 1; };
        const bool there = to == DwarfGoal::Chest   ? nextTo(dwarf.chest)
                           : to == DwarfGoal::Thief ? nextTo(m_players[dwarf.thief].pos)
                           : to == DwarfGoal::Dry   ? floodAt(x, y) >= kFloodFar
                           : to == DwarfGoal::Rest  ? !isEnemy(at(x, y).type) && goodForABreak(dwarf, {x, y})
                           : to == DwarfGoal::Open  ? ++visited > kDwarfPocketCells
                           : to == DwarfGoal::Push  ? !isEnemy(at(x, y).type) && pushFrom(dwarf, {x, y}) != 0
                           : patrol                 ? to == DwarfGoal::Patrol && dwarf.patrol == GridPos{x, y}
                                                    : !start && (gemValue(at(x, y).type) > 0 || isNut(at(x, y).type));
        if (there) {
            goal = {x, y};
            step = start ? GridPos{} : kSteps[firstSteps[index(x, y)]];
            return true;
        }
        for (uint8_t i = 0; i < 4; i++) {
            int toX = x + kSteps[i].x;
            int toY = y + kSteps[i].y;
            // Dwarfs have keys to every door, but furious they can't be bothered with them.
            const bool door = at(toX, toY).type == TileType::Door && !dwarf.furious;
            if (door) {  // onto the cell beyond, if there's room
                toX += kSteps[i].x;
                toY += kSteps[i].y;
                if (toX < 0 || toY < 0 || toX >= m_width || toY >= m_height || !isFree(toX, toY)) {
                    continue;
                }
            }
            const TileType type = at(toX, toY).type;
            const bool gem = ((gemValue(type) > 0 && dwarf.gems < kDwarfSackRoom) || isNut(type)) &&
                             !m_state[index(toX, toY)].falling;
            const bool monster = isEnemy(type) && dwarf.detour == 0;
            if ((type != TileType::Empty && !monster && (patrol || (type != TileType::Dirt && !gem))) ||
                (roundPlayers && playerAt(toX, toY) >= 0)) {
                continue;
            }
            // Not into the flood's reach, or if he's in it, only out of it.
            if (floodAt(toX, toY) < kDwarfFloodMargin && floodAt(toX, toY) <= floodAt(x, y)) {
                continue;
            }
            // Down from under a stone it would come after him.
            if (kSteps[i].y > 0 && isHeavy(at(x, y - 1).type)) {
                continue;
            }
            const int blows = type == TileType::Nut ? 1 : type == TileType::HardNut ? 2 - at(toX, toY).variant : 0;
            const int next = cost + kDwarfStepHalfTicks * (door ? 2 : 1) + (type == TileType::Dirt ? kDwarfDigHalfTicks : 0) +
                             (monster ? kDwarfQueueHalfTicks : 0) +
                             (blows > 0 ? blows * kDwarfNutHalfTicks + kDwarfAdmireHalfTicks : 0);
            if (next < costs[index(toX, toY)]) {
                if (!dwarf.furious) {
                    // Nor does he go under quicksand with a stone in it: it would drop out on him.
                    if (at(toX, toY - 1).type == TileType::Quicksand && isHeavy(quicksandContent(toX, toY - 1).type)) {
                        continue;
                    }
                    // Nor under a crumble wall, however high above him.
                    if (underCrumbleWall(toX, toY)) {
                        continue;
                    }
                    // The last cells on his way will be open by then.
                    GridPos dug[3] = {{x, y}};
                    int count = 1;
                    while (count < 3 && !(dug[count - 1] == dwarf.pos)) {
                        const GridPos last = dug[count - 1];
                        const GridPos into = kSteps[steps[index(last.x, last.y)]];
                        const GridPos before = {last.x - into.x, last.y - into.y};
                        dug[count++] = at(before.x, before.y).type == TileType::Door
                                           ? GridPos{before.x - into.x, before.y - into.y}
                                           : before;
                    }
                    if (bringsDown(dwarf, dug, count, {toX, toY})) {
                        continue;
                    }
                }
                costs[index(toX, toY)] = next;
                steps[index(toX, toY)] = i;
                firstSteps[index(toX, toY)] = start ? i : firstSteps[index(x, y)];
                open.push({next, found++, toX, toY});
            }
        }
    }
    return farthest > 0 || (to == DwarfGoal::Dry && driest > floodAt(dwarf.pos.x, dwarf.pos.y));
}

void World::updateDwarf(int x, int y) {
    DwarfInfo& dwarf = dwarfAt(x, y);
    // As with the enemies: what falls on his head hits him before he can get away.
    const CellState& above = m_state[index(x, y - 1)];
    if (isHeavy(at(x, y - 1).type) && above.falling && above.fromX == 0) {
        return;
    }
    if (dwarf.sleeping && floodAt(x, y) <= kDwarfFleeCells) {
        wake(dwarf);
    }
    if (dwarf.sleeping) {
        return;
    }
    dwarf.sulk = std::max(0, dwarf.sulk - 1);
    dwarf.detour = std::max(0, dwarf.detour - 1);
    dwarf.patPause = std::max(0, dwarf.patPause - 1);
    if (dwarf.furious && dwarf.anger > 0 && --dwarf.anger == 0) {
        dwarf.furious = false;  // that will do, he's out of breath
        dwarf.cross = 0;
        addEvent(EventType::DwarfGrumbled, x, y);
    }
    if (dwarf.cross > 0) {
        if (--dwarf.cross == 0 && dwarf.furious) {
            addEvent(EventType::DwarfSetOff, x, y, dwarf.thief);
        }
        dwarf.mood = DwarfMood::Angry;
        dwarf.wait = 0;
        return;
    }
    if (dwarf.mood == DwarfMood::Patting) {
        const GridPos step = stepOf(stateAt(x, y).dir);
        if (!isEnemy(at(x + step.x, y + step.y).type)) {
            dwarf.mood = DwarfMood::Waiting;  // something got it
            dwarf.wait = 0;
        }
    } else if (dwarf.mood == DwarfMood::Idle && !asleep(dwarf) && patMonster(dwarf)) {
        return;  // that's even better than his beer
    }
    // The flood's coming: he drops everything and runs. If it has him cornered, he bursts.
    const bool flee = floodAt(x, y) <= kDwarfFleeCells && !dwarf.furious;
    if (flee && (dwarf.mood == DwarfMood::Idle || dwarf.mood == DwarfMood::Patting || dwarf.mood == DwarfMood::Waiting)) {
        dwarf.mood = DwarfMood::Waiting;
        dwarf.wait = std::min(dwarf.wait, 0);
    }
    // It's in half ticks: when it ran out half way through the last tick he's half a tick
    // late (-1), which he makes up for with the next thing he does.
    dwarf.wait = std::max(-1, dwarf.wait - 2);
    if (dwarf.wait > 0) {
        return;
    }
    const int late = dwarf.wait;
    if (dwarf.mood != DwarfMood::Digging && patMonster(dwarf)) {
        return;
    }

    const auto go = [&](GridPos step) {
        GridPos to = {x + step.x, y + step.y};
        const Cell door = at(to.x, to.y);
        const bool throughDoor = door.type == TileType::Door;
        if (throughDoor) {  // onto the cell beyond, like the players
            addEvent(EventType::WentThroughDoor, to.x, to.y, -1, door.type, door.variant);
            to = {to.x + step.x, to.y + step.y};
        }
        const TileType target = at(to.x, to.y).type;
        if (isEnemy(target)) {  // after you
            dwarf.mood = DwarfMood::Waiting;
            dwarf.wait = 2;
            if (++dwarf.queued >= kDwarfQueueTicks) {
                dwarf.queued = 0;
                dwarf.detour = kDwarfDetourTicks;
            }
            return;
        }
        dwarf.queued = 0;
        if (gemValue(target) > 0) {
            dwarf.sack[dwarf.gems++] = target;
            addEvent(EventType::DwarfTook, to.x, to.y, -1, target);
        }
        const int length = (dwarf.furious ? kDwarfFuryStepHalfTicks : kDwarfStepHalfTicks) * (throughDoor ? 2 : 1);
        moveDwarf(dwarf, to, 2 * static_cast<int64_t>(m_tickCount) + 1 + late, length);
        dwarf.mood = DwarfMood::Walking;
        dwarf.looked = 0;
        dwarf.wait = length + late;
    };
    const auto face = [&](GridPos step) {
        for (int i = 0; i < 4; i++) {
            if (kSteps[i] == step) {
                stateAt(x, y).dir = static_cast<Direction>(i);
            }
        }
    };
    // At the dirt or the nut in his way.
    const auto dig = [&](TileType type) {
        dwarf.mood = DwarfMood::Digging;
        dwarf.looked = 0;
        dwarf.wait = (isNut(type) ? kDwarfNutHalfTicks : kDwarfDigHalfTicks) + late;
    };

    // The dirt he has been digging at gives way, and he steps in.
    const GridPos ahead = stepOf(stateAt(x, y).dir);
    if (dwarf.mood == DwarfMood::Digging && at(x + ahead.x, y + ahead.y).type == TileType::Dirt &&
        (dwarf.furious || !bringsDown(dwarf, &dwarf.pos, 1, {x + ahead.x, y + ahead.y}))) {
        cellAt(x + ahead.x, y + ahead.y) = {};
        addEvent(EventType::DwarfDug, x + ahead.x, y + ahead.y, -1, TileType::Dirt,
                 static_cast<uint8_t>(stateAt(x, y).dir));
        go(ahead);
        return;
    }
    // Or his blow lands on the nut. Once it's open, the gem is his, he thinks.
    if (dwarf.mood == DwarfMood::Digging && isNut(at(x + ahead.x, y + ahead.y).type) &&
        !stateAt(x + ahead.x, y + ahead.y).falling) {
        knockNut(x + ahead.x, y + ahead.y);
        if (const TileType left = at(x + ahead.x, y + ahead.y).type; isNut(left)) {
            dig(left);
        } else {
            dwarf.target = {x + ahead.x, y + ahead.y};
            dwarf.mood = DwarfMood::Waiting;
            dwarf.wait = kDwarfAdmireHalfTicks + late;
        }
        return;
    }

    GridPos goal;
    GridPos step;
    if (floodAt(x, y) <= (dwarf.furious ? 1 : kDwarfFleeCells)) {
        dwarf.target = {};
        dwarf.patrol = {};
        dwarf.napDue = false;
        if (dwarfWay(dwarf, DwarfGoal::Dry, true, step, goal) && !(step == GridPos{})) {
            face(step);
            const GridPos to = {x + step.x, y + step.y};
            if (const TileType type = at(to.x, to.y).type; type == TileType::Dirt || isNut(type)) {
                dig(type);
            } else if (playerAt(to.x, to.y) < 0) {
                go(step);
            }
            return;
        }
        if (floodAt(x, y) <= 1) {
            setOff(x, y, m_explodeNow);
            return;
        }
    }
    if (dwarf.furious && !m_players[dwarf.thief].alive()) {
        dwarf.furious = false;  // nobody left to be angry with
    }
    if (dwarf.furious) {
        const GridPos thief = m_players[dwarf.thief].pos;
        if (abs(thief.x - x) + abs(thief.y - y) == 1) {
            strikePlayer(dwarf);
            return;
        }
        if (dwarfWay(dwarf, DwarfGoal::Thief, true, step, goal)) {
            face(step);
            if (const TileType type = at(x + step.x, y + step.y).type; type == TileType::Dirt || isNut(type)) {
                dig(type);
            } else {
                go(step);
            }
            return;
        }
        // He can't get at them: then he works on, until there's a way.
    }

    // Round the players if there's a way, else straight at them.
    const auto findWay = [&](DwarfGoal to) {
        return dwarfWay(dwarf, to, true, step, goal) || (dwarf.sulk == 0 && dwarfWay(dwarf, to, false, step, goal));
    };
    if (!m_floodCells.empty() && dwarf.chest.x > 0 && !dryChest(dwarf.chest)) {
        // His chest is as good as gone: on to the nearest one that isn't.
        dwarf.chest = {};
        for (const ChestInfo& chest : m_chests) {
            if (dryChest(chest.pos) && (dwarf.chest.x == 0 || distanceSquared(chest.pos, dwarf.pos) <
                                                                  distanceSquared(dwarf.chest, dwarf.pos))) {
                dwarf.chest = chest.pos;
            }
        }
    }
    const bool hasChest = dwarf.chest.x > 0;
    const bool toGem = !dwarf.napDue && dwarf.gems < kDwarfSackGems && findWay(DwarfGoal::Gem);
    dwarf.target = toGem ? goal : GridPos{};
    const bool patrolling = !toGem && dwarf.patrol.x > 0 && dwarfWay(dwarf, DwarfGoal::Patrol, true, step, goal) &&
                            !(step == GridPos{});
    if (!patrolling) {
        dwarf.patrol = {};
    }
    // Nothing to do: off to a place where he isn't in the way, or home if there's none.
    const bool done = !toGem && !patrolling && !dwarf.furious && dwarf.gems == 0 && dwarf.looked == 0 &&
                      dwarf.mood != DwarfMood::Idle;
    const bool goodPlace = done && hasChest && dwarfWay(dwarf, DwarfGoal::Rest, true, step, goal);
    const bool toRest = goodPlace && !(step == GridPos{});
    if (toRest) {
        dwarf.patrol = goal;
    }
    if (!toGem && !patrolling && !toRest) {
        const bool toChest = hasChest && (dwarf.gems > 0 || (done && !goodPlace)) && findWay(DwarfGoal::Chest);
        const bool home = toChest && step == GridPos{};
        if (home && dwarf.gems > 0) {
            for (ChestInfo& chest : m_chests) {
                if (chest.pos == dwarf.chest) {
                    for (int i = 0; i < dwarf.gems; i++) {
                        chest.value += gemValue(dwarf.sack[i]);
                    }
                }
            }
            cellAt(dwarf.chest.x, dwarf.chest.y).variant = 1;
            addEvent(EventType::ChestFilled, dwarf.chest.x, dwarf.chest.y);
            dwarf.gems = 0;
            dwarf.napDue = !dwarf.furious;
            dwarf.mood = DwarfMood::Waiting;
            dwarf.wait = kDwarfStepHalfTicks + late;
            return;
        }
        if ((!toChest || home) && dwarf.furious) {
            dwarf.mood = DwarfMood::Angry;  // no beer now
            dwarf.wait = 2 * kDwarfIdleTicks;
            return;
        }
        // Shut in by rocks: he stamps his foot, then pushes one away and follows it, like a buddy.
        if (!toChest && !dwarfWay(dwarf, DwarfGoal::Open, false, step, goal) &&
            dwarfWay(dwarf, DwarfGoal::Push, true, step, goal)) {
            if (m_tickCount - dwarf.stuckAt > static_cast<uint64_t>(kDwarfStuckTicks)) {
                dwarf.stuck = 0;
            }
            if (dwarf.stuck == 0) {
                addEvent(EventType::DwarfGrumbled, x, y);
            }
            dwarf.stuckAt = m_tickCount;
            const int push = step == GridPos{} ? pushFrom(dwarf, dwarf.pos) : 0;
            if (push != 0) {
                face({push, 0});
            }
            if (dwarf.stuck < kDwarfStuckTicks) {
                dwarf.stuck++;
                dwarf.looked = 0;
                dwarf.mood = DwarfMood::Angry;
                return;
            }
            if (push != 0) {
                moveObject(x + push, y, x + 2 * push, y);
                addEvent(EventType::Pushed, x + 2 * push, y, -1, at(x + 2 * push, y).type);
                go({push, 0});
                return;
            }
        } else if (!toChest || home) {
            // A walk. Every other time he sees to the chest.
            const auto walk = [&] {
                if ((++dwarf.walks % 2 != 0 && hasChest && dwarfWay(dwarf, DwarfGoal::Chest, true, step, goal) &&
                     !(step == GridPos{})) ||
                    dwarfWay(dwarf, DwarfGoal::Farthest, true, step, goal)) {
                    dwarf.looked = 0;
                    dwarf.patrol = goal;
                    dwarf.mood = DwarfMood::Waiting;
                    dwarf.wait = 2;
                    return true;
                }
                return false;
            };
            if (dwarf.mood == DwarfMood::Idle && walk()) {
                return;
            }
            if (dwarf.looked == 0) {
                dwarf.wantsBeer = m_tickCount >= dwarf.nextBeer && alone(dwarf) && random() % kDwarfBeerOneIn == 0;
                if (dwarf.napDue && !dwarf.wantsBeer) {
                    takeNap(dwarf);
                    return;
                }
            }
            if (dwarf.looked < kDwarfLookTicks || dwarf.sulk > 0) {
                // He looks one way, then the other, or waits until his way is clear.
                stateAt(x, y).dir = dwarf.looked < kDwarfLookTicks / 2 ? Direction::Left : Direction::Right;
                dwarf.looked += kDwarfIdleTicks;
                dwarf.mood = DwarfMood::Waiting;
                dwarf.wait = 2 * kDwarfIdleTicks;
                return;
            }
            if (dwarf.wantsBeer && alone(dwarf)) {
                dwarf.napDue = false;
                dwarf.looked = 0;
                dwarf.idleSince = m_tickCount;
                dwarf.nextBeer = m_tickCount + kDwarfBeerPauseTicks;
                dwarf.pastime = kBeer;
                dwarf.mood = DwarfMood::Idle;
                dwarf.wait = 2 * kDwarfBeerTicks;
                return;
            }
            if (dwarf.napDue || random() % kDwarfNapOneIn == 0 || !walk()) {
                takeNap(dwarf);
            }
            return;
        }
    }

    const GridPos to = {x + step.x, y + step.y};
    face(step);
    if (playerAt(to.x, to.y) >= 0) {
        dwarf.mood = DwarfMood::Angry;
        if (dwarf.blocked == 0) {
            addEvent(EventType::DwarfGrumbled, x, y);
        }
        if (++dwarf.blocked >= kDwarfAngryTicks) {
            dwarf.blocked = 0;
            dwarf.sulk = kDwarfSulkTicks;
        }
        return;
    }
    dwarf.blocked = 0;
    if (const TileType type = at(to.x, to.y).type; type == TileType::Dirt || isNut(type)) {
        dig(type);
        return;
    }
    go(step);
}

// --- Explosions ----------------------------------------------------------------

void World::setOff(int x, int y, std::vector<GridPos>& queue) {
    CellState& state = stateAt(x, y);
    if (state.fused) {
        return;
    }
    state.fused = true;
    queue.push_back({x, y});
}

// A 3x3 explosion centred on (x, y). It destroys everything but bedrock and lifts,
// kills players in it, and sets off bombs, dynamite, enemies and dwarfs it catches (they
// explode next tick). What's left when the cloud clears depends on what exploded:
// a Glimmerbug leaves gems, a dwarf the ones he carried, a Nibbler the level's surprise, everything else nothing.
void World::explode(int centreX, int centreY) {
    const TileType source = cellAt(centreX, centreY).type;

    Cell leaves[kSurpriseSize][kSurpriseSize] = {};
    if (source == TileType::Glimmerbug) {
        for (auto& row : leaves) {
            for (Cell& cell : row) {
                cell = {TileType::Emerald, 0};
            }
        }
        leaves[1][1] = {TileType::Diamond, 0};
    } else if (source == TileType::Nibbler) {
        for (int y = 0; y < kSurpriseSize; y++) {
            for (int x = 0; x < kSurpriseSize; x++) {
                leaves[y][x] = m_surprise[y][x];
            }
        }
    }

    if (source == TileType::Dwarf) {
        // In the middle first, then wherever around him there's no rock. What the beetle he
        // was patting has just left stays there, so his own go beside it as long as there's room.
        const DwarfInfo& dwarf = dwarfAt(centreX, centreY);
        int left = dwarf.gems;
        for (int dy = -1; dy <= 1; dy++) {
            for (int dx = -1; dx <= 1; dx++) {
                if (cellAt(centreX + dx, centreY + dy).type == TileType::Explosion) {
                    leaves[dy + 1][dx + 1] = stateAt(centreX + dx, centreY + dy).after;
                }
            }
        }
        for (const bool onTop : {false, true}) {
            for (const GridPos& at : {GridPos{0, 0}, GridPos{-1, 0}, GridPos{1, 0}, GridPos{0, -1}, GridPos{0, 1},
                                      GridPos{-1, -1}, GridPos{1, -1}, GridPos{-1, 1}, GridPos{1, 1}}) {
                const bool centre = at == GridPos{0, 0};
                Cell& leaf = leaves[at.y + 1][at.x + 1];
                const bool cloud = cellAt(centreX + at.x, centreY + at.y).type == TileType::Explosion;
                const Cell there = cloud ? stateAt(centreX + at.x, centreY + at.y).after : Cell{};
                if (left > 0 && (onTop ? there.type == TileType::Emerald : there.type == TileType::Empty) &&
                    (centre || !withstandsBlast(cellAt(centreX + at.x, centreY + at.y).type))) {
                    leaf = {dwarf.sack[--left], 0};
                }
            }
        }
        addEvent(EventType::DwarfDied, centreX, centreY);
        m_dwarfs.erase(m_dwarfs.begin() + (&dwarf - m_dwarfs.data()));
    }

    addEvent(EventType::Exploded, centreX, centreY, -1, source);
    noise(centreX, centreY);

    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            const int x = centreX + dx;
            const int y = centreY + dy;

            const int player = playerAt(x, y);
            if (player >= 0) {
                killPlayer(player);
            }

            Cell& cell = cellAt(x, y);
            // Doors stand like bedrock: blown away, they would let boulders, gems and
            // bugs through, and only buddies go through doors.
            if (cell.type == TileType::Bedrock || cell.type == TileType::Lift || cell.type == TileType::Door) {
                continue;
            }

            // Star opals are too hard for it, and nothing in a chest gets lost. It
            // knocks on hard nuts like a boulder.
            if (cell.type == TileType::StarOpal || cell.type == TileType::Chest) {
                continue;
            }
            if (cell.type == TileType::HardNut) {
                knockNut(x, y);
                continue;
            }

            CellState& state = stateAt(x, y);
            const bool centre = dx == 0 && dy == 0;
            if (!centre) {
                if (state.fused) {
                    continue;  // goes off by itself, this tick or the next
                }
                if (explodesWhenCaught(cell.type)) {
                    setOff(x, y, m_explodeNext);
                    continue;
                }
            }

            cell = {TileType::Explosion, 0};
            state = {};
            state.handled = true;
            state.timer = kExplosionTicks;
            state.after = leaves[dy + 1][dx + 1];
        }
    }
}

// --- Timers --------------------------------------------------------------------

// Explosion clouds from earlier ticks count down; when they clear, they leave what the
// explosion left behind (usually empty cave). Lit dynamite burns down and then goes
// off in the next tick's explosion phase. Prism walls wear out, and the level clock
// runs.
void World::updateTimers() {
    for (int y = 1; y < m_height - 1; y++) {
        for (int x = 1; x < m_width - 1; x++) {
            Cell& cell = cellAt(x, y);
            CellState& state = stateAt(x, y);
            if (cell.type == TileType::Explosion && !state.handled) {
                if (--state.timer == 0) {
                    cell = state.after;
                    state = {};
                }
            } else if (cell.type == TileType::Dynamite && state.lit && !state.fused) {
                if (--state.timer == 0) {
                    setOff(x, y, m_explodeNext);
                }
            }
        }
    }

    for (size_t i = 0; i < m_lights.size();) {
        Light& light = m_lights[i];
        Cell& cell = cellAt(light.pos.x, light.pos.y);
        const bool there = cell.type == TileType::Lantern;  // not blown up
        if (there && --light.ticksLeft > 0) {
            i++;
            continue;
        }
        if (there) {
            cell.variant = 0;
            addEvent(EventType::LanternOut, light.pos.x, light.pos.y);
        }
        m_lights.erase(m_lights.begin() + static_cast<std::ptrdiff_t>(i));
    }

    if (m_prism == PrismState::Active && --m_prismTicksLeft == 0) {
        m_prism = PrismState::Spent;
    }

    if (m_ticksLeft > 0 && result() == LevelResult::Playing && --m_ticksLeft == 0) {
        m_timeUp = true;
        addEvent(EventType::TimeUp, 0, 0);
    }
}

void World::addEvent(EventType type, int x, int y, int player, TileType tile, uint8_t variant) {
    m_events.push_back({type, x, y, player, tile, variant});
}
