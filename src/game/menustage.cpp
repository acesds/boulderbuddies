/*
 * menustage.cpp - The buddies' idles and little scenes under the menus.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "menustage.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "enemyanim.h"
#include "layout.h"
#include "menucave.h"
#include "playeranim.h"
#include "tileanim.h"
#include "simconstants.h"

namespace {

    constexpr uint64_t kTickMs = 1000 / kTicksPerSecond;  // the idle routine's pace

    // Where each buddy stands between scenes (left edge of the sprite).
    constexpr float kHome[kNumCharacters] = {2 * kTileSize, kLogicalWidth - 3 * kTileSize};

    // The first scene comes this long after the menu opens; then one every so often.
    constexpr uint64_t kFirstSceneMs = 10000;
    constexpr uint64_t kSceneGapMinMs = 15000;
    constexpr uint64_t kSceneGapMaxMs = 25000;
    // Between two idle routines at home, a buddy stands this long.
    constexpr uint64_t kIdleGapMinMs = 4000;
    constexpr uint64_t kIdleGapMaxMs = 9000;
    constexpr uint64_t kIdleApartMs = 1000;  // the two never idle at once, and this far apart at least

    constexpr float kFrameStride = kTileSize / 2.0f;  // walking: a new frame every half cell
    constexpr float kShockHop = 10.0f;                // a jump in shock lifts them this far

    enum class Act : uint8_t {
        Hidden,  // not drawn (off stage)
        Stand,   // buddy: standing; Nibbler: munching on the spot; boulder: lying still
        Walk,    // buddy: walking or running (the pace is the step's); Nibbler: on the move
        Push,    // buddy: pushing
        Strain,  // buddy: pushing, but it won't budge
        Shock,   // buddy: jumping in shock
        Cheer,   // buddy: ta-da
        Crouch,  // buddy: crouching, picking something up (or ducking)
        Reach,   // buddy: reaching out (up, seen from behind)
        Idle,    // buddy: their idle routine, from the start of the step (front view)
        Sparkle, // gem: a sprinkle of stars, appearing or being picked up
    };
    enum class Face : uint8_t { Front, Left, Right, Back, Moving };

    struct Step {
        int ms;   // how long it lasts
        float x;  // where the actor is at its end (it moves there evenly)
        Act act;
        Face face = Face::Moving;  // Moving: the way it goes (right if it stays put)
        float lift = 0.0f;         // how high above the floor it is by the end (the moth)
    };

    enum class Prop : uint8_t { Boulder, Nibbler, Gem, Moth, Drop };

    constexpr float kMothBob = 5.0f;     // the moth bobs up and down this far...
    constexpr float kMothBobMs = 260.0f; // ...this quickly

    // A prop (or several) and what it does in a scene.
    struct Track {
        Prop prop;
        float x;     // where it starts
        float lift;  // how high above the floor it starts
        std::vector<Step> steps;
    };

    struct Scene {
        std::vector<Step> buddies[kNumCharacters];
        std::vector<Track> props;
        bool propBehind = false;  // drawn behind both buddies (else between them)
    };

    // The same scene with the buddies' parts swapped and left and right mirrored:
    // Franka's corner mirrors onto Tilda's, so the parts fit.
    float mirrorX(float x) {
        return kLogicalWidth - kTileSize - x;
    }

    void mirrorSteps(std::vector<Step>& steps) {
        for (Step& step : steps) {
            step.x = mirrorX(step.x);
            if (step.face == Face::Left) {
                step.face = Face::Right;
            } else if (step.face == Face::Right) {
                step.face = Face::Left;
            }
        }
    }

    Scene mirrored(const Scene& scene) {
        Scene mirror = scene;
        std::swap(mirror.buddies[kFranka], mirror.buddies[kTilda]);
        for (std::vector<Step>& steps : mirror.buddies) {
            mirrorSteps(steps);
        }
        for (Track& track : mirror.props) {
            track.x = mirrorX(track.x);
            mirrorSteps(track.steps);
        }
        return mirror;
    }

    // Boulder push. Times in the comments are when a step ends.
    const Scene kBoulderPush = {
        {
            {
                {870, -60, Act::Walk},  // off to fetch something
                {0, -100, Act::Hidden},
                {600, -100, Act::Hidden},
                {4500, 440, Act::Push, Face::Right},  // 5970: here it comes, and sticks
                {1000, 440, Act::Strain, Face::Right},
                {600, 440, Act::Stand, Face::Right},  // a breather
                {1800, 440, Act::Strain, Face::Right},
                {300, 440, Act::Stand, Face::Right},   // 9670: Tilda's there
                {2170, 700, Act::Push, Face::Right},   // 11840: together
                {160, 700, Act::Stand, Face::Right},
                {1300, 700, Act::Cheer, Face::Front},  // 13300
                {3360, kHome[kFranka], Act::Walk},
                {200, kHome[kFranka], Act::Stand, Face::Front},
            },
            {
                {6300, kHome[kTilda], Act::Stand, Face::Front},
                {3070, 400, Act::Walk},  // 9370: over to help (behind the boulder)
                {300, 400, Act::Stand, Face::Right},
                {2170, 660, Act::Push, Face::Right},
                {160, 660, Act::Stand, Face::Right},
                {1300, 660, Act::Cheer, Face::Front},
                {2640, kHome[kTilda], Act::Walk},
                {200, kHome[kTilda], Act::Stand, Face::Front},
            },
        },
        {{Prop::Boulder,
          -56,
          0,
          {
              {1470, -56, Act::Hidden},
              {4500, 484, Act::Stand},
              {3700, 484, Act::Stand},
              {2170, 744, Act::Stand},
              {1160, 1340, Act::Stand},  // 13000: rolling away
              {0, 1340, Act::Hidden},
          }}},
    };

    // Nibbler chase.
    const Scene kNibblerChase = {
        {
            {
                {900, kHome[kFranka], Act::Stand, Face::Front},
                {500, kHome[kFranka], Act::Stand, Face::Left},  // what's that?
                {500, kHome[kFranka], Act::Shock, Face::Front},
                {3110, 1340, Act::Walk},  // 5010: run!
                {2990, -60, Act::Hidden},
                {870, kHome[kFranka], Act::Walk},  // 8870: back from the other side
                {300, kHome[kFranka], Act::Stand, Face::Front},
            },
            {
                {3500, kHome[kTilda], Act::Stand, Face::Front},
                {500, kHome[kTilda], Act::Shock, Face::Front},
                {510, 1340, Act::Walk},  // 4510: run too!
                {3790, -110, Act::Hidden},
                {5670, kHome[kTilda], Act::Walk},  // 13970: the long way home
                {300, kHome[kTilda], Act::Stand, Face::Front},
            },
        },
        {{Prop::Nibbler,
          -60,
          0,
          {
              {900, -10, Act::Walk},    // peeking in
              {1000, -10, Act::Stand},  // 1900
              {5200, 1340, Act::Walk},  // 7100: after them, munching
              {0, 1340, Act::Hidden},
          }}},
    };

    // Gem race: an emerald sparkles into being in the middle. Both see it and race
    // for it; Tilda gets there first, picks it up and cheers, while Franka taps her
    // foot.
    const Scene kGemRace = {
        {
            {
                {1200, kHome[kFranka], Act::Stand, Face::Front},
                {500, kHome[kFranka], Act::Stand, Face::Right},  // ooh!
                {1290, 560, Act::Walk},                          // 2990: just too late
                {610, 560, Act::Stand, Face::Right},
                {1800, 560, Act::Idle, Face::Front},  // 5400: hmph
                {2110, kHome[kFranka], Act::Walk},
                {200, kHome[kFranka], Act::Stand, Face::Front},
            },
            {
                {1200, kHome[kTilda], Act::Stand, Face::Front},
                {500, kHome[kTilda], Act::Stand, Face::Left},
                {1240, 640, Act::Walk},  // 2940: first!
                {600, 640, Act::Crouch, Face::Left},
                {1360, 640, Act::Cheer, Face::Front},  // 4900
                {2250, kHome[kTilda], Act::Walk},
                {200, kHome[kTilda], Act::Stand, Face::Front},
            },
        },
        {{Prop::Gem,
          616,
          0,
          {
              {600, 616, Act::Sparkle},  // appearing
              {2640, 616, Act::Stand},   // 3240: picked up
              {600, 616, Act::Sparkle},
              {0, 616, Act::Hidden},
          }}},
        true,
    };

    // Copycat: Franka strolls to the middle and stops to take in the view. Tilda
    // sneaks round behind her and copies everything she does, a moment later: walk,
    // stop, crouch, ta-da. Franka turns round in the middle of Tilda's ta-da. Caught!
    // They both laugh it off.
    const Scene kCopycat = {
        {
            {
                {1900, 500, Act::Walk},
                {2000, 500, Act::Stand, Face::Right},  // 3900: the view
                {800, 596, Act::Walk},                 // 4700
                {500, 596, Act::Stand, Face::Right},
                {700, 596, Act::Crouch, Face::Right},  // 5900
                {400, 596, Act::Stand, Face::Right},
                {900, 596, Act::Cheer, Face::Front},  // 7200
                {300, 596, Act::Stand, Face::Right},
                {1050, 596, Act::Stand, Face::Left},  // 8550: turned round: caught you!
                {1150, 596, Act::Cheer, Face::Front},
                {2270, kHome[kFranka], Act::Walk},
                {200, kHome[kFranka], Act::Stand, Face::Front},
            },
            {
                {1200, 1340, Act::Walk},  // off to the right...
                {0, -60, Act::Hidden},
                {700, -60, Act::Hidden},
                {2000, 400, Act::Walk},  // 3900: ...and in behind her
                {450, 400, Act::Stand, Face::Right},
                {800, 496, Act::Walk},  // copying, a moment late
                {500, 496, Act::Stand, Face::Right},
                {700, 496, Act::Crouch, Face::Right},
                {400, 496, Act::Stand, Face::Right},
                {900, 496, Act::Cheer, Face::Front},  // 7650: Franka turned at 7500
                {500, 496, Act::Shock, Face::Front},  // caught!
                {400, 496, Act::Stand, Face::Front},  // 8550: who, me?
                {1150, 496, Act::Cheer, Face::Front},
                {2910, kHome[kTilda], Act::Walk},
                {200, kHome[kTilda], Act::Stand, Face::Front},
            },
        },
        {},
    };

    // Moth visit: a moth flutters in from the right, past Tilda, and hovers. She
    // follows it and reaches up after it, just too short. It flits off, and swoops
    // so low over Franka that she ducks.
    constexpr float kMothStartLift = 45.0f;
    const Scene kMothVisit = {
        {
            {
                {1300, kHome[kFranka], Act::Stand, Face::Front},
                {4450, kHome[kFranka], Act::Stand, Face::Right},  // 5750: watching
                {600, kHome[kFranka], Act::Crouch, Face::Front},  // 6350: duck!
                {700, kHome[kFranka], Act::Stand, Face::Left},    // there it goes
                {350, kHome[kFranka], Act::Stand, Face::Front},
            },
            {
                {600, kHome[kTilda], Act::Stand, Face::Front},
                {700, kHome[kTilda], Act::Stand, Face::Right},  // 1300: something's coming
                {300, kHome[kTilda], Act::Stand, Face::Left},   // there it goes
                {1100, 920, Act::Walk},                         // 2700: after it
                {800, 920, Act::Reach, Face::Back},             // 3500: just too short
                {300, 920, Act::Stand, Face::Back},
                {600, 920, Act::Reach, Face::Back},  // 4400: once more, but it's off
                {1600, 920, Act::Stand, Face::Left},
                {1100, kHome[kTilda], Act::Walk},  // 7100
                {300, kHome[kTilda], Act::Stand, Face::Front},
            },
        },
        {{Prop::Moth,
          1340,
          kMothStartLift,
          {
              // It stays low: the controls hint is just above.
              {2600, 900, Act::Walk, Face::Moving, 45},  // in, past Tilda
              {1000, 900, Act::Stand, Face::Left, 45},   // 3600: hovering, out of reach
              {1400, 500, Act::Walk, Face::Moving, 50},  // 5000: away
              {1600, -80, Act::Walk, Face::Moving, 0},   // 6600: swooping over Franka
              {0, -80, Act::Hidden},
          }}},
    };

    // Drip dodge: moss drops form under the moss on the cave walls (see
    // menucave.h), hang a moment and fall. Franka hops aside from one, and back from
    // the next; Tilda runs from one and stops short of another, boxed in between two
    // splashes. Phew: ta-da.
    constexpr float kDropTop = kMenuDropLift;
    constexpr int kDropHangMs = 500;
    constexpr int kDropFallMs = 700;
    constexpr int kSplashMs = 300;
    constexpr int kSplashFrames = 4;

    Track drop(int appearMs, float x) {
        return {Prop::Drop,
                x,
                kDropTop,
                {
                    {appearMs, x, Act::Hidden, Face::Front, kDropTop},
                    {kDropHangMs, x, Act::Stand, Face::Front, kDropTop},
                    {kDropFallMs, x, Act::Walk, Face::Front, 0},
                    {kSplashMs, x, Act::Sparkle, Face::Front, 0},
                    {0, x, Act::Hidden},
                }};
    }

    const Scene kDripDodge = {
        {
            {
                {1300, kHome[kFranka], Act::Stand, Face::Front},
                {300, kHome[kFranka], Act::Stand, Face::Back},  // 1600: what's up there?
                {350, 150, Act::Walk},                          // 1950: out of the way
                {600, 150, Act::Stand, Face::Left},             // 2550: the splash
                {300, 150, Act::Stand, Face::Back},             // 2850: another one!
                {350, kHome[kFranka], Act::Walk},               // 3200: back again
                {2500, kHome[kFranka], Act::Stand, Face::Right},
                {1100, kHome[kFranka], Act::Cheer, Face::Front},  // 6800
                {450, kHome[kFranka], Act::Stand, Face::Front},
            },
            {
                {3900, kHome[kTilda], Act::Stand, Face::Front},
                {300, kHome[kTilda], Act::Stand, Face::Back},  // 4200: uh-oh
                {300, 1040, Act::Walk},                        // 4500: away from it
                {400, 1040, Act::Stand, Face::Left},           // and there's one ahead
                {500, 1040, Act::Shock, Face::Front},          // 5400: splash, splash
                {300, 1040, Act::Stand, Face::Front},
                {1100, 1040, Act::Cheer, Face::Front},  // 6800: phew
                {450, kHome[kTilda], Act::Walk},
                {200, kHome[kTilda], Act::Stand, Face::Front},
            },
        },
        {
            drop(1000, kMenuMossX[0]),  // lands 2200, on Franka's corner
            drop(2300, kMenuMossX[1]),  // lands 3500, where she hopped to
            drop(3600, kMenuMossX[3]),  // lands 4800, on Tilda's corner
            drop(4200, kMenuMossX[2]),  // lands 5400, ahead of her
        },
    };

    const Scene kGemRaceFranka = mirrored(kGemRace);
    const Scene kCopycatFranka = mirrored(kCopycat);

    const Scene* const kScenes[] = {&kBoulderPush, &kNibblerChase,  &kGemRace,   &kGemRaceFranka,
                                    &kCopycat,     &kCopycatFranka, &kMothVisit, &kDripDodge};
    constexpr int kNumScenes = static_cast<int>(SDL_arraysize(kScenes));

    // Where an actor is at ms into its steps.
    struct Pose {
        float x = 0.0f;
        Act act = Act::Stand;
        Face face = Face::Front;
        float lift = 0.0f;
        float travelled = 0.0f;  // how far it has moved so far, for the walk frames
        uint64_t stepMs = 0;     // into the current step
        bool done = false;       // past the last step
    };

    Pose poseAt(const std::vector<Step>& steps, float startX, uint64_t ms, float startLift = 0.0f) {
        Pose pose;
        pose.x = startX;
        pose.lift = startLift;
        uint64_t at = 0;
        for (const Step& step : steps) {
            const float from = pose.x;
            const float fromLift = pose.lift;
            const float distance = std::fabs(step.x - from);
            Face face = step.face;
            if (face == Face::Moving) {
                face = step.x < from ? Face::Left : Face::Right;
            }
            if (ms < at + static_cast<uint64_t>(step.ms)) {
                const float t = static_cast<float>(ms - at) / static_cast<float>(step.ms);
                pose.x = from + (step.x - from) * t;
                pose.lift = fromLift + (step.lift - fromLift) * t;
                pose.travelled += distance * t;
                pose.act = step.act;
                pose.face = face;
                pose.stepMs = ms - at;
                return pose;
            }
            at += static_cast<uint64_t>(step.ms);
            pose.x = step.x;
            pose.lift = step.lift;
            pose.travelled += distance;
            pose.act = step.act;
            pose.face = face;
        }
        pose.done = true;
        return pose;
    }

    uint64_t randomBetween(uint64_t lo, uint64_t hi) {
        return lo + static_cast<uint64_t>(SDL_rand(static_cast<Sint32>(hi - lo + 1)));
    }

    // One prop, at `now` (SDL_GetTicks), `into` its scene.
    void drawTrack(SDL_Renderer* renderer, const Track& track, const Tileset& tiles, const Tileset& enemies,
                   const Tileset& anims, float y, uint64_t now, uint64_t into) {
        const Pose pose = poseAt(track.steps, track.x, into, track.lift);
        if (pose.act == Act::Hidden || pose.done) {
            return;
        }
        const float x = std::floor(pose.x);
        if (track.prop == Prop::Drop) {
            if (!anims.loaded()) {
                return;
            }
            const float top = y - std::floor(pose.lift);
            if (pose.act == Act::Sparkle) {
                const int frame = SDL_min(kSplashFrames - 1, static_cast<int>(pose.stepMs) * kSplashFrames / kSplashMs);
                anims.drawCell(renderer, frame, static_cast<int>(TileAnim::Splash), x, top);
            } else {
                // Hanging: the wobble's second half; falling: its first.
                const int wobble = tileAnimFrame(TileAnim::Drop, 0, 0, now);
                anims.drawCell(renderer, pose.act == Act::Stand ? 4 + wobble : wobble, static_cast<int>(TileAnim::Drop), x,
                               top);
            }
            return;
        }
        if (pose.act == Act::Sparkle) {
            if (anims.loaded()) {
                anims.drawCell(renderer, tileAnimFrame(TileAnim::Sprinkle, 0, 0, now), static_cast<int>(TileAnim::Sprinkle),
                               x, y);
            }
            return;
        }
        if (track.prop == Prop::Gem) {
            tiles.draw(renderer, Sprite::Emerald, x, y);
            float glintX = 0;
            float glintY = 0;
            const int glint = twinkleFrame(0, 0, now);
            if (anims.loaded() && glint >= 0 && twinkleOffset(TileType::Emerald, glintX, glintY)) {
                anims.drawCell(renderer, glint, static_cast<int>(TileAnim::Twinkle), x + glintX, y + glintY);
            }
            return;
        }
        if (track.prop == Prop::Moth) {
            const float bob = std::sin(static_cast<float>(now) / kMothBobMs) * kMothBob;
            const Direction heading = pose.face == Face::Left ? Direction::Left : Direction::Right;
            const SheetCell cell = enemyFrame(TileType::Flutter, true, heading, now);
            enemies.drawCell(renderer, cell.column, cell.row, x, y - std::floor(pose.lift + bob), cell.flip, cell.angle);
            return;
        }
        if (track.prop == Prop::Boulder) {
            // Rolling: turned by how far it has gone, as a wheel of the cell's size would be.
            const double angle = pose.travelled / (kTileSize / 2.0f) * 180.0 / SDL_PI_D;
            tiles.draw(renderer, Sprite::Boulder, x, y, angle);
        } else {
            const SheetCell cell = enemyFrame(TileType::Nibbler, pose.act == Act::Walk, Direction::Right, now);
            enemies.drawCell(renderer, cell.column, cell.row, x, y, cell.flip, cell.angle);
        }
    }

}  // namespace

void MenuStage::reset(uint64_t ms) {
    m_now = ms;
    m_scene = -1;
    m_nextScene = ms + kFirstSceneMs;
    for (int c = 0; c < kNumCharacters; c++) {
        m_idleStart[c] = 0;
        m_nextIdle[c] = ms + randomBetween(kIdleGapMinMs / 2, kIdleGapMaxMs);
    }
}

void MenuStage::update(uint64_t ms) {
    m_now = ms;
    if (m_scene >= 0) {
        const Scene& scene = *kScenes[m_scene];
        const uint64_t into = ms - m_sceneStart;
        bool done = true;
        for (const Track& track : scene.props) {
            done &= poseAt(track.steps, track.x, into, track.lift).done;
        }
        for (int c = 0; c < kNumCharacters; c++) {
            done &= poseAt(scene.buddies[c], kHome[c], into).done;
        }
        if (!done) {
            return;
        }
        m_scene = -1;
        m_nextScene = ms + randomBetween(kSceneGapMinMs, kSceneGapMaxMs);
        for (int c = 0; c < kNumCharacters; c++) {
            m_nextIdle[c] = ms + randomBetween(kIdleGapMinMs, kIdleGapMaxMs);
        }
        return;
    }

    for (int c = 0; c < kNumCharacters; c++) {
        const uint64_t routineMs = static_cast<uint64_t>(idleRoutineTicks(static_cast<Character>(c))) * kTickMs;
        if (ms < m_nextIdle[c]) {
            continue;
        }
        // Never both at once: if the other one is at it, wait until a little after.
        const int other = 1 - c;
        const uint64_t otherEnd =
            m_idleStart[other] + static_cast<uint64_t>(idleRoutineTicks(static_cast<Character>(other))) * kTickMs;
        if (m_idleStart[other] != 0 && ms < otherEnd + kIdleApartMs) {
            m_nextIdle[c] = otherEnd + randomBetween(kIdleApartMs, 3 * kIdleApartMs);
            continue;
        }
        m_idleStart[c] = ms;
        m_nextIdle[c] = ms + routineMs + randomBetween(kIdleGapMinMs, kIdleGapMaxMs);
    }

    // A scene waits for both buddies to finish their idles.
    if (ms >= m_nextScene) {
        for (int c = 0; c < kNumCharacters; c++) {
            const uint64_t routineMs = static_cast<uint64_t>(idleRoutineTicks(static_cast<Character>(c))) * kTickMs;
            if (m_idleStart[c] != 0 && ms < m_idleStart[c] + routineMs) {
                return;
            }
        }
        // A shuffled deck: every scene once before any comes again, and never the
        // same one twice in a row.
        if (m_deckPos >= m_deck.size()) {
            m_deck.resize(kNumScenes);
            for (int i = 0; i < kNumScenes; i++) {
                m_deck[i] = i;
            }
            for (int i = kNumScenes - 1; i > 0; i--) {
                std::swap(m_deck[i], m_deck[SDL_rand(i + 1)]);
            }
            if (m_deck.front() == m_lastScene) {
                std::swap(m_deck.front(), m_deck.back());
            }
            m_deckPos = 0;
        }
        m_scene = m_deck[m_deckPos++];
        m_lastScene = m_scene;
        m_sceneStart = ms;
    }
}

void MenuStage::draw(SDL_Renderer* renderer, const Tileset& tiles, const Tileset& players, const Tileset& enemies,
                     const Tileset& anims, float floorY) const {
    const float y = floorY - kTileSize;
    // Tilda behind, the prop, Franka in front: Tilda passes behind the boulder. A
    // gem lies behind both, so a buddy picking it up is in front of it.
    const bool propBehind = m_scene >= 0 && kScenes[m_scene]->propBehind;
    if (propBehind) {
        drawProp(renderer, tiles, enemies, anims, y);
    }
    drawBuddy(renderer, players, kTilda, y);
    if (!propBehind) {
        drawProp(renderer, tiles, enemies, anims, y);
    }
    drawBuddy(renderer, players, kFranka, y);
}

void MenuStage::drawBuddy(SDL_Renderer* renderer, const Tileset& players, Character character, float y) const {
    Pose pose;
    pose.x = kHome[character];
    if (m_scene >= 0) {
        pose = poseAt(kScenes[m_scene]->buddies[character], kHome[character], m_now - m_sceneStart);
    }
    if (pose.act == Act::Hidden) {
        return;
    }

    PlayerView view = PlayerView::Front;
    if (pose.face == Face::Back) {
        view = PlayerView::Back;
    } else if (pose.face == Face::Left || pose.face == Face::Right) {
        view = PlayerView::Side;
    }
    const int frontRow = static_cast<int>(character) * kPlayerViews;
    int row = frontRow + static_cast<int>(view);
    int column = kStandColumn;
    float lift = 0.0f;
    const int stride = static_cast<int>(pose.travelled / kFrameStride);
    switch (pose.act) {
        case Act::Stand:
            if (m_scene < 0 && m_idleStart[character] != 0 && m_now >= m_idleStart[character]) {
                column = idleRoutineColumn(character, static_cast<int>((m_now - m_idleStart[character]) / kTickMs));
            }
            break;
        case Act::Walk:
            column = kWalkColumn + stride % kWalkFrames;
            break;
        case Act::Push:
            column = kPushColumn + stride % 2;
            break;
        case Act::Strain:
            column = kStrainColumn;
            break;
        case Act::Shock:
            row = frontRow;
            column = kShockColumn;
            lift = std::sin(static_cast<float>(pose.stepMs) / 500.0f * SDL_PI_F) * kShockHop;
            break;
        case Act::Cheer:
            row = frontRow;
            column = kCheerColumn;
            break;
        case Act::Crouch:
            column = kCrouchColumn;
            break;
        case Act::Reach:
            column = kReachColumn;
            break;
        case Act::Idle:
            row = frontRow;
            column = idleRoutineColumn(character, static_cast<int>(pose.stepMs / kTickMs));
            break;
        case Act::Hidden:
        case Act::Sparkle:
            break;
    }
    if (!players.loaded()) {
        return;
    }
    players.drawCell(renderer, column, row, std::floor(pose.x), y - std::floor(lift), pose.face == Face::Left);
}

void MenuStage::drawProp(SDL_Renderer* renderer, const Tileset& tiles, const Tileset& enemies, const Tileset& anims,
                         float y) const {
    if (m_scene < 0) {
        return;
    }
    for (const Track& track : kScenes[m_scene]->props) {
        drawTrack(renderer, track, tiles, enemies, anims, y, m_now, m_now - m_sceneStart);
    }
}
