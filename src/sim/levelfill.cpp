/*
 * levelfill.cpp - Fills a level with a random cave.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "levelfill.h"

#include <algorithm>
#include <cstdlib>
#include <deque>

namespace {
    // How much of the cave each amount is, in thousandths: about what the game's own levels
    // have for "some", half as much for "few" and twice as much for "many".
    constexpr int kEmeralds[kNumFillAmounts] = {0, 18, 32, 60};
    constexpr int kBoulders[kNumFillAmounts] = {0, 20, 40, 80};
    constexpr int kNuts[kNumFillAmounts] = {0, 5, 12, 25};
    constexpr int kBombs[kNumFillAmounts] = {0, 4, 9, 18};
    constexpr int kWalls[kNumFillAmounts] = {0, 15, 40, 80};
    constexpr int kMonsters[kNumFillAmounts] = {0, 2, 4, 8};  // of each kind
    constexpr int kMossPatches[kNumFillAmounts] = {0, 1, 2, 4};  // these four: in a thousand cells
    constexpr int kPools[kNumFillAmounts] = {0, 1, 3, 5};
    constexpr int kDwarfs[kNumFillAmounts] = {0, 1, 2, 4};
    constexpr int kEmeraldsPerDiamond = 6;
    constexpr int kNutsPerHardNut = 8;
    constexpr int kBombsPerDynamite = 2;
    constexpr int kHollowsPercent = 20;  // of a classic cave

    // Kept free around the starts, in cells to every side: closed-in dirt right beside
    // them, nothing heavy a bit further out, and no monsters before a good run.
    constexpr int kStartDirt = 2;
    constexpr int kStartNoRocks = 4;
    constexpr int kStartNoMonsters = 8;

    constexpr size_t kWorthJoining = 12;  // cells of a part of the cave that's cut off

    constexpr int kTries = 300;  // to find a place for something

    constexpr GridPos kSides[] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};

    // What a player gets into by walking or digging.
    bool canEnter(TileType type) {
        return type == TileType::Empty || type == TileType::Dirt || type == TileType::Lift ||
               type == TileType::Key || type == TileType::Dynamite || gemValue(type) > 0 || isEnemy(type) ||
               type == TileType::Dwarf;
    }

    // Nothing holds up a rock here, now or once the monster has moved on.
    bool isOpen(TileType type) {
        return type == TileType::Empty || isEnemy(type) || type == TileType::Dwarf;
    }

    // All the cells player 1 can get to.
    std::vector<bool> reachable(const Level& level) {
        std::vector<bool> reached(level.cells.size());
        std::vector<GridPos> next = {level.starts[0]};
        reached[static_cast<size_t>(level.starts[0].y) * level.width + level.starts[0].x] = true;
        while (!next.empty()) {
            const GridPos pos = next.back();
            next.pop_back();
            for (const GridPos& side : kSides) {
                const GridPos to = {pos.x + side.x, pos.y + side.y};
                if (to.x < 0 || to.y < 0 || to.x >= level.width || to.y >= level.height) {
                    continue;
                }
                const size_t index = static_cast<size_t>(to.y) * level.width + to.x;
                if (!reached[index] && canEnter(level.cells[index].type)) {
                    reached[index] = true;
                    next.push_back(to);
                }
            }
        }
        return reached;
    }

    class Filler {
     public:
        Filler(const Level& level, const FillSettings& settings) : m_level(level), m_settings(settings) {
            m_random = settings.seed * 2654435761u ^ 0x9E3779B9u;
            if (m_random == 0) {
                m_random = 1;
            }
        }

        Level fill() {
            clear();
            if (m_settings.style == FillStyle::Caverns) {
                carveCaverns();
            } else {
                carveHollows();
            }
            buildWalls();
            closeInStarts();
            connect(m_level.starts[1]);
            joinCaves();
            placeExit();
            placePools();
            placeMoss();
            placeDwarfs();
            placeMonsters(TileType::Termite, FillTiles::Termites);
            placeMonsters(TileType::Flutter, FillTiles::Flutters);
            placeMonsters(TileType::Glimmerbug, FillTiles::Glimmerbugs);
            placeMonsters(TileType::Nibbler, FillTiles::Nibblers);
            joinCaves();  // moss and lava may be in the way now
            scatterObjects();
            settle();
            connect(m_level.starts[1]);
            joinCaves();  // and rocks
            connectExit();
            adjustSettings();
            return m_level;
        }

     private:
        enum class Use : uint8_t {
            Fixed,  // never changed: the border, the starts and what was there before
            Free,
            Used,   // something has been put here
        };

        uint32_t random() {
            m_random ^= m_random << 13;
            m_random ^= m_random >> 17;
            m_random ^= m_random << 5;
            return m_random;
        }
        int random(int from, int to) {  // both included
            return from + static_cast<int>(random() % static_cast<uint32_t>(to - from + 1));
        }
        bool oneIn(int n) {
            return random(1, n) == 1;
        }

        size_t index(int x, int y) const {
            return static_cast<size_t>(y) * m_level.width + x;
        }
        bool inside(int x, int y) const {
            return x > 0 && y > 0 && x < m_level.width - 1 && y < m_level.height - 1;
        }
        TileType type(int x, int y) const {
            return m_level.at(x, y).type;
        }
        bool isFree(int x, int y) const {
            return inside(x, y) && m_use[index(x, y)] == Use::Free;
        }
        void set(int x, int y, TileType type) {
            m_level.cells[index(x, y)] = {type, 0};
        }
        void put(int x, int y, TileType type, Use use = Use::Used) {
            set(x, y, type);
            m_use[index(x, y)] = use;
        }
        GridPos somewhere() {
            return {random(1, m_level.width - 2), random(1, m_level.height - 2)};
        }

        // How far the nearer start is, in cells to the side or up and down.
        int fromStarts(int x, int y) const {
            int nearest = m_level.width + m_level.height;
            for (const GridPos& start : m_level.starts) {
                nearest = std::min(nearest, std::max(std::abs(start.x - x), std::abs(start.y - y)));
            }
            return nearest;
        }

        int amountOf(FillTiles tiles, const int (&amounts)[kNumFillAmounts]) const {
            return amounts[static_cast<int>(m_settings.amount(tiles))];
        }
        int share(FillTiles tiles, const int (&perThousand)[kNumFillAmounts]) const {
            return (m_cells * amountOf(tiles, perThousand) + 500) / 1000;
        }
        // For what there are only a few of: at least one more for each amount.
        int number(FillTiles tiles, const int (&perThousand)[kNumFillAmounts]) const {
            const int least = std::min(static_cast<int>(m_settings.amount(tiles)), m_cells / 100);
            return std::max(least, share(tiles, perThousand));
        }

        void clear() {
            m_use.assign(m_level.cells.size(), Use::Fixed);
            for (int y = 1; y < m_level.height - 1; y++) {
                for (int x = 1; x < m_level.width - 1; x++) {
                    const bool start = m_level.starts[0] == GridPos{x, y} || m_level.starts[1] == GridPos{x, y};
                    if (start) {
                        continue;
                    }
                    if (!m_settings.onlyDirt) {
                        set(x, y, TileType::Dirt);
                    }
                    if (type(x, y) == TileType::Dirt && !(m_settings.onlyDirt && besideSomething(x, y))) {
                        m_use[index(x, y)] = Use::Free;
                        m_cells++;
                    }
                }
            }
        }

        // The dirt around what's been built stays, too: it may hold up a rock or shut in a monster.
        bool besideSomething(int x, int y) const {
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    const TileType near = type(x + dx, y + dy);
                    if (near != TileType::Dirt && near != TileType::Empty && near != TileType::Bedrock) {
                        return true;
                    }
                }
            }
            return false;
        }

        void carveHollows() {
            const int wanted = m_cells * kHollowsPercent / 100;
            int carved = 0;
            for (int i = 0; i < m_cells && carved < wanted; i++) {
                const GridPos at = somewhere();
                const bool tunnel = oneIn(3);
                const int halfWidth = tunnel ? random(3, 6) : random(1, 3);
                const int halfHeight = tunnel ? 0 : random(0, 1);
                for (int dy = -halfHeight; dy <= halfHeight; dy++) {
                    for (int dx = -halfWidth; dx <= halfWidth; dx++) {
                        const bool corner = halfHeight > 0 && std::abs(dy) == halfHeight && std::abs(dx) == halfWidth;
                        if (!corner && isFree(at.x + dx, at.y + dy) && type(at.x + dx, at.y + dy) == TileType::Dirt) {
                            set(at.x + dx, at.y + dy, TileType::Empty);
                            carved++;
                        }
                    }
                }
            }
        }

        // Blobs: random dots that each become what most of the cells around them are, a few
        // times over. Beyond the border it's solid.
        std::vector<bool> blobs(int percent) {
            std::vector<bool> solid(m_level.cells.size(), true);
            for (int y = 1; y < m_level.height - 1; y++) {
                for (int x = 1; x < m_level.width - 1; x++) {
                    solid[index(x, y)] = random(1, 100) <= percent;
                }
            }
            for (int round = 0; round < 4; round++) {
                const std::vector<bool> before = solid;
                for (int y = 1; y < m_level.height - 1; y++) {
                    for (int x = 1; x < m_level.width - 1; x++) {
                        int around = 0;
                        for (int dy = -1; dy <= 1; dy++) {
                            for (int dx = -1; dx <= 1; dx++) {
                                around += before[index(x + dx, y + dy)];
                            }
                        }
                        solid[index(x, y)] = around >= 5;
                    }
                }
            }
            return solid;
        }

        void carveCaverns() {
            const std::vector<bool> solid = blobs(51);
            const std::vector<bool> rock = blobs(43);
            for (int y = 1; y < m_level.height - 1; y++) {
                for (int x = 1; x < m_level.width - 1; x++) {
                    if (isFree(x, y) && !solid[index(x, y)]) {
                        set(x, y, TileType::Empty);
                    } else if (isFree(x, y) && rock[index(x, y)]) {
                        set(x, y, TileType::Bedrock);
                    }
                }
            }
        }

        void buildWalls() {
            const int wanted = share(FillTiles::Walls, kWalls);
            int built = 0;
            for (int i = 0; i < m_cells && built < wanted; i++) {
                const GridPos at = somewhere();
                const bool flat = !oneIn(3);
                const int length = std::min(flat ? random(4, 10) : random(3, 5), wanted - built);
                for (int step = 0; step < length; step++) {
                    const int x = at.x + (flat ? step : 0);
                    const int y = at.y + (flat ? 0 : step);
                    if (isFree(x, y) && type(x, y) == TileType::Dirt) {
                        set(x, y, TileType::BrickWall);
                        built++;
                    }
                }
            }
        }

        // Dirt all around the starts, so nothing gets at the players before they dig their way out.
        void closeInStarts() {
            for (int y = 1; y < m_level.height - 1; y++) {
                for (int x = 1; x < m_level.width - 1; x++) {
                    if (isFree(x, y) && fromStarts(x, y) <= kStartDirt) {
                        set(x, y, TileType::Dirt);
                    }
                }
            }
        }

        // Digs a way from player 1 to the goal, through as few obstacles as possible, if there isn't one.
        void connect(GridPos goal) {
            std::vector<int> cost(m_level.cells.size(), -1);
            std::vector<GridPos> from(m_level.cells.size());
            std::deque<GridPos> next = {m_level.starts[0]};
            cost[index(m_level.starts[0].x, m_level.starts[0].y)] = 0;
            while (!next.empty()) {
                const GridPos pos = next.front();
                next.pop_front();
                const int soFar = cost[index(pos.x, pos.y)];
                for (const GridPos& side : kSides) {
                    const GridPos to = {pos.x + side.x, pos.y + side.y};
                    if (!inside(to.x, to.y)) {
                        continue;
                    }
                    const size_t there = index(to.x, to.y);
                    const bool open = canEnter(m_level.cells[there].type);
                    if (!open && m_use[there] == Use::Fixed) {
                        continue;
                    }
                    const int total = soFar + (open ? 0 : 1);
                    if (cost[there] >= 0 && cost[there] <= total) {
                        continue;
                    }
                    cost[there] = total;
                    from[there] = pos;
                    if (open) {
                        next.push_front(to);
                    } else {
                        next.push_back(to);
                    }
                }
            }
            if (cost[index(goal.x, goal.y)] < 0) {
                return;  // shut in by what was there before
            }
            for (GridPos pos = goal; !(pos == m_level.starts[0]); pos = from[index(pos.x, pos.y)]) {
                if (!canEnter(type(pos.x, pos.y))) {
                    set(pos.x, pos.y, TileType::Dirt);
                }
            }
        }

        // Digs ways to all the parts of the cave that are cut off, but for the smallest.
        void joinCaves() {
            m_reached = reachable(m_level);
            std::vector<bool> seen = m_reached;
            for (int y = 1; y < m_level.height - 1; y++) {
                for (int x = 1; x < m_level.width - 1; x++) {
                    if (seen[index(x, y)] || !canEnter(type(x, y))) {
                        continue;
                    }
                    std::vector<GridPos> part = {{x, y}};
                    seen[index(x, y)] = true;
                    for (size_t i = 0; i < part.size(); i++) {
                        for (const GridPos& side : kSides) {
                            const GridPos to = {part[i].x + side.x, part[i].y + side.y};
                            if (!seen[index(to.x, to.y)] && canEnter(type(to.x, to.y))) {
                                seen[index(to.x, to.y)] = true;
                                part.push_back(to);
                            }
                        }
                    }
                    if (part.size() >= kWorthJoining) {
                        connect({x, y});
                    }
                }
            }
            m_reached = reachable(m_level);
        }

        // Far away from the start, but not always in the same corner. Not if there's one already.
        void placeExit() {
            GridPos exit;
            int farthest = -1;
            for (const Cell& cell : m_level.cells) {
                if (cell.type == TileType::Lift) {
                    return;
                }
            }
            const int slack = (m_level.width + m_level.height) / 6;
            for (int y = 1; y < m_level.height - 1; y++) {
                for (int x = 1; x < m_level.width - 1; x++) {
                    if (!isFree(x, y) || !m_reached[index(x, y)]) {
                        continue;
                    }
                    const int distance = std::abs(x - m_level.starts[0].x) + std::abs(y - m_level.starts[0].y) +
                                         random(0, slack);
                    if (distance > farthest) {
                        farthest = distance;
                        exit = {x, y};
                    }
                }
            }
            if (farthest >= 0) {
                put(exit.x, exit.y, TileType::Lift, Use::Fixed);
            }
        }

        void connectExit() {
            if (exitInReach(m_level)) {
                return;
            }
            for (int y = 1; y < m_level.height - 1; y++) {
                for (int x = 1; x < m_level.width - 1; x++) {
                    if (type(x, y) == TileType::Lift) {
                        connect({x, y});
                    }
                }
            }
        }

        // Whether the whole rectangle is free, in reach, and far enough from the starts.
        bool roomAt(int left, int top, int width, int height, int distance) const {
            for (int y = top; y < top + height; y++) {
                for (int x = left; x < left + width; x++) {
                    if (!isFree(x, y) || !m_reached[index(x, y)] || fromStarts(x, y) < distance) {
                        return false;
                    }
                }
            }
            return true;
        }

        // Lava in a tub of bedrock, with a bit of open cave above it.
        void placePools() {
            const int wanted = number(FillTiles::Lava, kPools);
            for (int i = 0, placed = 0; i < kTries * wanted && placed < wanted; i++) {
                const GridPos at = somewhere();
                const int width = random(4, 8);
                if (!roomAt(at.x, at.y, width, 3, kStartNoRocks)) {
                    continue;
                }
                for (int x = at.x; x < at.x + width; x++) {
                    const bool rim = x == at.x || x == at.x + width - 1;
                    if (!rim) {
                        set(x, at.y, TileType::Empty);
                    }
                    put(x, at.y + 1, rim ? TileType::Bedrock : TileType::GooPool, Use::Fixed);
                    put(x, at.y + 2, TileType::Bedrock, Use::Fixed);
                }
                placed++;
            }
        }

        // Little patches inside the dirt, so the players have time to shut them in.
        void placeMoss() {
            const int wanted = number(FillTiles::Moss, kMossPatches);
            for (int i = 0, placed = 0; i < kTries * wanted && placed < wanted; i++) {
                const GridPos at = somewhere();
                if (!roomAt(at.x, at.y, 2, 1, kStartNoMonsters) || !closed(at.x, at.y, 2, 1) ||
                    type(at.x, at.y) != TileType::Dirt || type(at.x + 1, at.y) != TileType::Dirt) {
                    continue;
                }
                put(at.x, at.y, TileType::Glowmoss);
                put(at.x + 1, at.y, TileType::Glowmoss);
                m_hasMoss = true;
                placed++;
            }
        }

        // No open cave (or moss, which beetles burst on) right around the rectangle.
        bool closed(int left, int top, int width, int height) const {
            for (int y = top - 1; y <= top + height; y++) {
                for (int x = left - 1; x <= left + width; x++) {
                    const bool within = x >= left && x < left + width && y >= top && y < top + height;
                    if (!within && (isOpen(type(x, y)) || type(x, y) == TileType::Glowmoss)) {
                        return false;
                    }
                }
            }
            return true;
        }

        // Digs a hollow with nothing open around it.
        bool digRoom(int width, int height, GridPos& room) {
            for (int i = 0; i < kTries; i++) {
                room = somewhere();
                if (roomAt(room.x, room.y, width, height, kStartNoMonsters) &&
                    closed(room.x, room.y, width, height)) {
                    for (int y = room.y; y < room.y + height; y++) {
                        for (int x = room.x; x < room.x + width; x++) {
                            set(x, y, TileType::Empty);
                        }
                    }
                    return true;
                }
            }
            return false;
        }

        // One chest for all of them, the first one beside it.
        void placeDwarfs() {
            const int wanted = number(FillTiles::Dwarfs, kDwarfs);
            bool chest = false;
            for (const Cell& cell : m_level.cells) {
                chest = chest || cell.type == TileType::Chest;
            }
            for (int i = 0; i < wanted; i++) {
                GridPos room;
                if (!digRoom(4, 2, room) && !digRoom(3, 1, room)) {
                    return;
                }
                const int floor = type(room.x, room.y + 1) == TileType::Empty ? room.y + 1 : room.y;
                if (!chest) {
                    put(room.x, floor, TileType::Chest, Use::Fixed);
                    chest = true;
                }
                put(room.x + 2, floor, TileType::Dwarf);
            }
        }

        // The open cave the players are in from the start: no monsters in there.
        std::vector<bool> openToPlayers() const {
            std::vector<bool> open(m_level.cells.size());
            std::vector<GridPos> next(std::begin(m_level.starts), std::end(m_level.starts));
            while (!next.empty()) {
                const GridPos pos = next.back();
                next.pop_back();
                if (open[index(pos.x, pos.y)] || !isOpen(type(pos.x, pos.y))) {
                    continue;
                }
                open[index(pos.x, pos.y)] = true;
                for (const GridPos& side : kSides) {
                    next.push_back({pos.x + side.x, pos.y + side.y});
                }
            }
            return open;
        }

        bool besideOpen(int x, int y) const {
            for (const GridPos& side : kSides) {
                if (type(x + side.x, y + side.y) == TileType::Empty) {
                    return true;
                }
            }
            return false;
        }

        bool besideMoss(int x, int y) const {
            for (const GridPos& side : kSides) {
                if (type(x + side.x, y + side.y) == TileType::Glowmoss) {
                    return true;
                }
            }
            return false;
        }

        void placeMonsters(TileType monster, FillTiles tiles) {
            const std::vector<bool> open = openToPlayers();
            const int wanted = number(tiles, kMonsters);
            for (int i = 0; i < wanted; i++) {
                bool placed = false;
                for (int tries = 0; tries < kTries && !placed; tries++) {
                    const GridPos at = somewhere();
                    if (isFree(at.x, at.y) && type(at.x, at.y) == TileType::Empty && !open[index(at.x, at.y)] &&
                        fromStarts(at.x, at.y) >= kStartNoMonsters && besideOpen(at.x, at.y) &&
                        !besideMoss(at.x, at.y)) {
                        put(at.x, at.y, monster);
                        placed = true;
                    }
                }
                GridPos room;
                if (!placed && digRoom(4, 2, room)) {
                    put(room.x + 1, room.y + 1, monster);
                }
            }
            m_hasNibblers = m_hasNibblers || (monster == TileType::Nibbler && wanted > 0);
        }

        // Whether something heavy would stay where it is.
        bool rests(int x, int y) const {
            const TileType below = type(x, y + 1);
            if (isOpen(below) || below == TileType::GooPool) {
                return false;
            }
            for (const int side : {-1, 1}) {
                const TileType corner = type(x + side, y + 1);
                if (isRounded(below) && isOpen(type(x + side, y)) &&
                    (isOpen(corner) || corner == TileType::GooPool)) {
                    return false;
                }
            }
            return true;
        }

        bool placeObject(int x, int y, TileType object) {
            if (!isFree(x, y) || !m_reached[index(x, y)] || fromStarts(x, y) < kStartNoRocks) {
                return false;
            }
            const TileType now = type(x, y);
            const bool lying = now == TileType::Empty && isHeavy(object) && rests(x, y);
            if (now != TileType::Dirt && !lying) {
                return false;
            }
            if (isHeavy(object) && !rests(x, y)) {
                return false;
            }
            put(x, y, object);
            return true;
        }

        // Often a few side by side: runs of gems look better than dots, and lead the way.
        void scatter(TileType object, int count, int longestRun = 1) {
            for (int i = 0; i < kTries + 50 * count && count > 0; i++) {
                GridPos at = somewhere();
                for (int run = random(1, longestRun); run > 0 && count > 0; run--, at.x++) {
                    count -= placeObject(at.x, at.y, object);
                }
            }
        }

        void scatterObjects() {
            const int emeralds = share(FillTiles::Gems, kEmeralds);
            scatter(TileType::Emerald, emeralds, 4);  // first: they matter most where there's little room
            scatter(TileType::Diamond, emeralds / kEmeraldsPerDiamond);
            scatter(TileType::Boulder, share(FillTiles::Boulders, kBoulders), 2);
            const int nuts = share(FillTiles::Nuts, kNuts);
            scatter(TileType::HardNut, nuts / kNutsPerHardNut);
            scatter(TileType::Nut, nuts - nuts / kNutsPerHardNut, 2);
            const int bombs = number(FillTiles::Bombs, kBombs);
            scatter(TileType::Bomb, bombs);
            scatter(TileType::Dynamite, (bombs + kBombsPerDynamite - 1) / kBombsPerDynamite);
        }

        // What would still fall or roll, as something under it has changed, becomes dirt.
        void settle() {
            for (bool changed = true; changed;) {
                changed = false;
                for (int y = 1; y < m_level.height - 1; y++) {
                    for (int x = 1; x < m_level.width - 1; x++) {
                        if (m_use[index(x, y)] == Use::Used && isHeavy(type(x, y)) && !rests(x, y)) {
                            set(x, y, TileType::Dirt);
                            changed = true;
                        }
                    }
                }
            }
        }

        void adjustSettings() {
            const std::vector<bool> reached = reachable(m_level);
            int gems = 0;
            for (size_t i = 0; i < reached.size(); i++) {
                gems += reached[i] ? gemValue(m_level.cells[i].type) : 0;
            }
            const int quota = (gems * 3 + 3) / 4;
            m_level.quota = quota >= 20 ? quota / 5 * 5 : quota;

            if (m_hasMoss && m_level.mossMax == 0) {
                m_level.mossMax = std::clamp(m_cells / 10, 40, 200);
            }
            bool surprise = false;
            for (const auto& row : m_level.surprise) {
                for (const Cell& cell : row) {
                    surprise = surprise || cell.type != TileType::Empty;
                }
            }
            if (m_hasNibblers && !surprise) {
                for (const GridPos& at : {GridPos{1, 0}, GridPos{0, 1}, GridPos{2, 1}, GridPos{1, 2}}) {
                    m_level.surprise[at.y][at.x] = {TileType::Emerald, 0};
                }
                m_level.surprise[1][1] = {TileType::Diamond, 0};
            }
        }

        Level m_level;
        const FillSettings& m_settings;
        std::vector<Use> m_use;
        std::vector<bool> m_reached;
        int m_cells = 0;  // that can be filled
        uint32_t m_random = 1;
        bool m_hasMoss = false;
        bool m_hasNibblers = false;
    };
}

Level filledLevel(const Level& level, const FillSettings& settings) {
    // Now and then a pool of lava blocks the only way to the exit: then it's another cave. If
    // what was there before shuts in the start or the exit, none of them will do.
    constexpr uint32_t kCaves = 10;
    Level filled;
    for (uint32_t i = 0; i < kCaves; i++) {
        FillSettings another = settings;
        another.seed = settings.seed + i * 7919;
        filled = Filler(level, another).fill();
        if (exitInReach(filled)) {
            break;
        }
    }
    return filled;
}

bool exitInReach(const Level& level) {
    const std::vector<bool> reached = reachable(level);
    for (size_t i = 0; i < reached.size(); i++) {
        if (reached[i] && level.cells[i].type == TileType::Lift) {
            return true;
        }
    }
    return false;
}
