"""
make_dwarf_voice.py - The dwarf hiccuping, and his treasure.

Part of Boulder Buddies, a retro cave exploration and puzzle game.
Copyright (c) 2026 Alex Schumacher

Licensed under the MIT License; see the LICENSE file for details.
https://opensource.org/licenses/MIT

What he says, his laugh and his shrieks come from make_voice_takes.py. A hiccup is a noise nobody
would write down, which a speech model reads out loud: it's made with the formant synthesizer of
make_voices.py, with a big mouth and a thick beard that swallows the high notes.

Writes every version of every sound to the folder given (dwarf_hiccup_small.wav, ...), to
pick from.

Needs numpy and scipy:  python tools/make_dwarf_voice.py folder
"""

import sys
from pathlib import Path

import numpy as np
from scipy import signal

import make_voices
from make_sfx import SFX, decode, match_limited, loudness
from make_voices import RATE, noise_band, place, seconds, speak, track
from trim_sfx import resample, write_wav

VOICE = {"pitch": 100.0, "mouth": 0.74, "breath": 0.05}
# Vowels behind closed or nearly closed lips.
make_voices.VOWELS.update({"mm": (330, 1150, 2600), "oe": (520, 1350, 2700)})
make_voices.BANDWIDTHS.update({"mm": (110, 260, 400)})


def beard(x, hz):
    """Muffled: what a thick beard lets through."""
    return signal.sosfilt(signal.butter(2, hz, fs=RATE, output="sos"), x)


def norm(x):
    return x / np.abs(x).max()


def hiccups(rng):
    def hic(low, high, length=.1):
        v = speak(VOICE, length, [(0, low), (length, high)], [(0, "mm"), (length * .5, "oe"), (length, "oe")],
                  [(0, 0), (.015, .7), (length * .9, 1), (length, 0)], rng, open_quotient=.45)
        pop = np.sin(2 * np.pi * np.cumsum(track([(0, 700), (.03, 250)], seconds(.03))) / RATE) * np.linspace(1, 0, len(seconds(.03)))
        return place([(norm(beard(v, 2200)), 0), (pop * .5, length - .005)], length + .05)
    yield "small", hic(1.4, 3.2)
    yield "low", hic(1.0, 2.3, .12)
    yield "bubbly", place([(hic(1.3, 3.0), 0), (hic(2.2, 3.4, .05) * .35, .2)], .32)


def shifted(x, semitones):
    return resample(x, round(len(x) / 2 ** (semitones / 12)))


def gems(notes, every, knock=0.0, rng=None):
    """Gems falling on each other: the emerald's own clink, at other pitches, and a wooden box."""
    clink = norm(decode(SFX / "emerald_land.wav"))
    parts = [(shifted(clink, n) * (1 - .08 * k), k * every + (.012 * rng.uniform(-1, 1) + .012 if rng is not None else 0)) for k, n in enumerate(notes)]
    if knock:
        parts.append((norm(decode(SFX / "nut_land.wav")) * knock, 0))
    return place(parts, len(notes) * every + .22)


def fills(rng):
    yield "plink plonk", gems([7, 3, 10], .075, .7, rng)
    yield "handful", gems([5, 9, 2, 12, 7], .045, .8, rng)
    yield "one by one", gems([12, 8, 5, 0], .07, .5, rng)


# name: (its versions, a sound it is to be as loud as, dB louder or quieter)
SOUNDS = {
    "dwarf_hiccup": (hiccups, "franka_hmph", -4), "chest_fill": (fills, "diamond_land", -1),
}


def main():
    folder = Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    for i, (name, (versions, like, db)) in enumerate(SOUNDS.items()):
        target = loudness(decode(SFX / f"{like}.wav")) * 10 ** (db / 20)
        for label, x in versions(np.random.default_rng(700 + i)):
            file = f"{name}_{label.replace(' ', '-')}.wav"
            write_wav(str(folder / file), match_limited(x, target), RATE)
            print(f"{file:40} {len(x) / RATE:.2f} s")


if __name__ == "__main__":
    main()
