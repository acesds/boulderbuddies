/*
 * sounds.cpp - Loading and playing the sound effects.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "sounds.h"

#include <cstdio>
#include <SDL3/SDL.h>

namespace {
    struct SoundFile {
        const char* name;  // in assets/sfx, without .wav
        int variants;      // more than 1: name_1.wav, name_2.wav, ...
        int spread = 0;    // played up to this many percent higher or lower, at random,
                           // so sounds that repeat a lot don't sound the same each time
    };

    // In the order of enum class Sound.
    constexpr SoundFile kSoundFiles[] = {
        {"emerald_land", 1},
        {"diamond_land", 1},
        {"boulder_land", 3, 4},
        {"nut_land", 1},
        {"nut_crack", 1},
        {"explosion", 1},
        {"glimmerbug_burst", 1},
        {"crumble", 1},
        {"ghost_reveal", 1},
        {"sink", 1},
        {"goo_swallow", 1},
        {"prism_transform", 1},
        {"moss_drip", 1},
        {"moss_splash", 1},
        {"moss_harden_gems", 1},
        {"moss_harden_stone", 1},
        {"moss_creep", 3, 6},
        {"collect_emerald", 1},
        {"collect_diamond", 1},
        {"collect_key", 1},
        {"collect_dynamite", 1},
        {"step", 3, 8},
        {"dig", 4, 8},
        {"push", 1, 5},
        {"leash_bump", 1},
        {"dynamite_place", 1},
        {"lantern_light", 1},
        {"lantern_out", 1},
        {"death_poof", 1},
        {"exit_enter", 1},
        {"glimmerbug_patter", 3, 6},
        {"nibbler_yam", 4, 3},
        {"nibbler_eat", 1},
        {"diamond_smash", 1},
        {"dig_walk", 6, 10},
        {"termite_walk", 3, 6},
        {"flutter_flap", 3, 6},
        {"door_open", 1},
        {"exit_open", 1},
        {"level_complete", 1},
        {"level_failed", 1},
        {"clock_tick", 1},
        {"time_up", 1},
        {"menu_move", 1, 2},
        {"menu_select", 1},
        {"menu_back", 1},
        {"pause", 1},
        {"dwarf_grumble", 1, 3},
        {"dwarf_robbed", 1, 4},
        {"dwarf_hey", 1, 3},
        {"dwarf_charge", 1, 3},
        {"dwarf_ha", 1, 4},
        {"dwarf_gulp", 1, 5},
        {"dwarf_ahh", 1, 3},
        {"dwarf_hiccup", 1, 8},
        {"dwarf_strike", 2, 4},
        {"dwarf_death", 1},
        {"dwarf_snore", 1},
        {"dwarf_pat", 1, 5},
        {"chest_fill", 1, 4},
        {"chest_empty", 1},
        {"collect_opal", 1},
        {"nut_knock", 1},
        {"nut_open", 1},
        {"franka_oops", 1},
        {"tilda_oops", 1},
        {"franka_cheer", 1},
        {"tilda_cheer", 1},
        {"franka_hmph", 1},
        {"tilda_hmph", 1},
        {"franka_effort", 1},
        {"tilda_effort", 1},
    };
    static_assert(sizeof(kSoundFiles) / sizeof(kSoundFiles[0]) == static_cast<int>(Sound::Count));

    // In the order of enum class Loop.
    constexpr const char* kLoopFiles[] = {
        "assets/sfx/fuse_loop.wav",
    };
    static_assert(sizeof(kLoopFiles) / sizeof(kLoopFiles[0]) == static_cast<int>(Loop::Count));
    static_assert(static_cast<int>(Loop::Count) <= Audio::kLoopSlots);
}

void Sounds::load(Audio& audio) {
    m_audio = &audio;
    for (int i = 0; i < static_cast<int>(Sound::Count); i++) {
        const SoundFile& file = kSoundFiles[i];
        m_variants[i] = SDL_min(file.variants, kMaxVariants);
        for (int v = 0; v < m_variants[i]; v++) {
            char path[128];
            if (file.variants > 1) {
                snprintf(path, sizeof(path), "assets/sfx/%s_%d.wav", file.name, v + 1);
            } else {
                snprintf(path, sizeof(path), "assets/sfx/%s.wav", file.name);
            }
            m_ids[i][v] = audio.loadSound(path);
        }
    }
    for (int i = 0; i < static_cast<int>(Loop::Count); i++) {
        m_loopIds[i] = audio.loadSound(kLoopFiles[i]);
    }
}

void Sounds::setLoop(Loop loop, bool on) const {
    if (!m_audio) {
        return;
    }
    const int slot = static_cast<int>(loop);
    if (on) {
        m_audio->playLoop(slot, m_loopIds[slot]);
    } else {
        m_audio->stopLoop(slot);
    }
}

void Sounds::stopLoops() const {
    for (int i = 0; i < static_cast<int>(Loop::Count); i++) {
        setLoop(static_cast<Loop>(i), false);
    }
}

void Sounds::play(Sound sound) const {
    const int i = static_cast<int>(sound);
    if (m_audio && m_variants[i] > 0) {
        // Presentation only, so not the simulation's seeded random numbers.
        // A different variant from last time, so a long tunnel doesn't stutter the
        // same sound twice in a row.
        int v = SDL_rand(m_variants[i]);
        if (m_variants[i] > 1 && v == m_last[i]) {
            v = (v + 1 + SDL_rand(m_variants[i] - 1)) % m_variants[i];
        }
        m_last[i] = v;
        const int spread = kSoundFiles[i].spread;
        const float ratio = 1.0f + static_cast<float>(SDL_rand(2 * spread + 1) - spread) / 100.0f;
        m_audio->playSound(m_ids[i][v], ratio);
    }
}
