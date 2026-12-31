"""
trim_sfx.py - Tidies up a generated sound effect for the game.

AI sound generators pad their output: silence before the sound starts and a long,
quiet tail after it. In a game that runs at 6 ticks per second, a sound has to
start the moment its event happens and get out of the way. This tool:

- cuts the silence before the sound (keeping a few milliseconds before the onset),
- cuts the tail where it has faded to --tail-db below the peak, or at --length,
  with a short fade out so it doesn't click,
- mixes it down to mono and normalizes the peak to --peak-db,
- optionally shifts its pitch by --pitch semitones (it gets shorter as it goes up,
  like a tape played faster), e.g. to make variants of one sound.

Reads and writes 16-bit PCM WAV. Needs numpy:
    python tools/trim_sfx.py in.wav [out.wav] [--length 0.5] [--fade 0.08]

Without out.wav it prints what it would do and writes nothing.

Part of Boulder Buddies, a retro cave exploration and puzzle game.
Copyright (c) 2026 Alex Schumacher

Licensed under the MIT License; see the LICENSE file for details.
https://opensource.org/licenses/MIT
"""

import argparse
import wave

import numpy as np


def read_wav(path):
    with wave.open(path) as w:
        channels, width, rate, frames = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
        raw = w.readframes(frames)
    if width != 2:
        raise SystemExit(f"{path}: {width * 8}-bit audio; only 16-bit PCM is supported")
    samples = np.frombuffer(raw, np.int16).astype(float) / 32768.0
    return samples.reshape(-1, channels), rate


def write_wav(path, samples, rate):
    data = np.clip(np.round(samples * 32767.0), -32768, 32767).astype("<i2")
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(data.tobytes())


def resample(x, count):
    """x stretched or squeezed to count samples, band-limited (through the spectrum),
    so squeezing doesn't alias."""
    spectrum = np.fft.rfft(x)
    bins = count // 2 + 1
    if bins <= len(spectrum):
        spectrum = spectrum[:bins]
    else:
        spectrum = np.concatenate([spectrum, np.zeros(bins - len(spectrum), complex)])
    return np.fft.irfft(spectrum, count) * (count / len(x))


def envelope_db(mono, rate, window=0.005):
    """Loudness in dB per window (RMS), and the window length in samples."""
    size = max(1, int(rate * window))
    count = len(mono) // size
    blocks = mono[:count * size].reshape(count, size)
    return 20 * np.log10(np.sqrt((blocks ** 2).mean(axis=1)) + 1e-12), size


def main():
    parser = argparse.ArgumentParser(description="Trim and tidy a generated sound effect.")
    parser.add_argument("input")
    parser.add_argument("output", nargs="?", help="where to write it; omit to only report")
    parser.add_argument("--onset-db", type=float, default=-30.0,
                        help="the sound starts where it first gets this loud, relative to its peak (default -30)")
    parser.add_argument("--pre", type=float, default=0.005, help="seconds kept before the onset (default 0.005)")
    parser.add_argument("--tail-db", type=float, default=-40.0,
                        help="the sound ends where it stays below this, relative to its peak (default -40)")
    parser.add_argument("--length", type=float, help="at most this many seconds, fade included")
    parser.add_argument("--fade", type=float, default=0.06, help="fade out at the end, in seconds (default 0.06)")
    parser.add_argument("--pitch", type=float, default=0.0, help="shift the pitch by this many semitones")
    parser.add_argument("--peak-db", type=float, default=-1.0, help="normalize the peak to this (default -1 dBFS)")
    args = parser.parse_args()

    samples, rate = read_wav(args.input)
    mono = samples.mean(axis=1)
    if args.pitch:
        mono = resample(mono, int(round(len(mono) / 2 ** (args.pitch / 12))))
    loudness, size = envelope_db(mono, rate)
    top = loudness.max()

    onset = int(np.argmax(loudness >= top + args.onset_db)) * size
    start = max(0, onset - int(args.pre * rate))
    above = np.nonzero(loudness >= top + args.tail_db)[0]
    end = (above[-1] + 1) * size
    if args.length is not None:
        end = min(end, start + int(args.length * rate))
    end = min(end, len(mono))

    out = mono[start:end].copy()
    fade = min(int(args.fade * rate), len(out))
    if fade > 0:
        out[-fade:] *= np.linspace(1.0, 0.0, fade) ** 2
    out[:min(32, len(out))] *= np.linspace(0.0, 1.0, min(32, len(out)))  # no click at the cut
    peak = np.abs(out).max()
    if peak > 0:
        out *= 10 ** (args.peak_db / 20) / peak

    print(f"{args.input}: {samples.shape[1]} channel(s), {rate} Hz, {len(samples) / rate:.3f} s")
    print(f"  starts at {start / rate:.3f} s (onset {onset / rate:.3f} s), ends at {end / rate:.3f} s")
    pitch = f", pitch {args.pitch:+g} semitones" if args.pitch else ""
    print(f"  -> {len(out) / rate:.3f} s, mono{pitch}, peak {args.peak_db:.1f} dBFS")
    if args.output:
        write_wav(args.output, out, rate)
        print(f"  wrote {args.output}")


if __name__ == "__main__":
    main()
