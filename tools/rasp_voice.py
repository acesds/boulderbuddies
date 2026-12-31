"""
rasp_voice.py - Makes a spoken take darker and raspier: how the dwarf got his final voice.

    <python with qwen-tts> tools/rasp_voice.py in.wav out.wav --like franka_oops [--tape 1] [--rasp 0.2] ...

Works on a raw take of make_voice_takes.py. The tape setting makes the whole dwarf
bigger, and the rasp is what a rough throat does: every second beat of the voice is weaker,
none is quite like the last, and some air goes with it.

In the game:
    dwarf_robbed: --like franka_hmph --db 1  --length .75 --fade .1  --tape 1 --rasp .2
    dwarf_hey:    --like franka_oops --db 1  --length .75 --fade .1  --tape 1 --rasp .2
    dwarf_charge: --like franka_oops --db 1  --length 1.05 --fade .1 --tape 1 --rasp .2
    dwarf_ahh:    --like franka_hmph --db -2 --length 1  --fade .3  --tape 1 --rasp .2
    dwarf_ha:     --like franka_hmph         --length 1.4 --fade .08 --tape 1 --rasp .2 --clean
    dwarf_death:  --like franka_oops         --length .8 --fade .15 --tape 1 --rasp .2

Needs numpy, scipy and librosa (which come with qwen-tts).

Part of Boulder Buddies, a retro cave exploration and puzzle game.
Copyright (c) 2026 Alex Schumacher

Licensed under the MIT License; see the LICENSE file for details.
https://opensource.org/licenses/MIT
"""

import argparse

import librosa
import numpy as np
from scipy import signal

from make_sfx import RATE, SFX, decode, loudness, match_limited, trim
from trim_sfx import resample, write_wav


def raspy(x, depth, rng):
    pitch, voiced, _ = librosa.pyin(x, fmin=50, fmax=500, sr=RATE, frame_length=2048, hop_length=256)
    if not voiced.any():
        return x
    at = np.arange(len(x)) / 256
    f0 = np.interp(at, np.nonzero(voiced)[0], pitch[voiced])
    sure = np.interp(at, np.arange(len(voiced)), signal.savgol_filter(voiced.astype(float), 9, 1)).clip(0, 1)
    beats = np.cumsum(f0) / RATE
    uneven = rng.uniform(0.6, 1.4, int(beats[-1]) + 3)[(beats / 2).astype(int)]
    weaker = depth * (0.5 + 0.5 * np.cos(np.pi * beats)) * signal.sosfiltfilt(signal.butter(1, 200, fs=RATE, output="sos"), uneven)
    envelope = np.sqrt(signal.sosfiltfilt(signal.butter(1, 30, fs=RATE, output="sos"), x ** 2).clip(0))
    air = signal.sosfilt(signal.butter(2, [900, 3500], btype="bandpass", fs=RATE, output="sos"), rng.standard_normal(len(x)))
    return x * (1 - sure * weaker) + 0.35 * depth * envelope * air * (0.5 + 0.5 * np.cos(np.pi * beats))


def without_breath(x):
    """Turns down what is much quieter than the voice: breath and hiss before and between the words."""
    smooth = signal.butter(1, 25, fs=RATE, output="sos")
    level = 10 * np.log10(signal.sosfiltfilt(smooth, x ** 2).clip(1e-12))
    gate = np.clip((level - level.max() + 22) / 10, 0, 1)
    return x * signal.sosfiltfilt(smooth, gate).clip(0, 1)


def main():
    parser = argparse.ArgumentParser(description="Make a spoken take darker and raspier.")
    parser.add_argument("input")
    parser.add_argument("output")
    parser.add_argument("--like", required=True, help="the sound in assets/sfx it is to be as loud as")
    parser.add_argument("--db", type=float, default=0, help="dB louder or quieter than that")
    parser.add_argument("--tape", type=float, default=0, help="semitones it is played back slower by")
    parser.add_argument("--rasp", type=float, default=0, help="how rough (0 to 1)")
    parser.add_argument("--length", type=float, default=9, help="seconds at most")
    parser.add_argument("--fade", type=float, default=0.06, help="seconds it fades out over, if it's cut")
    parser.add_argument("--clean", action="store_true", help="without the breath between the words")
    args = parser.parse_args()

    x = trim(decode(args.input), 9)
    if args.clean:
        x = trim(without_breath(x), 9)
    x = resample(x, round(len(x) * 2 ** (args.tape / 12)))
    n = int(args.length * RATE)
    if len(x) > n:
        x = x[:n]
        k = int(args.fade * RATE)
        x[-k:] *= np.cos(np.linspace(0, np.pi / 2, k)) ** 2
    x = raspy(x, args.rasp, np.random.default_rng(1))
    x = trim(x, args.length)
    k = int(0.01 * RATE)
    x[-k:] *= np.linspace(1, 0, k)
    target = loudness(decode(SFX / f"{args.like}.wav")) * 10 ** (args.db / 20)
    write_wav(args.output, match_limited(x, target), RATE)


if __name__ == "__main__":
    main()
