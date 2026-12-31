/*
 * audio.h - Music and sound playback on top of SDL3_mixer.
 *
 * Audio is optional: if no audio device can be opened, init() logs why, and every
 * other call quietly does nothing, so the game still runs, just silently.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#pragma once

#include <SDL3_mixer/SDL_mixer.h>
#include <vector>

class Audio {
 public:
    // Opens the default playback device. Returns false (and stays silent) on failure.
    bool init();
    void shutdown();

    // Loops the music file at path (relative to the game folder). Does nothing if that
    // track is already playing, so screens can call it every time they open. A new
    // track fades in over fadeInMs milliseconds.
    void playMusic(const char* path, int fadeInMs = 0);

    // Fades the music out over fadeMs milliseconds.
    void stopMusic(int fadeMs);

    // Loads a short sound effect (relative to the game folder), decoded into memory.
    // Returns its id for playSound(), or -1 if it can't be loaded (it then stays
    // silent).
    int loadSound(const char* path);

    // Plays a sound loaded with loadSound(), over whatever else is playing, sped up or
    // slowed down by ratio (which also raises or lowers its pitch). Up to
    // kSoundTracks sounds play at once; past that, the oldest one is cut off.
    void playSound(int id, float ratio = 1.0f);

    // Loops a sound loaded with loadSound() in one of kLoopSlots slots, e.g. a burning
    // fuse while it burns. Does nothing if that sound already loops there.
    void playLoop(int slot, int id);
    // Stops the loop in that slot, fading it out quickly.
    void stopLoop(int slot);
    static constexpr int kLoopSlots = 4;

    // Volumes in percent (0..100).
    void setMusicVolume(int percent);
    void setSoundVolume(int percent);

 private:
    static constexpr int kSoundTracks = 16;

    MIX_Mixer* m_mixer = nullptr;
    MIX_Track* m_soundTracks[kSoundTracks] = {};
    MIX_Track* m_loopTracks[kLoopSlots] = {};
    int m_loopSounds[kLoopSlots] = {-1, -1, -1, -1};
    int m_nextSoundTrack = 0;
    std::vector<MIX_Audio*> m_sounds;
    MIX_Track* m_musicTrack = nullptr;
    MIX_Audio* m_music = nullptr;
    char m_musicPath[256] = {};
};
