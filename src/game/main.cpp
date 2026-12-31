/*
 * main.cpp - Boulder Buddies entry point.
 *
 * Command line:
 *   --nocracktro   skips the fake Amiga cracktro (cracktro.h) and starts in the main menu
 *   --levels <folder>   plays the level packs in that folder instead of assets/levels,
 *                       and lets the level editor change them; for working on the game's
 *                       own levels (run.bat --edit)
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include "app.h"

namespace {
    constexpr int kExitOk = 0;
    constexpr int kExitError = 1;
}

int main(int argc, char** argv) {
    SDL_SetAppMetadata("Boulder Buddies", BB_VERSION, "de.boulderbuddies.game");

    bool showCracktro = true;
    const char* levelFolder = nullptr;
    for (int i = 1; i < argc; ++i) {
        if (SDL_strcmp(argv[i], "--nocracktro") == 0) {
            showCracktro = false;
        } else if (SDL_strcmp(argv[i], "--levels") == 0 && i + 1 < argc) {
            levelFolder = argv[++i];
        } else {
            SDL_Log("Unknown option '%s'", argv[i]);
        }
    }

    App app;
    if (!app.init(showCracktro, levelFolder)) {
        app.shutdown();
        return kExitError;
    }

    bool running = true;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            running = app.handleEvent(event) && running;
        }

        if (running) {
            running = app.frame();
        }
    }

    app.shutdown();
    return kExitOk;
}
