/*
 * audio.cpp - Music and sound playback.
 *
 * Part of Boulder Buddies, a retro cave exploration and puzzle game.
 * Copyright (c) 2026 Alex Schumacher
 *
 * Licensed under the MIT License; see the LICENSE file for details.
 * https://opensource.org/licenses/MIT
 */

#include "audio.h"

#include <cstdio>
#include <cstring>

namespace {
    // Sound effect tracks get this tag, so one call sets the volume of all of them.
    constexpr const char* kSoundTag = "sound";

    // Squaring the slider value makes the volume steps sound even: loudness is
    // perceived roughly logarithmically, so a linear gain crams all the audible
    // change into the bottom of the slider.
    float percentToGain(int percent) {
        const float linear = static_cast<float>(SDL_clamp(percent, 0, 100)) / 100.0f;
        return linear * linear;
    }
}

bool Audio::init() {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        SDL_Log("Cannot initialize audio, playing without sound: %s", SDL_GetError());
        return false;
    }

    if (!MIX_Init()) {
        SDL_Log("Cannot initialize SDL_mixer, playing without sound: %s", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }

    m_mixer = MIX_CreateMixerDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (!m_mixer) {
        SDL_Log("Cannot open audio device, playing without sound: %s", SDL_GetError());
        MIX_Quit();
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }

    m_musicTrack = MIX_CreateTrack(m_mixer);
    if (!m_musicTrack) {
        SDL_Log("Cannot create music track: %s", SDL_GetError());
    }

    for (MIX_Track*& track : m_soundTracks) {
        track = MIX_CreateTrack(m_mixer);
        if (!track) {
            SDL_Log("Cannot create sound track: %s", SDL_GetError());
            continue;
        }
        MIX_TagTrack(track, kSoundTag);
    }
    for (MIX_Track*& track : m_loopTracks) {
        track = MIX_CreateTrack(m_mixer);
        if (!track) {
            SDL_Log("Cannot create sound loop track: %s", SDL_GetError());
            continue;
        }
        MIX_TagTrack(track, kSoundTag);
    }

    return true;
}

void Audio::shutdown() {
    if (!m_mixer) {
        return;
    }

    // Destroying the mixer also destroys its tracks.
    MIX_DestroyMixer(m_mixer);
    if (m_music) {
        MIX_DestroyAudio(m_music);
    }
    for (MIX_Audio* sound : m_sounds) {
        if (sound) {
            MIX_DestroyAudio(sound);
        }
    }
    MIX_Quit();
    SDL_QuitSubSystem(SDL_INIT_AUDIO);

    m_mixer = nullptr;
    m_musicTrack = nullptr;
    m_music = nullptr;
    m_musicPath[0] = '\0';
    for (MIX_Track*& track : m_soundTracks) {
        track = nullptr;
    }
    for (int slot = 0; slot < kLoopSlots; slot++) {
        m_loopTracks[slot] = nullptr;
        m_loopSounds[slot] = -1;
    }
    m_sounds.clear();
}

int Audio::loadSound(const char* path) {
    if (!m_mixer) {
        return -1;
    }
    char fullPath[512];
    snprintf(fullPath, sizeof(fullPath), "%s%s", SDL_GetBasePath(), path);
    MIX_Audio* sound = MIX_LoadAudio(m_mixer, fullPath, true);
    if (!sound) {
        SDL_Log("Cannot load sound '%s': %s", fullPath, SDL_GetError());
        return -1;
    }
    m_sounds.push_back(sound);
    return static_cast<int>(m_sounds.size()) - 1;
}

void Audio::playSound(int id, float ratio) {
    if (id < 0 || id >= static_cast<int>(m_sounds.size())) {
        return;
    }
    // A free track, or else the one that started longest ago.
    int index = m_nextSoundTrack;
    for (int i = 0; i < kSoundTracks; i++) {
        const int candidate = (m_nextSoundTrack + i) % kSoundTracks;
        if (m_soundTracks[candidate] && !MIX_TrackPlaying(m_soundTracks[candidate])) {
            index = candidate;
            break;
        }
    }
    m_nextSoundTrack = (index + 1) % kSoundTracks;

    MIX_Track* track = m_soundTracks[index];
    if (!track) {
        return;
    }
    MIX_SetTrackAudio(track, m_sounds[id]);
    MIX_SetTrackFrequencyRatio(track, ratio);
    if (!MIX_PlayTrack(track, 0)) {
        SDL_Log("Cannot play sound: %s", SDL_GetError());
    }
}

void Audio::playMusic(const char* path, int fadeInMs) {
    if (!m_musicTrack) {
        return;
    }

    if (strcmp(path, m_musicPath) == 0 && MIX_TrackPlaying(m_musicTrack)) {
        return;
    }

    if (strcmp(path, m_musicPath) != 0) {
        MIX_StopTrack(m_musicTrack, 0);
        MIX_SetTrackAudio(m_musicTrack, nullptr);
        if (m_music) {
            MIX_DestroyAudio(m_music);
            m_music = nullptr;
        }
        m_musicPath[0] = '\0';

        char fullPath[512];
        snprintf(fullPath, sizeof(fullPath), "%s%s", SDL_GetBasePath(), path);

        // Music is streamed from disk (predecode = false): a few minutes of decoded
        // stereo would be tens of megabytes for no benefit.
        m_music = MIX_LoadAudio(m_mixer, fullPath, false);
        if (!m_music) {
            SDL_Log("Cannot load music '%s': %s", fullPath, SDL_GetError());
            return;
        }

        MIX_SetTrackAudio(m_musicTrack, m_music);
        snprintf(m_musicPath, sizeof(m_musicPath), "%s", path);
    }

    const SDL_PropertiesID options = SDL_CreateProperties();
    SDL_SetNumberProperty(options, MIX_PROP_PLAY_LOOPS_NUMBER, -1);
    if (fadeInMs > 0) {
        SDL_SetNumberProperty(options, MIX_PROP_PLAY_FADE_IN_MILLISECONDS_NUMBER, fadeInMs);
    }
    if (!MIX_PlayTrack(m_musicTrack, options)) {
        SDL_Log("Cannot play music '%s': %s", path, SDL_GetError());
    }
    SDL_DestroyProperties(options);
}

void Audio::playLoop(int slot, int id) {
    if (slot < 0 || slot >= kLoopSlots || id < 0 || id >= static_cast<int>(m_sounds.size())) {
        return;
    }
    MIX_Track* track = m_loopTracks[slot];
    if (!track || (m_loopSounds[slot] == id && MIX_TrackPlaying(track))) {
        return;
    }
    MIX_SetTrackAudio(track, m_sounds[id]);
    const SDL_PropertiesID options = SDL_CreateProperties();
    SDL_SetNumberProperty(options, MIX_PROP_PLAY_LOOPS_NUMBER, -1);
    if (!MIX_PlayTrack(track, options)) {
        SDL_Log("Cannot play sound loop: %s", SDL_GetError());
    }
    SDL_DestroyProperties(options);
    m_loopSounds[slot] = id;
}

void Audio::stopLoop(int slot) {
    if (slot < 0 || slot >= kLoopSlots || !m_loopTracks[slot] || m_loopSounds[slot] < 0) {
        return;
    }
    MIX_StopTrack(m_loopTracks[slot], MIX_TrackMSToFrames(m_loopTracks[slot], 60));
    m_loopSounds[slot] = -1;
}

void Audio::stopMusic(int fadeMs) {
    if (m_musicTrack) {
        MIX_StopTrack(m_musicTrack, MIX_TrackMSToFrames(m_musicTrack, fadeMs));
    }
}

void Audio::setMusicVolume(int percent) {
    if (m_musicTrack) {
        MIX_SetTrackGain(m_musicTrack, percentToGain(percent));
    }
}

void Audio::setSoundVolume(int percent) {
    if (m_mixer) {
        MIX_SetTagGain(m_mixer, kSoundTag, percentToGain(percent));
    }
}
