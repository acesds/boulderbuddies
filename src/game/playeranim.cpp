/*
 * playeranim.cpp - Facing and poses for the buddies.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "playeranim.h"

#include <SDL3/SDL.h>
#include <cstdlib>

#include "simconstants.h"

namespace {

    // Standing still this long starts the idle routine; between two runs of it, the
    // buddy stands this long.
    constexpr int kIdleDelayTicks = 6 * kTicksPerSecond;
    constexpr int kIdlePauseTicks = 4 * kTicksPerSecond;

    // The idle routines, one pose per tick: an offset from kIdleColumn, or -1 for plain
    // standing. Franka: fists on hips (0), tapping her foot (1), flicking her ponytail
    // (2), blinking (3). Tilda: up on her toes (0), landing (1), stretching with a big
    // yawn (2), a sleepy blink (3).
    constexpr int kFrankaIdle[] = {0, 0, 1, 0, 1, 0, 1, 0, 1, 0, 0, 3, 0, 0, 2, 2, 2, 2, 0, 0, 0};
    constexpr int kTildaIdle[] = {0, 1, 0, 1, 0, 1, -1, -1, 2, 2, 2, 2, 2, 2, 2, 3, -1, 3, 3, -1, -1};

    template <size_t N>
    int idleOffset(const int (&routine)[N], int tick) {
        const int at = tick % static_cast<int>(N + kIdlePauseTicks);
        return at < static_cast<int>(N) ? routine[at] : -1;
    }

}  // namespace

int idleRoutineTicks(Character character) {
    return character == kFranka ? static_cast<int>(SDL_arraysize(kFrankaIdle))
                                : static_cast<int>(SDL_arraysize(kTildaIdle));
}

int idleRoutineColumn(Character character, int tick) {
    if (tick < 0 || tick >= idleRoutineTicks(character)) {
        return kStandColumn;
    }
    const int offset = character == kFranka ? kFrankaIdle[tick] : kTildaIdle[tick];
    return offset >= 0 ? kIdleColumn + offset : kStandColumn;
}

void PlayerAnim::reset() {
    m_facing = Direction::Down;
    m_pose = Pose::Stand;
    m_steps = 0;
    m_stillTicks = 0;
    m_shockTicks = 0;
}

void PlayerAnim::update(const PlayerState& player, int index, const std::vector<Event>& events,
                        const PlayerInput& input) {
    m_shockTicks = SDL_max(0, m_shockTicks - 1);
    for (const Event& event : events) {
        if (event.player == index && event.type == EventType::PlayerDied) {
            reset();
            m_shockTicks = kShockTicks;
        }
    }

    m_pose = Pose::Stand;
    // A buddy who went into the exit this tick still walks in (the play screen
    // draws them going in and fading out).
    const bool wentIn = player.status == PlayerStatus::Exited &&
                        (player.pos.x != player.prevPos.x || player.pos.y != player.prevPos.y);
    if (!player.alive() && !wentIn) {
        m_stillTicks = 0;
        return;
    }

    bool pushed = false;
    bool placedDynamite = false;
    for (const Event& event : events) {
        if (event.player == index) {
            pushed |= event.type == EventType::Pushed;
            placedDynamite |= event.type == EventType::DynamitePlaced;
        }
    }

    // Through a door a buddy moves two cells in one go, then stands a tick in the
    // sim while they're drawn walking the rest of the way.
    GridPos moved = {player.pos.x - player.prevPos.x, player.pos.y - player.prevPos.y};
    if (player.doorTicks == 1) {
        moved = player.doorDir;
    }
    if ((moved.x != 0) != (moved.y != 0)) {
        face(moved);
        m_pose = pushed ? Pose::Push : Pose::Walk;
        m_steps++;
    } else if (player.reach.x != 0 || player.reach.y != 0) {
        face(player.reach);
        m_pose = pushed ? Pose::Shove : Pose::Reach;
    } else if (player.strain.x != 0) {
        face(player.strain);
        m_pose = Pose::Strain;
    } else if (placedDynamite) {
        m_pose = Pose::Crouch;
    } else if (player.bump.x != 0 || player.bump.y != 0) {
        face(player.bump);  // turned towards a move the leash blocked
        m_stillTicks = 0;
        return;
    } else if (player.blockedBy.x != 0 || player.blockedBy.y != 0) {
        face(player.blockedBy);  // just stands before the dwarf
        m_stillTicks = 0;
        return;
    }

    const bool pressing = input.up || input.down || input.left || input.right || input.action;
    if (m_pose != Pose::Stand) {
        m_stillTicks = 0;
    } else if (pressing) {
        m_stillTicks = 0;  // trying to go somewhere, if only into a wall
    } else if (++m_stillTicks == kIdleDelayTicks) {
        m_facing = Direction::Down;  // idling, they turn to face the camera
    }
}

void PlayerAnim::face(GridPos direction) {
    if (direction.x > 0) {
        m_facing = Direction::Right;
    } else if (direction.x < 0) {
        m_facing = Direction::Left;
    } else if (direction.y > 0) {
        m_facing = Direction::Down;
    } else if (direction.y < 0) {
        m_facing = Direction::Up;
    }
}

SheetCell PlayerAnim::frame(Character character, float alpha) const {
    if (m_shockTicks > 0) {
        SheetCell cell;
        cell.row = static_cast<int>(character) * kPlayerViews + static_cast<int>(PlayerView::Front);
        cell.column = kShockColumn;
        return cell;
    }

    PlayerView view = PlayerView::Front;
    if (m_facing == Direction::Up) {
        view = PlayerView::Back;
    } else if (m_facing == Direction::Left || m_facing == Direction::Right) {
        view = PlayerView::Side;
    }

    SheetCell cell;
    cell.row = static_cast<int>(character) * kPlayerViews + static_cast<int>(view);
    cell.flip = m_facing == Direction::Left;

    // Moves show one frame for the first half of the slide and the next for the second.
    const int half = alpha >= 0.5f ? 1 : 0;
    switch (m_pose) {
        case Pose::Stand:
            cell.column = kStandColumn;
            if (m_stillTicks >= kIdleDelayTicks) {
                const int tick = m_stillTicks - kIdleDelayTicks;
                const int offset = character == kFranka ? idleOffset(kFrankaIdle, tick) : idleOffset(kTildaIdle, tick);
                if (offset >= 0) {
                    cell.column = kIdleColumn + offset;
                }
            }
            break;
        case Pose::Walk:
            // Cell n of the walk shows frames 2n and 2n + 1.
            cell.column = kWalkColumn + ((m_steps - 1) * 2 + half) % kWalkFrames;
            break;
        case Pose::Push:
            cell.column = kPushColumn + half;  // braced, then stepping after the boulder
            break;
        case Pose::Shove:
            cell.column = kPushColumn;
            break;
        case Pose::Reach:
            cell.column = kReachColumn;
            break;
        case Pose::Crouch:
            cell.column = kCrouchColumn;
            break;
        case Pose::Strain:
            cell.column = kStrainColumn;
            break;
    }
    return cell;
}
