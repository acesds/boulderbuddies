/*
 * inputmanager.h - Turns joysticks and keyboard into one PlayerInput per player.
 *
 * Built for classic digital joysticks (Competition Pro USB) through SDL's raw Joystick
 * API: four directions from axes or a hat, and any button counts as "action". Each
 * player always has a keyboard layout too; keyboard and joystick are merged, so either
 * works at any time.
 *
 * Joysticks are assigned to players in the order they are plugged in (hot-plugging
 * included). Remapping comes with the options menu.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <SDL3/SDL.h>
#include "playerinput.h"
#include "simconstants.h"

// One frame of menu navigation. Each flag is a single "event": a fresh press, or an
// auto-repeat while a direction is held.
struct MenuInput {
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool select = false;
    bool back = false;
};

struct KeyboardLayout {
    SDL_Scancode up;
    SDL_Scancode down;
    SDL_Scancode left;
    SDL_Scancode right;
    SDL_Scancode action;
};

class InputManager {
 public:
    // Opens every joystick that is already connected.
    void init();
    void shutdown();

    // Handles joystick hot-plugging; pass every SDL event through here.
    void handleEvent(const SDL_Event& event);

    // Samples all devices. Call once per rendered frame.
    void update();

    // What the player is pressing right now.
    PlayerInput getPlayerInput(int player) const;

    // The input for one simulation tick: what is held right now, plus anything newly
    // pressed since the last call. Call once per tick. A tap shorter than a tick is
    // never lost, and a tap that spans a tick boundary still counts only once.
    PlayerInput takeTickInput(int player);

    // Menu navigation for this frame, from both players' controls plus Enter/Space
    // (select) and Esc/Backspace (back). Call once per frame, after update().
    MenuInput takeMenuInput();

    // The same from the joysticks alone, for screens where the keyboard types. Call it every
    // frame too, or a button that's still down counts as pressed again.
    MenuInput takeJoystickMenuInput();

    // What takeMenuInput() last found held down, Enter/Space counting as the action.
    PlayerInput menuHeld() const;

    // Name of the joystick assigned to the player, or nullptr if there is none.
    const char* joystickName(int player) const;

 private:
    struct Slot {
        SDL_Joystick* joystick = nullptr;
        SDL_JoystickID joystickId = 0;
        PlayerInput current;  // state sampled by the latest update()
        PlayerInput stick;    // the joystick's part of it
        PlayerInput pressed;  // buttons that went down since the last takeTickInput()
    };

    enum MenuButton { kMenuUp, kMenuDown, kMenuLeft, kMenuRight, kMenuSelect, kMenuBack, kNumMenuButtons };

    // Which buttons are held, and when the directions repeat next (SDL_GetTicks() time).
    struct MenuButtons {
        bool held[kNumMenuButtons] = {};
        Uint64 repeatAt[kNumMenuButtons] = {};

        MenuInput take(const bool (&down)[kNumMenuButtons]);
    };

    void openJoystick(SDL_JoystickID id);
    void closeJoystick(SDL_JoystickID id);

    Slot m_slots[kMaxPlayers];
    MenuButtons m_menu;
    MenuButtons m_joystickMenu;
};
