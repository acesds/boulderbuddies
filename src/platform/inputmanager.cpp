/*
 * inputmanager.cpp - Joystick and keyboard input.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "inputmanager.h"

namespace {
    // Default layouts from the design doc: Player 1 on WASD + left Shift, Player 2 on
    // the arrows + right Shift, so two people fit side by side at one keyboard.
    constexpr KeyboardLayout kDefaultLayouts[kMaxPlayers] = {
        {SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_D, SDL_SCANCODE_LSHIFT},
        {SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT, SDL_SCANCODE_RSHIFT},
    };

    // Digital sticks report full deflection, but some USB adapters report analog
    // values; half deflection is a safe cut-off for both.
    constexpr Sint16 kAxisThreshold = 16384;

    PlayerInput readKeyboard(const bool* keys, const KeyboardLayout& layout) {
        PlayerInput input;
        input.up = keys[layout.up];
        input.down = keys[layout.down];
        input.left = keys[layout.left];
        input.right = keys[layout.right];
        input.action = keys[layout.action];
        return input;
    }

    PlayerInput readJoystick(SDL_Joystick* joystick) {
        PlayerInput input;

        if (SDL_GetNumJoystickAxes(joystick) >= 2) {
            const Sint16 x = SDL_GetJoystickAxis(joystick, 0);
            const Sint16 y = SDL_GetJoystickAxis(joystick, 1);
            input.left = x <= -kAxisThreshold;
            input.right = x >= kAxisThreshold;
            input.up = y <= -kAxisThreshold;
            input.down = y >= kAxisThreshold;
        }

        if (SDL_GetNumJoystickHats(joystick) >= 1) {
            const Uint8 hat = SDL_GetJoystickHat(joystick, 0);
            input.up = input.up || (hat & SDL_HAT_UP) != 0;
            input.down = input.down || (hat & SDL_HAT_DOWN) != 0;
            input.left = input.left || (hat & SDL_HAT_LEFT) != 0;
            input.right = input.right || (hat & SDL_HAT_RIGHT) != 0;
        }

        // The Competition Pro has two fire buttons (plus autofire variants); all mean "action".
        const int numButtons = SDL_GetNumJoystickButtons(joystick);
        for (int i = 0; i < numButtons && !input.action; i++) {
            input.action = SDL_GetJoystickButton(joystick, i);
        }

        return input;
    }

    // Menu auto-repeat for held directions, like keyboard key repeat.
    constexpr Uint64 kMenuRepeatDelayMs = 400;
    constexpr Uint64 kMenuRepeatIntervalMs = 120;

    // Buttons that are down now but were up before.
    PlayerInput newlyPressed(const PlayerInput& now, const PlayerInput& before) {
        return {now.up && !before.up, now.down && !before.down, now.left && !before.left, now.right && !before.right,
                now.action && !before.action};
    }
}

void InputManager::init() {
    int count = 0;
    SDL_JoystickID* ids = SDL_GetJoysticks(&count);
    if (ids) {
        for (int i = 0; i < count; i++) {
            openJoystick(ids[i]);
        }
        SDL_free(ids);
    }
}

void InputManager::shutdown() {
    for (Slot& slot : m_slots) {
        if (slot.joystick) {
            SDL_CloseJoystick(slot.joystick);
        }
        slot = {};
    }
}

void InputManager::handleEvent(const SDL_Event& event) {
    if (event.type == SDL_EVENT_JOYSTICK_ADDED) {
        openJoystick(event.jdevice.which);
    } else if (event.type == SDL_EVENT_JOYSTICK_REMOVED) {
        closeJoystick(event.jdevice.which);
    }
}

void InputManager::update() {
    const bool* keys = SDL_GetKeyboardState(nullptr);

    for (int player = 0; player < kMaxPlayers; player++) {
        Slot& slot = m_slots[player];
        PlayerInput now = readKeyboard(keys, kDefaultLayouts[player]);
        slot.stick = slot.joystick ? readJoystick(slot.joystick) : PlayerInput{};
        now |= slot.stick;

        slot.pressed |= newlyPressed(now, slot.current);
        slot.current = now;
    }
}

PlayerInput InputManager::getPlayerInput(int player) const {
    return m_slots[player].current;
}

PlayerInput InputManager::takeTickInput(int player) {
    Slot& slot = m_slots[player];
    const PlayerInput input = slot.current | slot.pressed;

    // Only presses count as new events, never "still held": a key held across this
    // tick and released before the next one must not move the player a second time.
    slot.pressed = {};
    return input;
}

MenuInput InputManager::takeMenuInput() {
    const bool* keys = SDL_GetKeyboardState(nullptr);
    const bool alt = (SDL_GetModState() & SDL_KMOD_ALT) != 0;

    PlayerInput players;
    for (const Slot& slot : m_slots) {
        players |= slot.current;
    }

    bool down[kNumMenuButtons];
    down[kMenuUp] = players.up;
    down[kMenuDown] = players.down;
    down[kMenuLeft] = players.left;
    down[kMenuRight] = players.right;
    // Alt+Enter is the fullscreen shortcut, so it must not also pick a menu item.
    down[kMenuSelect] = players.action || keys[SDL_SCANCODE_SPACE] ||
                        (!alt && (keys[SDL_SCANCODE_RETURN] || keys[SDL_SCANCODE_KP_ENTER]));
    down[kMenuBack] = keys[SDL_SCANCODE_ESCAPE] || keys[SDL_SCANCODE_BACKSPACE];
    return m_menu.take(down);
}

MenuInput InputManager::takeJoystickMenuInput() {
    PlayerInput sticks;
    for (const Slot& slot : m_slots) {
        sticks |= slot.stick;
    }
    const bool down[kNumMenuButtons] = {sticks.up, sticks.down, sticks.left, sticks.right, sticks.action, false};
    return m_joystickMenu.take(down);
}

MenuInput InputManager::MenuButtons::take(const bool (&down)[kNumMenuButtons]) {
    const Uint64 now = SDL_GetTicks();
    bool fired[kNumMenuButtons] = {};
    for (int button = 0; button < kNumMenuButtons; button++) {
        const bool repeats = button <= kMenuRight;
        if (down[button] && !held[button]) {
            fired[button] = true;
            repeatAt[button] = now + kMenuRepeatDelayMs;
        } else if (down[button] && repeats && now >= repeatAt[button]) {
            fired[button] = true;
            repeatAt[button] = now + kMenuRepeatIntervalMs;
        }
        held[button] = down[button];
    }

    MenuInput input;
    input.up = fired[kMenuUp];
    input.down = fired[kMenuDown];
    input.left = fired[kMenuLeft];
    input.right = fired[kMenuRight];
    input.select = fired[kMenuSelect];
    input.back = fired[kMenuBack];
    return input;
}

PlayerInput InputManager::menuHeld() const {
    PlayerInput held;
    held.up = m_menu.held[kMenuUp];
    held.down = m_menu.held[kMenuDown];
    held.left = m_menu.held[kMenuLeft];
    held.right = m_menu.held[kMenuRight];
    held.action = m_menu.held[kMenuSelect];
    return held;
}

const char* InputManager::joystickName(int player) const {
    const Slot& slot = m_slots[player];
    return slot.joystick ? SDL_GetJoystickName(slot.joystick) : nullptr;
}

void InputManager::openJoystick(SDL_JoystickID id) {
    // SDL also sends an "added" event for joysticks that init() already opened.
    for (const Slot& slot : m_slots) {
        if (slot.joystick && slot.joystickId == id) {
            return;
        }
    }

    for (Slot& slot : m_slots) {
        if (!slot.joystick) {
            slot.joystick = SDL_OpenJoystick(id);
            if (!slot.joystick) {
                SDL_Log("Cannot open joystick %u: %s", static_cast<unsigned>(id), SDL_GetError());
                return;
            }

            slot.joystickId = id;
            SDL_Log("Joystick '%s' connected", SDL_GetJoystickName(slot.joystick));
            return;
        }
    }

    // Both players already have a joystick; a third one is simply ignored.
}

void InputManager::closeJoystick(SDL_JoystickID id) {
    for (Slot& slot : m_slots) {
        if (slot.joystick && slot.joystickId == id) {
            SDL_Log("Joystick '%s' disconnected", SDL_GetJoystickName(slot.joystick));
            SDL_CloseJoystick(slot.joystick);
            slot.joystick = nullptr;
            slot.joystickId = 0;
            return;
        }
    }
}
