/*
 * sounds.h - The game's sound effects: which ones there are and their files
 * (assets/sfx, see docs/sound-effects.md).
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include "audio.h"

enum class Sound {
    EmeraldLand,
    DiamondLand,
    BoulderLand,
    NutLand,
    NutCrack,
    Explosion,
    GlimmerbugBurst,
    Crumble,
    GhostReveal,
    Sink,
    GooSwallow,
    PrismTransform,
    MossDrip,
    MossSplash,
    MossHardenGems,
    MossHardenStone,
    MossCreep,
    CollectEmerald,
    CollectDiamond,
    CollectKey,
    CollectDynamite,
    Step,
    Dig,
    Push,
    LeashBump,
    DynamitePlace,
    LanternLight,
    LanternOut,
    DeathPoof,
    ExitEnter,
    GlimmerbugPatter,
    NibblerYam,
    NibblerEat,
    DiamondSmash,
    DigWalk,
    TermiteWalk,
    FlutterFlap,
    DoorOpen,
    ExitOpen,
    LevelComplete,
    LevelFailed,
    ClockTick,
    TimeUp,
    MenuMove,
    MenuSelect,
    MenuBack,
    Pause,
    DwarfGrumble,
    DwarfRobbed,
    DwarfHey,
    DwarfCharge,
    DwarfHa,
    DwarfGulp,
    DwarfAhh,
    DwarfHiccup,
    DwarfStrike,
    DwarfDeath,
    DwarfSnore,
    DwarfPat,
    ChestFill,
    ChestEmpty,
    CollectOpal,
    NutKnock,
    NutOpen,
    // The buddies' voices: each Franka sound is followed by Tilda's (see
    // PlayScreen's voice()), in the order of enum Character.
    FrankaOops,
    TildaOops,
    FrankaCheer,
    TildaCheer,
    FrankaHmph,
    TildaHmph,
    FrankaEffort,
    TildaEffort,
    Count,
};

// Sounds that loop while something lasts.
enum class Loop {
    Fuse,  // lit dynamite on screen
    Count,
};

class Sounds {
 public:
    // Loads every sound. One that is missing stays silent.
    void load(Audio& audio);

    // Plays the sound; one with variants plays one of them at random, and the ones
    // that repeat a lot vary a little in pitch.
    void play(Sound sound) const;

    // Starts or stops a loop; calling it again with the same state changes nothing.
    void setLoop(Loop loop, bool on) const;
    void stopLoops() const;

    static constexpr int kMaxVariants = 6;

 private:
    Audio* m_audio = nullptr;
    int m_ids[static_cast<int>(Sound::Count)][kMaxVariants] = {};
    int m_variants[static_cast<int>(Sound::Count)] = {};
    mutable int m_last[static_cast<int>(Sound::Count)] = {};  // the variant played last
    int m_loopIds[static_cast<int>(Loop::Count)] = {};
};
