"""
make_yamyam.py - The Nibbler's munching voice, "yam, yam", as a retro Amiga sample.

Part of Boulder Buddies, a retro cave exploration and puzzle game.
Copyright (c) 2026 Alex Schumacher

Licensed under the MIT License; see the LICENSE file for details.
https://opensource.org/licenses/MIT

A digitized-sounding, robotic "yam" syllable in the spirit of the 1980s Amiga
games, made in three stages:

  1. Formant synthesis: a pitched-up, male-like buzz (a sawtooth mixed with a
     pulse) through bandpass filters on the formants of the vowel /ae/ (700, 1700,
     2500 Hz), opening from a /j/ with a quick pitch glide, and closing into a
     nasal /m/. It's spoken through the nose: a nasal hum under the whole vowel,
     a pinched honk around 1.1 kHz and a dip where an open mouth would be full.
     A slight pitch jitter and a drop at the end of each syllable make it sound
     like a sampled voice rather than a flat synth, and a faint growl an octave
     down keeps it a monster's.
  2. Amiga 500 "Paula" processing: dropped to 11,025 Hz without smoothing (so it
     aliases), rounded to 8-bit samples, played back held from sample to sample,
     and through a 3,500 Hz Butterworth low-pass like the A500's audio filter.
  3. Export: the syllable repeated rhythmically, played back a little faster
     (SPEED, as an Amiga playing the sample at a higher rate would), as a mono
     16-bit WAV.

Writes yamyam.wav (four syllables, loops seamlessly) and nibbler_yam_1..4.wav (two
each, a little higher or lower: what the game plays) to the folder given, by default assets/sfx.

Needs numpy and scipy:  python tools/make_yamyam.py [folder]
"""

import os
import sys
import wave

import numpy as np
from scipy import signal

from make_sfx import loudness
from trim_sfx import write_wav as write_mono

RATE = 44100  # the synthesis and the files
PAULA_RATE = 11025  # what the Amiga sample is played back at
FILTER_HZ = 3500  # the A500's low-pass

SYLLABLE = 0.25  # seconds per "yam"
PERIOD = 0.25  # one "yam" starts every this many seconds: back to back, a tight rhythm

PITCH = 190.0  # Hz: a male voice, pitched up
ONSET_PITCH = 250.0  # the /j/ starts higher and glides down
GLIDE = 0.04  # seconds of that glide
JITTER = 0.015  # how far the pitch wanders from cycle to cycle, as a fraction
END_DROP = 0.12  # how far the pitch drops over the end of each syllable, as a fraction
GROWL = 0.06  # how loud the growl an octave below is: faint, they're cute little monsters
SPEED = 1.08  # the finished sample played this much faster, like a tape (pitch,
              # mouth and tempo together, so the word keeps its shape; a smaller,
              # more childlike voice)

NASAL_HUM = 0.9  # the nasal murmur at 250 Hz under the vowel
HONK_HZ, HONK_DB = 1100, 9  # the pinched-nose resonance
DIP_HZ, DIP_DB = 600, -10  # the open-mouth fullness the nose takes away

# Formants: (frequency, bandwidth, gain).
FORMANTS_J = [(300, 80, 1.0), (2200, 150, 0.5), (3000, 200, 0.25)]  # /j/, as in "yes"
FORMANTS_AE = [(700, 160, 0.7), (1700, 140, 0.6), (2500, 180, 0.35),  # /ae/, as in "cat", nasalized:
               (250, 60, NASAL_HUM), (HONK_HZ, 90, 0.45)]               # F1 damped, a hum and a honk
FORMANTS_M = [(250, 60, 1.0), (1000, 200, 0.1), (2200, 250, 0.05)]  # /m/: a nasal hum


# The game's variants of "yam, yam": the pitch of each "yam", in semitones above PITCH.
VARIANTS = [(0, 0), (1, 1), (-1, -1), (0.5, -0.5)]
LEVEL = 0.6  # how loud they are next to yamyam.wav: Nibblers are heard often


def seconds(length):
    return np.arange(int(round(length * RATE))) / RATE


def glottal(length, rng, pitch=PITCH):
    """The voice's source: a sawtooth mixed with a narrow pulse. The pitch glides
    down at the start, wanders a little from cycle to cycle (no smooth vibrato,
    which would make it sing), and drops at the end; a pulse train an octave
    lower adds a faint growl."""
    t = seconds(length)
    u = t / length
    f0 = pitch + pitch * (ONSET_PITCH / PITCH - 1) * np.clip(1 - t / GLIDE, 0, 1) ** 2
    f0 *= 1 - END_DROP * np.clip((u - 0.6) / 0.4, 0, 1) ** 1.5
    # Jitter: a new random offset every ~5 ms, smoothed so it doesn't click.
    steps = rng.uniform(-1, 1, int(length / 0.005) + 2)
    f0 *= 1 + JITTER * np.interp(t, np.arange(len(steps)) * 0.005, steps)
    phase = np.cumsum(f0) / RATE
    cycle = phase % 1.0
    saw = 1 - 2 * cycle
    pulse = np.where(cycle < 0.12, 1.0, -0.12 / 0.88)
    growl = np.where((phase / 2) % 1.0 < 0.06, 1.0, -0.06 / 0.94)
    return 0.6 * saw + 0.4 * pulse + GROWL * growl


def formant_bank(x, formants):
    """x through a parallel bank of second-order bandpass filters, one per formant."""
    out = np.zeros_like(x)
    for f, bw, gain in formants:
        sos = signal.butter(2, [f - bw / 2, f + bw / 2], btype="bandpass", fs=RATE, output="sos")
        out += gain * signal.sosfilt(sos, x)
    return out


def nose(x):
    """x spoken through the nose: the pinched honk boosted and the open-mouth
    fullness taken out."""
    f = np.fft.rfftfreq(len(x), 1 / RATE)
    octaves = np.log2(np.maximum(f, 1))
    db = HONK_DB * np.exp(-0.5 * ((octaves - np.log2(HONK_HZ)) / 0.25) ** 2)
    db += DIP_DB * np.exp(-0.5 * ((octaves - np.log2(DIP_HZ)) / 0.3) ** 2)
    return np.fft.irfft(np.fft.rfft(x) * 10 ** (db / 20), len(x))


def yam(rng, pitch=PITCH):
    """One "yam": the same buzz through the /j/, /ae/ and /m/ filter banks,
    crossfaded from one to the next, under a loudness envelope that opens quickly
    and closes as the lips shut on the /m/."""
    t = seconds(SYLLABLE)
    u = t / SYLLABLE
    source = glottal(SYLLABLE, rng, pitch)
    j, ae, m = (formant_bank(source, f) for f in (FORMANTS_J, FORMANTS_AE, FORMANTS_M))
    # Normalize the banks so the crossfade doesn't jump in loudness.
    j, ae, m = (x / np.sqrt(np.mean(x ** 2)) for x in (j, ae, m))

    def smooth(a, b):
        """0 before u = a, 1 after u = b, a smooth S between."""
        v = np.clip((u - a) / (b - a), 0, 1)
        return v * v * (3 - 2 * v)
    to_ae = smooth(0.06, 0.22)  # /j/ glides into /ae/
    to_m = smooth(0.62, 0.8)  # /ae/ closes into /m/
    voice = j * (1 - to_ae) + ae * to_ae * (1 - to_m) + m * to_m
    envelope = smooth(0.0, 0.05) * (1 - 0.55 * to_m) * (1 - smooth(0.85, 1.0))
    return nose(voice) * envelope


def paula(x):
    """x as an Amiga 500 would play it: dropped to 11,025 Hz without smoothing (so
    it aliases), rounded to 8-bit, held from sample to sample back at the output
    rate, then through the A500's 3,500 Hz Butterworth low-pass."""
    step = RATE // PAULA_RATE
    low = x[::step]
    low = low / np.max(np.abs(low)) * 0.95
    low = np.round(low * 127) / 127  # signed 8-bit
    held = np.repeat(low, step)[:len(x)]
    sos = signal.butter(2, FILTER_HZ, btype="lowpass", fs=RATE, output="sos")
    return signal.sosfilt(sos, held)


def repeat_all(syllables):
    """The syllables one after another, one every PERIOD seconds; the last one ends
    where the loop starts again, so it loops seamlessly."""
    period = int(round(PERIOD * RATE))
    count = len(syllables)
    out = np.zeros(period * count + max(0, max(len(x) for x in syllables) - period))
    for i, syllable in enumerate(syllables):
        out[i * period:i * period + len(syllable)] += syllable
    if len(out) > period * count:  # wrap a tail that runs over back onto the start
        tail = out[period * count:]
        out[:len(tail)] += tail
        out = out[:period * count]
    return out


def speed_up(x, speed=SPEED):
    """x played back faster, like a tape: higher and shorter by the same amount."""
    up, down = 100, int(round(100 * speed))
    divisor = np.gcd(up, down)
    return signal.resample_poly(x, up // divisor, down // divisor)


def write_wav(path, x, peak_db=-3.0):
    x = speed_up(x)
    x = x / np.max(np.abs(x)) * 10 ** (peak_db / 20)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())
    print(f"wrote {path} ({len(x) / RATE:.2f} s)")


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "assets", "sfx")
    os.makedirs(folder, exist_ok=True)
    rng = np.random.default_rng(1987)
    syllables = [yam(rng) for _ in range(4)]  # each one a little different
    write_wav(os.path.join(folder, "yamyam.wav"), paula(repeat_all(syllables)))
    # What the game plays, one at random now and then: "yam, yam", all equally loud.
    rng = np.random.default_rng(1987)
    target = None
    for i, semitones in enumerate(VARIANTS, 1):
        x = speed_up(paula(np.concatenate([yam(rng, PITCH * 2 ** (s / 12)) for s in semitones])))
        if target is None:
            target = loudness(x / np.max(np.abs(x)) * 10 ** (-4 / 20)) * LEVEL
        path = os.path.join(folder, f"nibbler_yam_{i}.wav")
        write_mono(path, x * target / loudness(x), RATE)
        print(f"wrote {path} ({len(x) / RATE:.2f} s)")


if __name__ == "__main__":
    main()
