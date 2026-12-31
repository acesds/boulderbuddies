"""
make_voices.py - The buddies' little voices: Franka and Tilda saying "whoa!",
"ta-da!", "yay!", "hmph!" and "hnngh!".

Part of Boulder Buddies, a retro cave exploration and puzzle game.
Copyright (c) 2026 Alex Schumacher

Licensed under the MIT License; see the LICENSE file for details.
https://opensource.org/licenses/MIT

A small formant synthesizer, in the manner of the classic Klatt synthesizer: a
child's voice (a soft, slightly breathy buzz of glottal pulses) runs through a
cascade of resonators, the mouth's formants, which glide from one sound to the
next along keyframes. Consonants are added as short bursts and hisses of noise.

Franka is bold and bright: a little lower. Tilda is quick and cheeky:
higher, with a smaller mouth (every formant a little higher).

Writes franka_*.wav and tilda_*.wav (oops, tada, cheer, hmph, effort) to the
folder given, by default assets/sfx.

Needs numpy and scipy:  python tools/make_voices.py [folder]
"""

import os
import sys
import wave

import numpy as np
from scipy import signal

RATE = 44100
BLOCK = 64  # samples between formant updates

# The two voices: pitch (Hz), how much higher every formant is, how breathy.
VOICES = {
    "franka": {"pitch": 290.0, "mouth": 1.0, "breath": 0.06},
    "tilda": {"pitch": 340.0, "mouth": 1.08, "breath": 0.08},
}

# A child's vowels: the first three formants (Hz). The fourth and fifth are fixed.
VOWELS = {
    "a": (1000, 1550, 3100),  # "ta-da"
    "o": (650, 1050, 3000),  # "whoa"
    "u": (420, 900, 2900),  # the "w" of "whoa"
    "e": (700, 2300, 3200),  # the start of "ay" in "yay"
    "i": (420, 2900, 3600),  # "y", the end of "yay"
    "uh": (800, 1500, 3100),
    "m": (300, 1300, 2700),  # a hum with the lips closed
    "ng": (320, 2000, 2900),  # a hum at the back of the mouth
}
BANDWIDTHS = {"m": (90, 300, 400), "ng": (90, 250, 350)}  # nasals: wider, duller
DEFAULT_BANDWIDTHS = (80, 110, 170)


def seconds(length):
    return np.arange(int(round(length * RATE))) / RATE


def track(keys, t):
    """A value along keyframes [(time, value), ...], linear between them."""
    times, values = zip(*keys)
    return np.interp(t, times, values)


def glottal(f0, open_quotient, rng):
    """The voice's buzz: one soft pulse of air per cycle (open for open_quotient of
    it), differentiated as the lips radiate it. A smaller open quotient is a
    tenser, brighter, more pressed voice."""
    phase = np.cumsum(f0) / RATE
    cycle = phase % 1.0
    open_ = cycle < open_quotient
    flow = np.where(open_, np.sin(np.pi * cycle / open_quotient) ** 2, 0.0)
    pulse = np.diff(flow, prepend=0.0) * RATE / np.maximum(f0, 1)
    return pulse, flow


def resonate(x, freqs, bandwidths):
    """x through one resonator whose frequency and bandwidth change every block
    (unity gain at 0 Hz, so a cascade of them keeps its level)."""
    out = np.zeros_like(x)
    zi = np.zeros(2)
    for start in range(0, len(x), BLOCK):
        f = freqs[start]
        bw = bandwidths[start]
        r = np.exp(-np.pi * bw / RATE)
        a1 = -2 * r * np.cos(2 * np.pi * f / RATE)
        a2 = r * r
        b0 = 1 + a1 + a2
        chunk, zi = signal.lfilter([b0], [1, a1, a2], x[start:start + BLOCK], zi=zi)
        out[start:start + BLOCK] = chunk
    return out


def noise_band(rng, length, low, high, amp, delay=0.0, attack=0.002, decay=None):
    """A burst or hiss of noise in a band: a consonant (t, d, p, s, h)."""
    t = seconds(length)
    sos = signal.butter(2, [low, min(high, RATE / 2 - 100)], btype="bandpass", fs=RATE, output="sos")
    n = signal.sosfilt(sos, rng.standard_normal(len(t)))
    env = np.minimum(1, t / attack)
    env *= np.exp(-t / decay) if decay else np.minimum(1, (length - t) / 0.01)
    n *= env * amp / (np.abs(n).max() + 1e-12)
    out = np.zeros(int(round((delay + length) * RATE)) + 1)
    out[int(round(delay * RATE)):int(round(delay * RATE)) + len(n)] += n
    return out


def speak(voice, length, pitch, vowels, loudness, rng, open_quotient=0.6, breath=None):
    """A voiced stretch: pitch [(time, factor of the voice's pitch)], vowels
    [(time, vowel)], loudness [(time, 0..1)]; the formants glide between the
    vowels' keyframes."""
    t = seconds(length)
    f0 = voice["pitch"] * track(pitch, t)
    f0 *= 1 + 0.012 * np.sin(2 * np.pi * 5.0 * t)  # a little life
    wander = np.arange(0, length + 0.02, 0.01)
    f0 *= 1 + 0.006 * np.interp(t, wander, rng.uniform(-1, 1, len(wander)))
    pulse, flow = glottal(f0, open_quotient, rng)
    breathy = breath if breath is not None else voice["breath"]
    aspiration = rng.standard_normal(len(t)) * (0.4 + flow) * breathy
    source = (pulse * 0.25 + aspiration) * track(loudness, t)
    mouth = voice["mouth"]
    out = source
    for k in range(3):
        freqs = track([(time, VOWELS[v][k] * mouth) for time, v in vowels], t)
        bws = track([(time, BANDWIDTHS.get(v, DEFAULT_BANDWIDTHS)[k]) for time, v in vowels], t)
        out = resonate(out, freqs, bws)
    out = resonate(out, np.full(len(t), 4300 * mouth), np.full(len(t), 250))
    out = resonate(out, np.full(len(t), 5300 * mouth), np.full(len(t), 300))
    # The lips: a gentle tilt up, so it isn't muffled.
    out = np.diff(out, prepend=0.0) * 8
    return out


def place(parts, length):
    """Mixes (signal, delay) parts into one of the given length."""
    out = np.zeros(int(round(length * RATE)))
    for x, delay in parts:
        at = int(round(delay * RATE))
        n = min(len(x), len(out) - at)
        if n > 0:
            out[at:at + n] += x[:n]
    return out


def finish(x, peak_db=-3.0, fade=0.03):
    n = min(int(fade * RATE), len(x))
    x = x.copy()
    x[-n:] *= np.linspace(1, 0, n) ** 2
    return x * 10 ** (peak_db / 20) / (np.abs(x).max() + 1e-12)


# --- The words -----------------------------------------------------------------------

def oops(voice, rng):
    """\\"Whoa!\\": a short, startled yelp of surprise, comical, not hurt: the pitch
    jumps up and slides down."""
    length = 0.42
    v = speak(voice, length,
              pitch=[(0, 1.25), (0.06, 1.6), (0.16, 1.45), (0.42, 0.95)],
              vowels=[(0, "u"), (0.06, "u"), (0.16, "o"), (0.3, "uh"), (0.42, "uh")],
              loudness=[(0, 0), (0.03, 0.8), (0.1, 1.0), (0.3, 0.8), (0.42, 0)], rng=rng)
    return finish(place([(v, 0)], length + 0.02))


def tada(voice, rng):
    """\\"Ta-da!\\": a happy little sing-song, proud and cheerful: a short \\"ta\\" and a
    longer \\"da\\" a fifth higher."""
    ta = speak(voice, 0.13, pitch=[(0, 1.0), (0.13, 1.02)], vowels=[(0, "a"), (0.13, "a")],
               loudness=[(0, 0.6), (0.02, 1.0), (0.1, 0.8), (0.13, 0.0)], rng=rng)
    da = speak(voice, 0.36, pitch=[(0, 1.35), (0.06, 1.52), (0.22, 1.5), (0.36, 1.38)],
               vowels=[(0, "uh"), (0.04, "a"), (0.36, "a")],
               loudness=[(0, 0.3), (0.03, 1.0), (0.22, 0.9), (0.36, 0)], rng=rng)
    t_burst = noise_band(rng, 0.03, 2500, 7000, 0.5, delay=0.0, decay=0.008)
    d_burst = noise_band(rng, 0.02, 1500, 5000, 0.2, delay=0.18, decay=0.005)
    return finish(place([(t_burst, 0.0), (ta, 0.012), (d_burst, 0), (da, 0.185)], 0.56))


def cheer(voice, rng):
    """\\"Yaaay!\\": a joyful, bouncy cheer of victory: the pitch climbs, holds high
    with a happy wobble and drops off at the end."""
    length = 0.75
    v = speak(voice, length,
              pitch=[(0, 1.2), (0.12, 1.7), (0.5, 1.75), (0.75, 1.35)],
              vowels=[(0, "i"), (0.07, "i"), (0.16, "e"), (0.45, "e"), (0.68, "i"), (0.75, "i")],
              loudness=[(0, 0), (0.04, 0.8), (0.15, 1.0), (0.55, 0.9), (0.75, 0)], rng=rng, open_quotient=0.5)
    t = seconds(length)
    v *= 1 + 0.12 * np.sin(2 * np.pi * 7 * t) * np.clip((t - 0.2) / 0.2, 0, 1)  # the bounce
    return finish(place([(v, 0)], length + 0.02))


def hmph(voice, rng):
    """\\"Hmph!\\": a short, impatient grunt through closed lips, a little grumpy but
    playful, ending in a puff of air out of the nose."""
    hum = speak(voice, 0.17, pitch=[(0, 1.05), (0.05, 1.15), (0.17, 0.85)], vowels=[(0, "m"), (0.17, "m")],
                loudness=[(0, 0), (0.015, 1.0), (0.12, 0.8), (0.17, 0.0)], rng=rng, open_quotient=0.45)
    puff = noise_band(rng, 0.1, 300, 2500, 0.35, decay=0.035)
    return finish(place([(hum, 0.0), (puff, 0.15)], 0.28))


def effort(voice, rng):
    """\\"Hnngh!\\": a short, strained grunt, pushing something heavy: a pressed,
    tense hum at the back of the mouth, the pitch straining upwards, then a
    release of breath."""
    h = noise_band(rng, 0.05, 500, 3000, 0.15, decay=0.03)
    hum = speak(voice, 0.26, pitch=[(0, 0.9), (0.15, 1.0), (0.26, 1.08)], vowels=[(0, "ng"), (0.2, "ng"), (0.26, "uh")],
                loudness=[(0, 0), (0.03, 0.8), (0.18, 1.0), (0.26, 0.0)], rng=rng, open_quotient=0.32, breath=0.03)
    release = noise_band(rng, 0.08, 400, 3000, 0.25, decay=0.03)
    return finish(place([(h, 0.0), (hum, 0.03), (release, 0.25)], 0.36))


WORDS = {"oops": oops, "tada": tada, "cheer": cheer, "hmph": hmph, "effort": effort}


def write_wav(path, x):
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes((np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())
    print(f"wrote {path} ({len(x) / RATE:.2f} s)")


def main():
    folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "assets", "sfx")
    os.makedirs(folder, exist_ok=True)
    for i, (name, voice) in enumerate(VOICES.items()):
        for j, (word, make) in enumerate(WORDS.items()):
            rng = np.random.default_rng(500 + i * 10 + j)
            write_wav(os.path.join(folder, f"{name}_{word}.wav"), make(voice, rng))


if __name__ == "__main__":
    main()
