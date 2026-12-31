/*
 * playscreen.h - A level being played: the World, its camera, and how it's drawn.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <SDL3/SDL.h>
#include <vector>
#include "camera.h"
#include "language.h"
#include "level.h"
#include "palette.h"
#include "playeranim.h"
#include "playerinput.h"
#include "simconstants.h"
#include "sounds.h"
#include "tileanim.h"
#include "tileset.h"
#include "world.h"

class PlayScreen {
 public:
    // Starts the level. In 1P, firstCharacter is who the player chose; in 2P, Player 1
    // is Franka and Player 2 Tilda.
    void start(const Level& level, int playerCount, Character firstCharacter);

    // The sound effects to play for what happens in the level; without them, it's
    // silent.
    void setSounds(const Sounds* sounds) {
        m_sounds = sounds;
    }

    // Starts the current level again from the beginning.
    void restart();

    // Lost because the clock ran out (rather than because a buddy died).
    bool timeUp() const;

    // Stops the sounds that last (the fuse), when leaving the level.
    void stopSounds() const {
        if (m_sounds) {
            m_sounds->stopLoops();
        }
    }

    // Whether the level is won or lost (the world may still be playing out), and
    // whether the box saying so is up yet.
    bool decided() const;

    const std::string& name() const {
        return levelName(m_level);
    }

    // Once the highscores have taken its place, the box saying how it went stays away.
    void closeEndBox() {
        m_endBoxClosed = true;
    }

    // No name over the cave this time: the box with the hint has it.
    void hideName() {
        m_nameShown = false;
    }

    // The level's hint for the player, in the current language; empty if it has none.
    const std::string& hint() const {
        return levelHint(m_level);
    }
    bool endBoxShown() const;
    bool won() const;

    // The result of a won level, and the records it broke, for the box to mention.
    int gems() const {
        return m_world.gems();
    }
    uint64_t endTick() const {
        return m_endTick;
    }

    enum class Outcome {
        Playing,
        Completed,  // the level was just finished (reported once)
        Continue,   // the player wants to move on from the "well done" box
    };

    // Advances one simulation tick. Once the level is lost, a press of the action
    // button restarts it; once it's won, a press continues.
    Outcome tick(const PlayerInput (&inputs)[kMaxPlayers]);

    // Player 1's inputs from the start of the level to now, for a solo run;
    // empty otherwise. What was rewound isn't in it, so it's still a solution.
    // See src/sim/replay.h.
    std::vector<PlayerInput> recording() const;

    // Moves the camera along with the players. Call once per frame before render().
    // alpha (0..1) is how far rendering is between the previous tick and the current one.
    void updateCamera(float alpha);

    // players, enemies and anims are the animation sheets (see playeranim.h,
    // enemyanim.h, tileanim.h); without them, everything is drawn still, from the
    // tileset.
    void render(SDL_Renderer* renderer, const Tileset& tileset, const Tileset& players, const Tileset& enemies,
                const Tileset& anims, float alpha) const;

 private:
    // Where player i is drawn (top-left, level pixels), between their last two positions.
    void playerPixel(int index, float alpha, float& x, float& y) const;
    void cameraTarget(float alpha, float& x, float& y) const;

    // Draws animated terrain (goo, an active prism wall, the open exit) from the
    // animation sheet at screen position (sx, sy). False if the cell isn't animated
    // that way, or there is no sheet.
    bool drawAnimatedTerrain(SDL_Renderer* renderer, const Tileset& anims, const Cell& cell, int x, int y, float sx,
                             float sy, uint64_t ms) const;

    // Turns this tick's world events into effects on screen.
    void handleEvents(const PlayerInput (&inputs)[kMaxPlayers]);

    bool lavaAt(int x, int y) const;
    void drawDwarf(SDL_Renderer* renderer, const Tileset& tileset, const World::DwarfInfo& dwarf, float sx,
                   float sy, uint64_t ms, float alpha) const;
    SDL_FPoint dwarfPlace(const World::DwarfInfo& dwarf, float alpha) const;

    // On the lava already drawn at (x, y), if it's the top of a pool: its waves, and the
    // bubbles and spurts in the open cell above it.
    void drawLavaSurface(SDL_Renderer* renderer, const Tileset& anims, int x, int y, float sx, float sy,
                         uint64_t ms) const;
    void renderHud(SDL_Renderer* renderer, const Tileset& tileset) const;
    void renderLevelName(SDL_Renderer* renderer) const;
    void renderEndBox(SDL_Renderer* renderer) const;

    // A short-lived animation at a cell, e.g. dirt crumbling where it was dug. Either
    // frames of the animation sheet (frames > 0), or a sprite of the tileset, faded
    // out if fade. Runs on the clock, from startMs for lengthMs.
    struct Effect {
        GridPos pos;
        TileAnim anim = TileAnim::Burst;
        int frames = 0;
        Sprite sprite = Sprite::Empty;
        bool fade = false;
        bool overPlayers = false;  // else drawn over objects, under players
        int offsetX = 0;           // pixels off the cell: the puff of a buddy who lunged
        int offsetY = 0;
        Direction dir = Direction::Up;  // dug dirt: the way it was dug
        TileType tile = TileType::Empty;  // moss growing: what the cell was
        uint64_t startMs = 0;
        uint64_t lengthMs = 0;
    };

    void addEffect(const Event& event, uint64_t now);
    // The dug dirt crumbling away at pos, or null if there's none.
    const Effect* crumbling(GridPos pos, uint64_t ms) const;
    // Glowmoss bursting out to fill the cell at pos as it takes it, or null.
    const Effect* mossGrowing(GridPos pos, uint64_t ms) const;
    // How far it has got, in frames of the crumble (0..kCrumbleFrames - 1).
    static int crumbleFrame(const Effect& effect, uint64_t ms);
    // Whether the ragged edge on side (0..3) of a cell shows, and which part of it, while
    // the dirt next to it on that side (next, if any) crumbles away.
    static bool edgeShown(int side, const Effect* next, uint64_t ms, SDL_Rect& part);

    // Plays the sounds for this tick's events: each sound at most once a tick, and
    // only for what happens on screen (the players are always heard). Keeps the fuse
    // loop going while lit dynamite is on screen.
    void playSounds();
    // Sounds that depend on what's on screen: the fuse loop while lit dynamite burns,
    // and enemies on the move.
    void updateLoops();

    bool onScreen(int x, int y) const;
    void renderEffects(SDL_Renderer* renderer, const Tileset& tileset, const Tileset& anims, bool overPlayers,
                       int cameraX, int cameraY, uint64_t ms) const;

    Level m_level;
    int m_playerCount = 1;
    int m_ticksSinceStart = 0;
    bool m_endBoxClosed = false;
    bool m_nameShown = true;  // the level's name shows over the cave when it starts
    int m_lastGrumbleTick = 0;
    int m_nextNibblerTick = 0;  // no Nibbler is heard before this
    int m_ticksSinceEnd = 0;  // since the level was won or lost
    uint64_t m_endTick = 0;   // the world's tick count when it was
    // Every tick's inputs since the start, while the level is being played: the
    // recording a solo run saves.
    struct TickInputs {
        PlayerInput players[kMaxPlayers];
    };
    std::vector<TickInputs> m_history;
    // How each Termite moved in the tick before the last one (by cell, y * width + x):
    // it steps only every kTermiteMoveInterval ticks, but walks over all of them.
    std::vector<GridPos> m_lastMoves;
    // How far each rolling object (boulder, nut, bomb, gem) has turned, by cell. Rolling
    // sideways sets it turning, and it keeps turning through the fall that follows,
    // spread over the cells it looks set to cover so it comes to rest upright. A plain
    // fall doesn't turn it. See updateRolls().
    struct Roll {
        float from = 0.0f;  // its angle at the start of this tick, degrees clockwise
        float to = 0.0f;    // and at the end: a multiple of 360 once it comes to rest
        int8_t dir = 1;     // 1 clockwise, -1 counter-clockwise
        bool moved = false;     // it fell or rolled into this cell this tick
        bool turning = false;   // it's turning: it rolled sideways, and hasn't come to rest
        bool settling = false;  // it stopped somewhere unforeseen, and turns back upright
    };
    std::vector<Roll> m_rolls;
    int freeBelow(int x, int y) const;
    void updateRolls();
    // After a restart, the action button that chose it may still be held;
    // it's ignored until let go, so letting go doesn't drop dynamite.
    bool m_ignoreAction[kMaxPlayers] = {};
    World m_world;
    Camera m_camera;
    Uint64 m_lastCameraUpdateNs = 0;
    Character m_characters[kMaxPlayers] = {kFranka, kTilda};
    PlayerAnim m_anims[kMaxPlayers];
    uint64_t m_exitMs[kMaxPlayers] = {};  // when each buddy went into the exit (SDL_GetTicks), else 0
    std::vector<Effect> m_effects;
    GridPos m_hardenOrigin;  // where this tick's moss hardening started, for its wave
    const Sounds* m_sounds = nullptr;
    // A sound to play some ticks from now, e.g. the puff after a buddy is struck.
    struct PendingSound {
        Sound sound;
        int tick;  // m_ticksSinceStart to play it at
    };
    std::vector<PendingSound> m_pendingSounds;
    bool m_leashBlocked[kMaxPlayers] = {};  // last tick, so a held bump boings once
    int m_lastEffortTick[kMaxPlayers] = {};  // when each buddy last grunted pushing
    int m_lastMossCreepTick = 0;             // when moss creeping was last heard
};
