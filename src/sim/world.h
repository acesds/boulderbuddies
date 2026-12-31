/*
 * world.h - The running state of a level: the grid as it changes, plus the players.
 *
 * A World starts from a Level and then only changes through step(), one tick at a
 * time, from the players' inputs. Same level + same inputs = same result: the only
 * randomness comes from a generator seeded by the level.
 *
 * One tick, in the order the design doc fixes (section 5, "Update order"):
 *   1. Player 1 acts, then Player 2: place dynamite, then walk (or reach), dig,
 *      collect, push, open doors, enter the lift.
 *   2. Objects, enemies and active terrain update once each, scanning bottom to top,
 *      left to right: fall, roll, crush, sink through quicksand, pass through prism
 *      walls, crumble, move enemies, drops fall or splash. Then glowmoss grows
 *      (smothering a player it grows into) and drips.
 *   3. Explosions set off this tick go off. Bombs (and enemies) they catch are fused
 *      and go off in the next tick, so chain reactions spread step by step.
 *   4. Timers: explosion clouds clear, fuses burn, prism walls wind down, the level
 *      clock runs.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <cstdint>
#include <vector>
#include "level.h"
#include "playerinput.h"
#include "simconstants.h"

enum class PlayerStatus : uint8_t {
    Out,     // not playing: Player 2 in a 1P game
    Alive,   // on the grid
    Dead,    // struck: out of the level (in 2P the buddy plays on)
    Exited,  // left through the lift: safe
};

struct PlayerState {
    PlayerStatus status = PlayerStatus::Out;
    GridPos pos;              // once dead: where it happened; once exited: the lift
    GridPos prevPos;          // where the player was before the last tick, for smooth drawing
    GridPos bump;             // direction of a move the leash (or an enemy moving off) blocked this tick
    GridPos blockedBy;        // direction of a dwarf in the way this tick, else (0, 0)
    GridPos touching;         // walked into an enemy this tick: which way (settled once the enemies moved)
    GridPos lunge;            // died walking into an enemy: which way, else (0, 0)
    GridPos reach;            // direction of a reach (action + direction) this tick, else (0, 0)
    GridPos strain;           // direction of a push that didn't budge the object this tick, else (0, 0)
    bool action = false;      // action button held this tick
    bool actionUsed = false;  // the current press was used for a reach
    // Going through a door takes two ticks, like walking two cells: the tick the
    // player steps in, they're already on the far side (2), and the next they
    // finish getting there (1), ignoring their input. doorDir is the way they went.
    int doorTicks = 0;
    GridPos doorDir;

    bool alive() const {
        return status == PlayerStatus::Alive;
    }
};

enum class LevelResult : uint8_t {
    Playing,
    Complete,  // every player went through the lift
    Failed,    // a player died, or the time ran out
};

// Something that happened during a tick, for the presentation layer (sounds,
// animations) and for tests. The simulation itself never reads these.
enum class EventType : uint8_t {
    Dug,        // a player dug the dirt at (x, y)
    Collected,  // a player collected the gem, key or dynamite at (x, y); tile says which
    Pushed,     // a player pushed the object now at (x, y) (or a dwarf did: player -1)
    Landed,     // a falling object came to rest at (x, y)
    Cracked,    // a boulder, blast or dwarf cracked the nut at (x, y) open; tile is what's there now (HardNut: only cracked)
    Smashed,    // a falling boulder smashed the diamond at (x, y)
    Exploded,   // an explosion centred on (x, y)
    DynamitePlaced,
    LeashBlocked,  // a player's move was blocked by the leash
    WentThroughDoor,  // a player or a dwarf stepped through the door at (x, y), two cells in one tick
    GhostRevealed,
    LiftOpened,
    Crumbled,      // a crumble wall dropped a boulder at (x, y)
    Sank,          // an object sank into the quicksand at (x, y)
    Swallowed,     // the goo at (x, y) swallowed something; tile says what
    Transformed,   // an object came out of a prism wall at (x, y); tile is what it became
    Eaten,         // a Nibbler ate the gem at (x, y)
    MossHardened,  // the glowmoss turned to emeralds (enclosed) or boulders (too big)
    CellHardened,  // ...and this is one of its cells, at (x, y); tile is what it became
    Dripped,       // the glowmoss let a drop out into the empty cave at (x, y)
    Splashed,      // a drop landed at (x, y) and became glowmoss
    MossCreeping,  // the glowmoss started creeping into (x, y), to take it (see mossCreeping())
    MossGrew,      // ...and has now taken it; tile is what was there (empty cave or dirt)
    PlayerDied,
    PlayerExited,
    LanternLit,  // a player lit the lantern at (x, y)
    LanternOut,  // it went out
    DwarfDug,       // a dwarf dug the dirt at (x, y); variant as for Dug
    DwarfTook,      // a dwarf put the gem at (x, y) into his sack
    DwarfDied,      // the dwarf at (x, y)
    DwarfStruck,    // a furious dwarf struck down the player at (x, y)
    DwarfFurious,   // the dwarf at (x, y) has had enough of the player, and shakes his fists
    DwarfSetOff,    // and now he sets off after them
    DwarfGrumbled,  // a player walked into the dwarf at (x, y) or stands in his way
    DwarfRobbed,    // a player snatched the gem the dwarf at (x, y) was after
    DwarfWoke,      // a noise woke the dwarf at (x, y)
    DwarfPatted,    // the dwarf at (x, y) starts patting the monster he's facing
    ChestFilled,    // a dwarf emptied his sack into the chest at (x, y)
    ChestEmptied,   // a player took what was in it
    TimeUp,
};

struct Event {
    EventType type;
    int x = 0;
    int y = 0;
    int player = -1;  // which player, for the events a player causes
    TileType tile = TileType::Empty;
    uint8_t variant = 0;  // the tile's variant, where it matters (WentThroughDoor: its colour;
                          // Dug: the Direction it was dug in)
};

// How long an explosion cloud stays before it clears, in ticks.
constexpr int kExplosionTicks = 3;

enum class Direction : uint8_t { Up, Right, Down, Left };

class World {
 public:
    // Starts the level with 1 or 2 players.
    void start(const Level& level, int playerCount);

    // Advances one tick. inputs[i] drives player i.
    void step(const PlayerInput (&inputs)[kMaxPlayers]);

    int width() const {
        return m_width;
    }

    int height() const {
        return m_height;
    }

    const Cell& at(int x, int y) const {
        return m_cells[index(x, y)];
    }

    // Where the object now at (x, y) was before this tick, relative to (x, y): (0, -1)
    // for one that just fell in from above, (0, 0) if it didn't move.
    GridPos movedFrom(int x, int y) const {
        const CellState& state = m_state[index(x, y)];
        return {state.fromX, state.fromY};
    }

    bool isFalling(int x, int y) const {
        return m_state[index(x, y)].falling;
    }

    // A moss drop that moved into (x, y) last tick and is still on its way in: drops
    // take kDropMoveInterval ticks per cell, so they're drawn gliding over all of them.
    bool isHalfwayIn(int x, int y) const {
        return m_state[index(x, y)].halfway;
    }

    // Placed dynamite with its fuse burning.
    bool isLit(int x, int y) const {
        return m_state[index(x, y)].lit;
    }

    // Ticks left on whatever runs at (x, y): an explosion cloud (kExplosionTicks down
    // to 1), a fuse, an object sinking into quicksand, a moss drop's wait until its
    // next move.
    int timerAt(int x, int y) const {
        return m_state[index(x, y)].timer;
    }

    // What is sinking into the quicksand at (x, y); Empty if nothing.
    Cell quicksandContent(int x, int y) const {
        return at(x, y).type == TileType::Quicksand ? m_state[index(x, y)].after : Cell{};
    }

    Direction facing(int x, int y) const {
        return m_state[index(x, y)].dir;
    }

    // How a wall follower turned this tick (on the spot, or into the cell it moved
    // to), in quarter turns: 1 clockwise, -1 anticlockwise, 0 if it didn't.
    int turnedBy(int x, int y) const {
        return m_state[index(x, y)].turned;
    }

    // Each enemy's own number (0..255), fixed at the start and carried along as it
    // moves: so enemies of a kind don't all wiggle in step. The rules use it only for
    // a Termite's beat (see termiteStepsNow()).
    int animPhase(int x, int y) const {
        return m_state[index(x, y)].phase;
    }

    // Whether the Termite at (x, y) takes a step this tick: each one every
    // kTermiteMoveInterval ticks, at its own beat.
    bool termiteStepsNow(int x, int y) const {
        return (m_tickCount + m_state[index(x, y)].phase) % kTermiteMoveInterval == 0;
    }

    // Whether the enemy at (x, y) is shut in on all sides this tick.
    bool isShutIn(int x, int y) const {
        return m_state[index(x, y)].stuck;
    }

    int playerCount() const {
        return m_playerCount;
    }

    const PlayerState& player(int index) const {
        return m_players[index];
    }

    LevelResult result() const;

    // Ticks left on the level clock; 0 when the level has no time limit.
    int ticksLeft() const {
        return m_ticksLeft;
    }

    // Whether the level has dwarfs with a chest (also once they're all dead).
    bool hasDwarfChest() const {
        return m_hasDwarfChest;
    }

    // What's in the dwarfs' chests, all together.
    int chestValue() const {
        int value = 0;
        for (const ChestInfo& chest : m_chests) {
            value += chest.value;
        }
        return value;
    }

    int gems() const {
        return m_gems;
    }

    int quota() const {
        return m_quota;
    }

    bool liftOpen() const {
        return m_gems >= m_quota;
    }

    // Prism walls wake up together when the first object falls onto one, stay active
    // for the level's prism time, and are then spent for good.
    bool prismActive() const {
        return m_prismTicksLeft > 0;
    }

    bool hasKey(KeyColor color) const {
        return (m_keys & (1u << static_cast<unsigned>(color))) != 0;
    }

    int dynamite() const {
        return m_dynamite;
    }

    // Glowmoss about to grow into a cell: it creeps in from the moss next to it for
    // kMossCreepTicks first (kMossFloodCreepTicks in a flood), so a buddy in the
    // way has a moment to get out.
    struct MossCreep {
        GridPos from;   // the moss it grows out of
        GridPos to;     // the cell it takes
        int ticksLeft;  // ticks down to 1; it grows when this runs out
        int ticks;      // how many it takes in all
    };

    const std::vector<MossCreep>& mossCreeping() const {
        return m_mossCreeping;
    }

    // The lanterns burning now.
    struct Light {
        GridPos pos;
        int ticksLeft;
    };

    const std::vector<Light>& lights() const {
        return m_lights;
    }

    // What a dwarf is up to. He goes for the gem he can get to soonest, through open cave
    // and dirt, and takes them home to the nearest chest. Monsters and he only get in each other's
    // way, and one beside him he may pat on the head. He's calm until he sees a player rob
    // the chest: then he's furious for a while, and out to strike them down. While there's
    // no way to them he works on.
    // Stones, blasts and slime set him off like a monster, and the gems he carried fly out.
    enum class DwarfMood : uint8_t { Walking, Digging, Waiting, Striking, Angry, Idle, Patting };
    // A dwarf's step, for drawing him: from where to where, from when on and for how
    // long (in half ticks, since the start).
    struct DwarfGlide {
        GridPos from;
        GridPos to;
        int64_t start = 0;
        int length = 1;
    };
    struct DwarfInfo {
        GridPos pos;
        GridPos chest;  // (0, 0) if the level has none
        DwarfMood mood = DwarfMood::Walking;
        DwarfGlide glide;        // the step he took last
        DwarfGlide glideBefore;  // and the one before
        bool king = false;   // he wears a crown; that's all
        int gems = 0;        // in his sack
        TileType sack[kDwarfSackRoom] = {};  // what they are
        int wait = 0;     // half ticks until he does the next thing
        int blocked = 0;  // ticks a player has been in his only way
        GridPos target;   // the gem or nut he's after; (0, 0) if none
        GridPos patrol;   // where he's walking with nothing to collect; (0, 0) if nowhere
        int cross = 0;    // ticks he stamps his foot, as a player snatched it
        bool furious = false;
        int thief = 0;    // the player he's after then
        int queued = 0;   // ticks he has waited for a monster to get out of his way
        int detour = 0;   // ticks he goes round them instead
        int sulk = 0;     // ticks until he tries again after giving up on that
        int anger = 0;    // furious, ticks until he gives up; -1: never
        int walks = 0;    // with nothing to collect
        int patPause = 0;  // ticks until he pats another monster
        int looked = 0;   // ticks he has looked for something to do in vain
        uint64_t idleSince = 0;  // the tick his break began
        bool sleeping = false;  // sound asleep, until there's a noise (dwarfs = asleep)
        uint64_t wokeAt = 0;    // the tick it woke him
        int pastime = 0;        // which break he's having: kBeer or kNap
        bool napDue = false;    // he has just delivered
        bool wantsBeer = false;  // once he has looked whether he's alone
        uint64_t nextBeer = 0;  // no beer before this tick
        int stuck = 0;          // ticks he has stamped his foot, shut in by rocks
        uint64_t stuckAt = 0;   // the last of them
    };

    static constexpr int kBeer = 0;
    static constexpr int kNap = 1;

    static bool asleep(const DwarfInfo& dwarf) {
        return dwarf.sleeping || (dwarf.mood == DwarfMood::Idle && dwarf.pastime == kNap);
    }

    // Still asleep, but not for long.
    static bool stirring(const DwarfInfo& dwarf) {
        return asleep(dwarf) && !dwarf.sleeping && dwarf.wait <= 2 * kDwarfStirTicks;
    }

    // The dwarf who's patting the monster at (x, y), or null.
    const DwarfInfo* pattedBy(int x, int y) const;

    const std::vector<DwarfInfo>& dwarfs() const {
        return m_dwarfs;
    }

    // What happened during the last step().
    const std::vector<Event>& events() const {
        return m_events;
    }

    uint64_t tickCount() const {
        return m_tickCount;
    }

 private:
    // Per-cell simulation state that the level file doesn't have.
    struct CellState {
        bool falling = false;  // moving down (or rolling): crushes what it lands on
        bool handled = false;  // already updated this tick
        bool fused = false;    // will explode in the explosion phase of this or the next tick
        bool lit = false;      // placed dynamite, burning down: timer is the fuse
        bool halfway = false;  // see isHalfwayIn()
        int8_t fromX = 0;      // see movedFrom()
        int8_t fromY = 0;
        uint8_t timer = 0;                // see timerAt()
        Direction dir = Direction::Left;  // enemies: which way they're heading
        int8_t turned = 0;                // see turnedBy()
        bool stuck = false;               // see isShutIn()
        bool trapped = false;             // an enemy shut in on all sides when it last looked
        uint8_t freedWait = 0;            // an enemy just freed: ticks it stays put, see kFreedWaitTicks
        bool picked = false;              // a Nibbler that has just picked a new way after a pause
        uint8_t phase = 0;                // an enemy's own, see animPhase(); it goes where the enemy goes
        Cell after;  // Explosion: what the cell becomes when the cloud clears; Quicksand: what sinks in it
    };

    enum class PrismState : uint8_t { Dormant, Active, Spent };

    size_t index(int x, int y) const {
        return static_cast<size_t>(y) * m_width + x;
    }

    Cell& cellAt(int x, int y) {
        return m_cells[index(x, y)];
    }

    CellState& stateAt(int x, int y) {
        return m_state[index(x, y)];
    }

    uint32_t random();

    void movePlayer(int index, const PlayerInput& input);
    void settleTouches();
    bool leashAllows(int index, int x, int y) const;

    void updateObject(int x, int y);
    void updateDrop(int x, int y);
    void knockNut(int x, int y);
    void updateQuicksand(int x, int y);
    void updateCrumbleWall(int x, int y);
    void updateEnemy(int x, int y);
    void updateTermite(int x, int y);
    // A boulder or bomb at (x, y) that will fall (or be swallowed) at its next update.
    bool aboutToDrop(int x, int y) const;
    void updateWallFollower(int x, int y, bool leftHand);
    void updateNibbler(int x, int y);
    void updateDwarf(int x, int y);
    void moveDwarf(DwarfInfo& dwarf, GridPos to, int64_t start, int length);
    DwarfInfo& dwarfAt(int x, int y);
    // The first step of a dwarf's quickest way to the nearest gem, or to a cell next to
    // his chest or the thief, or the cell he's patrolling to, or the farthest one he can
    // walk to without digging, or a good place for a break, or just out of a pocket
    // (Open), or to where he can push a rock out of his way. False if there's no way;
    // (0, 0) if he's already there.
    enum class DwarfGoal : uint8_t { Gem, Chest, Thief, Patrol, Farthest, Rest, Dry, Open, Push };
    bool dwarfWay(const DwarfInfo& dwarf, DwarfGoal to, bool roundPlayers, GridPos& step, GridPos& goal) const;
    // Whether something would fall on him (or a mate, or a bomb go off next to them) if he
    // stood at `to` for a while, having come through the cells in `dug`.
    bool bringsDown(const DwarfInfo& dwarf, const GridPos* dug, int count, GridPos to) const;
    // Which way he could push a rock from pos and follow it, without harm to anybody: -1, 1, or 0 for none.
    int pushFrom(const DwarfInfo& dwarf, GridPos pos) const;
    bool underCrumbleWall(int x, int y) const;
    void provoke(DwarfInfo& dwarf, int player);
    void wake(DwarfInfo& dwarf);
    // Something loud at (x, y): whoever sleeps near it wakes up.
    void noise(int x, int y);
    // Away from his chest, and from the other dwarfs.
    bool goodForABreak(const DwarfInfo& dwarf, GridPos pos) const;
    // No other dwarf's near enough to see his beer.
    bool alone(const DwarfInfo& dwarf) const;
    void takeNap(DwarfInfo& dwarf);
    // Whether pos is on the screen that follows this player.
    bool onScreenOf(int player, GridPos pos) const;
    // Every dwarf on the player's screen has seen what they did.
    void witness(int player);
    void strikePlayer(DwarfInfo& dwarf);
    // Starts on a monster beside him, if there is one and he's in the mood.
    bool patMonster(DwarfInfo& dwarf);
    void gemSnatched(int x, int y, int player);
    // The nearest burning lantern that lures a bug at (x, y), or nullptr.
    const Light* lureOf(int x, int y) const;
    // The step that takes a bug at (x, y) straight towards target, blindly: along the
    // axis with the larger distance, or the other one if that's blocked. (0, 0) if both are.
    GridPos wayTowards(int x, int y, GridPos target) const;
    bool enemyCanEnter(int x, int y, TileType enemy) const;
    void moveEnemy(int x, int y, int toX, int toY);
    void growMoss();
    // How near the flood is to every cell, for the dwarfs, and which chests it has swallowed.
    void measureFlood();
    // Cells the flood has to go to get to (x, y); kFloodFar if it isn't near, or there's none.
    int floodAt(int x, int y) const {
        return m_floodCells.empty() ? kFloodFar : m_floodCells[index(x, y)];
    }
    bool dryChest(GridPos chest) const;
    static constexpr uint8_t kFloodFar = 12;

    void moveObject(int x, int y, int toX, int toY);
    void killPlayer(int index);

    // Empty cave with no player standing in it: somewhere an object can move to.
    bool isFree(int x, int y) const;
    int playerAt(int x, int y) const;  // index of the player at (x, y), or -1

    void setOff(int x, int y, std::vector<GridPos>& queue);
    void explode(int x, int y);
    void updateTimers();

    void addEvent(EventType type, int x, int y, int player = -1, TileType tile = TileType::Empty, uint8_t variant = 0);

    int m_width = 0;
    int m_height = 0;
    std::vector<Cell> m_cells;
    std::vector<CellState> m_state;
    Cell m_surprise[kSurpriseSize][kSurpriseSize] = {};
    uint32_t m_random = 1;

    PlayerState m_players[kMaxPlayers];
    int m_playerCount = 0;

    int m_gems = 0;
    int m_quota = 0;
    unsigned m_keys = 0;  // bit per KeyColor; the inventory is shared by both players
    int m_dynamite = 0;

    int m_ticksLeft = 0;
    bool m_timeUp = false;
    int m_mossMax = 0;
    bool m_mossDripsOnly = false;
    bool m_mossDirtOnly = false;
    bool m_mossEachPatch = false;
    int m_mossGrowOneIn = kMossGrowOneIn;
    int m_mossDripOneIn = kMossDripOneIn;
    int m_crumbleOneIn = kCrumbleOneIn;
    int m_lanternTicks = kLanternSeconds * kTicksPerSecond;
    int m_floodTicks = kMossFloodCreepTicks;
    int m_lanternRange = kLanternRange;
    int m_dwarfAngerTicks = kDwarfAngerSeconds * kTicksPerSecond;
    bool m_termitesSideways = false;
    int m_prismTicks = 0;
    int m_prismTicksLeft = 0;
    PrismState m_prism = PrismState::Dormant;

    std::vector<GridPos> m_explodeNow;   // set off this tick
    std::vector<GridPos> m_explodeNext;  // caught in an explosion: go off next tick
    std::vector<Event> m_events;
    std::vector<MossCreep> m_mossCreeping;
    std::vector<uint8_t> m_floodCells;
    std::vector<Light> m_lights;
    std::vector<DwarfInfo> m_dwarfs;  // the living ones
    struct ChestInfo {
        GridPos pos;
        int value = 0;  // what's in it
    };
    std::vector<ChestInfo> m_chests;
    bool m_hasDwarfChest = false;
    uint64_t m_tickCount = 0;
};
