"""
make_placeholder_sfx.py - Synthesizes placeholder sound effects into assets/sfx.

For sounds that are easy to build from physics: knocks, thuds and cracks are a few
damped resonances (modal synthesis) plus filtered noise for the impact and the
grit. Every sound is seeded, so a run always gives the same files. Any of them can
be replaced by a recorded or generated sound with the same name (see
docs/sound-effects.md).

Needs numpy:
    python tools/make_placeholder_sfx.py [output folder]

Writes the falling things (boulder_land_1..3, nut_land, nut_crack), the explosions
(explosion, glimmerbug_burst), collecting (collect_emerald, collect_diamond,
collect_key, collect_dynamite), the players (step_1..3, dig_1..4, dig_walk_1..6,
push, leash_bump, dynamite_place, fuse_loop, lantern_light, lantern_out, death_poof, respawn,
exit_enter), the enemies (glimmerbug_patter_1..3, termite_walk_1..3,
flutter_flap_1..3, nibbler_eat; the Nibbler's "yam, yam" comes from
make_yamyam.py), a
smashed diamond (diamond_smash) and the terrain (crumble, ghost_reveal, sink,
goo_swallow, prism_transform, moss_drip, moss_splash, moss_creep_1..3,
moss_harden_gems, moss_harden_stone), doors and the exit (door_open, exit_open), the
level's end and the clock (level_complete, level_failed, clock_tick, time_up) and
the menus (menu_move, menu_select, menu_back, pause), and an Amiga disk drive loading
(disk_drive, for the cracktro). Sounds that involve gems use the emerald's chime, so
it reads emerald_land.wav from the output folder.

Part of Boulder Buddies, a retro cave exploration and puzzle game.
Copyright (c) 2026 Alex Schumacher

Licensed under the MIT License; see the LICENSE file for details.
https://opensource.org/licenses/MIT
"""

import os
import sys
import wave

import numpy as np

RATE = 44100


def seconds(length):
    return np.arange(int(length * RATE)) / RATE


def mode(freq, decay, length, amp=1.0, glide=0.0, delay=0.0):
    """A damped resonance: a sine that dies away exponentially (decay: seconds to
    fall to 1/e). glide bends the pitch down from freq * (1 + glide) at the start."""
    t = seconds(length)
    f = freq * (1 + glide * np.exp(-t / max(decay * 0.5, 1e-4)))
    phase = 2 * np.pi * np.cumsum(f) / RATE
    out = amp * np.sin(phase) * np.exp(-t / decay)
    return shift(out, delay)


def shift(x, delay):
    n = int(delay * RATE)
    return np.concatenate([np.zeros(n), x]) if n > 0 else x


def band(x, low=None, high=None):
    """x with everything below low and above high (Hz) taken out, through the
    spectrum, with soft edges."""
    spectrum = np.fft.rfft(x)
    freqs = np.fft.rfftfreq(len(x), 1 / RATE)
    gain = np.ones_like(freqs)
    if low:
        gain *= 1 / (1 + (low / np.maximum(freqs, 1e-3)) ** 4)
    if high:
        gain *= 1 / (1 + (freqs / high) ** 4)
    return np.fft.irfft(spectrum * gain, len(x))


def burst(rng, length, decay, low=None, high=None, amp=1.0, delay=0.0):
    """Filtered noise that dies away: an impact, a crunch, a rumble."""
    t = seconds(length)
    out = band(rng.standard_normal(len(t)), low, high) * np.exp(-t / decay)
    out *= amp / (np.abs(out).max() + 1e-12)
    return shift(out, delay)


def mix(*parts):
    out = np.zeros(max(len(p) for p in parts))
    for p in parts:
        out[:len(p)] += p
    return out


def finish(x, length, peak_db=-1.0, fade=0.05):
    """Cut to length with a fade out, and normalize the peak."""
    x = x[:int(length * RATE)].copy()
    n = min(int(fade * RATE), len(x))
    x[-n:] *= np.linspace(1, 0, n) ** 2
    return x * 10 ** (peak_db / 20) / np.abs(x).max()


def pebbles(rng, count, start, spread, amp):
    """Small stones skittering after an impact: tiny, bright knocks, fewer and
    quieter as they go."""
    parts = []
    for i in range(count):
        at = start + rng.uniform(0, spread) * (i + 1) / count
        a = amp * rng.uniform(0.4, 1.0) * (1 - 0.6 * i / count)
        f = rng.uniform(1800, 4200)
        parts.append(mode(f, 0.006, 0.03, a, delay=at))
        parts.append(mode(f * 1.7, 0.004, 0.02, a * 0.5, delay=at))
        parts.append(burst(rng, 0.015, 0.002, low=2500, amp=a * 0.6, delay=at))
    return mix(*parts)


def boulder_land(seed):
    """A heavy round boulder dropping onto a stone floor: a deep thud that bends down
    in pitch, a crunch of grit, a short rumble and a few pebbles."""
    rng = np.random.default_rng(seed)
    pitch = rng.uniform(0.9, 1.12)
    return finish(mix(
        mode(62 * pitch, 0.11, 0.45, 1.0, glide=0.5),
        mode(118 * pitch, 0.05, 0.3, 0.45, glide=0.3),
        mode(240 * pitch, 0.025, 0.2, 0.2),
        burst(rng, 0.08, 0.012, low=200, high=2200, amp=0.55),           # the impact
        burst(rng, 0.4, 0.09, high=220, amp=0.35),                        # the rumble
        pebbles(rng, rng.integers(3, 6), 0.03, 0.22, 0.12),
    ), 0.4)


def nut_land():
    """A hard, knobbly stone nut dropping onto rock: a hollow, woody knock, and a
    little bounce."""
    rng = np.random.default_rng(31)

    def knock(amp, delay):
        return mix(
            mode(410, 0.045, 0.25, amp, glide=0.04, delay=delay),
            mode(1020, 0.022, 0.15, amp * 0.55, delay=delay),
            mode(1760, 0.012, 0.1, amp * 0.3, delay=delay),
            mode(2900, 0.006, 0.05, amp * 0.18, delay=delay),
            burst(rng, 0.02, 0.003, low=1500, high=6000, amp=amp * 0.5, delay=delay),
        )
    return finish(mix(knock(1.0, 0.0), knock(0.3, 0.075), knock(0.1, 0.12)), 0.3)


def nut_crack(chime):
    """A boulder cracking a nut open: a sharp crack, bits of shell crumbling away,
    and the emerald's chime as the gem comes out."""
    rng = np.random.default_rng(47)
    crackles = []
    for i in range(6):  # the shell splitting, in a quick rattle
        at = 0.004 * i + rng.uniform(0, 0.003)
        a = (1.0 if i == 0 else rng.uniform(0.3, 0.7))
        crackles.append(burst(rng, 0.02, 0.0025, low=1200, amp=a, delay=at))
        crackles.append(mode(rng.uniform(900, 1600), 0.008, 0.04, a * 0.5, delay=at))
    return finish(mix(
        *crackles,
        mode(300, 0.03, 0.15, 0.5, glide=0.1),                              # the shell's body
        pebbles(rng, 7, 0.03, 0.2, 0.22),                                   # shell bits falling
        shift(chime * 0.55, 0.11),
    ), 0.5)


def pitched(x, semitones):
    """x played faster (higher and shorter) or slower, band-limited."""
    count = int(round(len(x) / 2 ** (semitones / 12)))
    spectrum = np.fft.rfft(x)
    bins = count // 2 + 1
    spectrum = spectrum[:bins] if bins <= len(spectrum) else np.concatenate(
        [spectrum, np.zeros(bins - len(spectrum), complex)])
    return np.fft.irfft(spectrum, count) * (count / len(x))


def grit(rng, start, length, rate, amp, low=1500, high=9000, rising=False):
    """Tiny grains of noise scattered in time, `rate` per second on average, thinning
    out (or, rising, thickening) over `length`: trickling sand, crackling ice, fire."""
    t = seconds(length)
    out = np.zeros(len(t))
    density = (t / length) if rising else (1 - t / length)
    hits = rng.random(len(t)) < rate / RATE * 2 * density
    for i in np.nonzero(hits)[0]:
        n = rng.integers(20, 90)
        grain = rng.standard_normal(n) * np.exp(-np.arange(n) / (n / 4)) * rng.uniform(0.2, 1)
        out[i:i + n] += grain[:len(out) - i]
    out = band(out, low, high)
    return shift(out * amp / (np.abs(out).max() + 1e-12), start)


def bubble(freq, length, amp, delay=0.0, rise=1.0):
    """A bubble popping in liquid: a sine whose pitch shoots up as it dies away."""
    t = seconds(length)
    f = freq * (1 + rise * t / length)
    out = amp * np.sin(2 * np.pi * np.cumsum(f) / RATE) * np.exp(-t / (length / 4))
    out[:40] *= np.linspace(0, 1, 40)
    return shift(out, delay)


def bell(freq, decay, length, amp, delay=0.0):
    """A small glassy bell: a few inharmonic partials."""
    return mix(*(mode(freq * r, decay * d, length, amp * a, delay=delay)
                 for r, d, a in [(1, 1, 1), (2.76, 0.6, 0.45), (5.4, 0.35, 0.25), (8.9, 0.2, 0.12)]))


# --- Explosions -------------------------------------------------------------------

def cave_reverb(x, length, decay, wet, seed):
    """x echoing in a cave: convolved with a burst of dark noise that dies away."""
    rng = np.random.default_rng(seed)
    t = seconds(length)
    ir = band(rng.standard_normal(len(t)), 60, 3500) * np.exp(-t / decay)
    ir[:int(0.012 * RATE)] = 0  # the first echoes come back from the walls a little later
    ir /= np.sqrt((ir ** 2).sum())
    n = len(x) + len(ir)
    tail = np.fft.irfft(np.fft.rfft(x, n) * np.fft.rfft(ir, n), n)
    return mix(x, tail * wet)


def explosion():
    """A bomb or dynamite going off in a cave: a hard crack, a roaring blast of noise
    that darkens from bright to deep and churns as it goes, driven hard for punch,
    echoing round the cave, with rocks pattering down at the end."""
    rng = np.random.default_rng(101)
    length = 1.2
    t = seconds(length)
    noise = rng.standard_normal(len(t))
    # The blast: the same noise in four bands, the high ones dying away first, so it
    # darkens from a bright crack to a deep roar.
    blast = (band(noise, 2500, None) * 0.9 * np.exp(-t / 0.025)
             + band(noise, 700, 2500) * 1.0 * np.exp(-t / 0.08)
             + band(noise, 180, 700) * 1.4 * np.exp(-t / 0.2)
             + band(noise, 25, 180) * 2.6 * np.exp(-t / 0.42))
    # Turbulence: the roar swells and dips at random.
    churn = band(rng.standard_normal(len(t)), None, 14)
    blast *= 1 + 0.45 * churn / np.abs(churn).max()
    blast /= np.abs(blast).max()
    attack = np.minimum(1, t / 0.0015)  # starts at once, without a click
    body = mix(blast * attack, mode(52, 0.16, length, 0.7, glide=1.2))  # a short push of air underneath
    # Driven hard: squashes the peaks, so the whole blast sounds louder and punchier.
    body = np.tanh(body * 3.2) / np.tanh(3.2)
    body = cave_reverb(body, 1.1, 0.32, 0.35, 102)
    debris = mix(pebbles(rng, 8, 0.32, 0.6, 0.12),
                 grit(rng, 0.3, 0.7, 300, 0.07, low=600, high=5000))
    return finish(mix(body, debris), length, fade=0.25)


def glimmerbug_burst(chime):
    """A Glimmerbug bursting into gems: a small pop and a shower of tinkling
    gemstones, the emerald's chime at many pitches."""
    rng = np.random.default_rng(103)
    parts = [burst(rng, 0.05, 0.008, low=300, high=5000, amp=0.6), mode(180, 0.03, 0.1, 0.6, glide=0.8)]
    for i in range(9):  # eight emeralds and a diamond
        at = 0.04 + i * 0.055 + rng.uniform(0, 0.03)
        semis = rng.choice([0, 2, 4, 7, 9, 12]) + (5 if i == 8 else 0)
        parts.append(shift(pitched(chime, semis) * rng.uniform(0.25, 0.45) * (1 - i / 14), at))
    parts.append(grit(rng, 0.05, 0.6, 120, 0.08, low=5000))
    return finish(mix(*parts), 0.95, fade=0.15)


# --- Players ----------------------------------------------------------------------
#
# Steps and digging happen up to six times a second, so they're short and quieter
# than the rest (peak_db).

def step(seed):
    """A small sneaker on gritty cave floor: a soft, low tap and a little crunch."""
    rng = np.random.default_rng(seed)
    pitch = rng.uniform(0.85, 1.15)
    return finish(mix(
        burst(rng, 0.06, 0.012, low=60, high=500 * pitch, amp=1.0),
        mode(110 * pitch, 0.02, 0.08, 0.4),
        grit(rng, 0.008, 0.07, 1400, 0.35, low=1800, high=7000),
    ), 0.11, peak_db=-10, fade=0.03)


def swish(rng, length, low, high, grit=0.06, amp=1.0, delay=0.0):
    """A soft \"fff\" of moving air or loose earth: noise that swells and fades,
    with a few papery grains in it, like a moth's wing beat."""
    t = seconds(length)
    env = np.sin(np.pi * t / length) ** 2
    air = band(rng.standard_normal(len(t)), low, high)
    grains = band(rng.standard_normal(len(t)), 1200, 4500) * (rng.random(len(t)) < grit)
    out = (air + grains * 1.5) * env
    return shift(out * amp / np.abs(out).max(), delay)


def dig(seed):
    """Digging without moving (a reach): a soft swish of earth scooped aside, a
    little fuller than walking, with a faint, low thump under the start. Each seed
    differs in length, colour and grit."""
    rng = np.random.default_rng(seed)
    length = rng.uniform(0.14, 0.19)
    parts = [swish(rng, length, rng.uniform(200, 320), rng.uniform(2200, 3200), grit=rng.uniform(0.05, 0.1)),
             burst(rng, 0.06, 0.012, low=50, high=250, amp=rng.uniform(0.25, 0.4))]
    if rng.random() < 0.5:  # sometimes a second, smaller swish as the earth settles
        parts.append(swish(rng, length * 0.5, 300, 2500, amp=0.35, delay=length * 0.55))
    return finish(mix(*parts), length * 1.1, peak_db=-10, fade=0.03)


def dig_walk(seed):
    """Walking into dirt, step after step: one soft, quick swish of loose earth
    brushed aside, quiet so a long tunnel doesn't grate. The seeds differ in
    length, colour and grit, so a run of them doesn't repeat."""
    rng = np.random.default_rng(seed)
    length = rng.uniform(0.08, 0.12)
    out = swish(rng, length, rng.uniform(250, 400), rng.uniform(2200, 3400), grit=rng.uniform(0.03, 0.08))
    return finish(out, length, peak_db=-14 + rng.uniform(-1.5, 1.0), fade=0.02)


def push():
    """A heavy stone shoved one step: a rough grinding scrape that settles with a low
    thud."""
    rng = np.random.default_rng(171)
    t = seconds(0.22)
    scrape = band(rng.standard_normal(len(t)), 120, 2200)
    scrape *= 0.55 + 0.45 * np.sin(2 * np.pi * (38 + 12 * t / 0.22) * t) ** 2  # stone catching on stone
    scrape *= np.sin(np.pi * t / 0.22) ** 0.8 * 0.6 / np.abs(scrape).max()
    return finish(mix(scrape, mode(72, 0.05, 0.12, 0.8, glide=0.3, delay=0.17),
                      burst(rng, 0.05, 0.01, low=60, high=600, amp=0.5, delay=0.17)), 0.3, peak_db=-3, fade=0.05)


def leash_bump():
    """Bumping into an invisible elastic band: a soft, rubbery boing."""
    rng = np.random.default_rng(173)
    t = seconds(0.25)
    f = 190 * (1 + 0.3 * np.sin(2 * np.pi * 16 * t) * np.exp(-t / 0.07) + 0.15 * np.exp(-t / 0.03))
    tone = np.sin(2 * np.pi * np.cumsum(f) / RATE)
    tone = (tone + 0.3 * np.sin(4 * np.pi * np.cumsum(f) / RATE)) * np.minimum(1, t / 0.004) * np.exp(-t / 0.07)
    return finish(mix(tone, burst(rng, 0.04, 0.008, low=60, high=400, amp=0.4)), 0.25, peak_db=-4, fade=0.05)


def fizz(rng, length, amp):
    """A fuse burning: hissing, sputtering noise with little crackles. Seamless when
    looped: everything in it wraps round from the end to the start."""
    n = int(length * RATE)
    hiss = band(rng.standard_normal(n), 2200, 9000)                          # band() wraps round
    sputter = band(rng.standard_normal(n), None, 9)
    hiss *= 0.6 + 0.4 * sputter / np.abs(sputter).max()
    crackle = np.zeros(n)
    for i in np.nonzero(rng.random(n) < 45 / RATE)[0]:
        g = rng.integers(15, 60)
        grain = rng.standard_normal(g) * np.exp(-np.arange(g) / (g / 4)) * rng.uniform(0.5, 1.5)
        idx = (i + np.arange(g)) % n
        crackle[idx] += grain
    crackle = band(crackle, 1500, 10000)
    out = hiss / np.abs(hiss).max() + crackle / np.abs(crackle).max() * 0.8
    return out * amp / np.abs(out).max()


def fuse_loop():
    """The fuse of lit dynamite, fizzing (loops while any lit dynamite is on screen)."""
    x = fizz(np.random.default_rng(177), 1.5, 1.0)
    return x * 10 ** (-9 / 20) / np.abs(x).max()


def dynamite_place():
    """Dynamite set down: a light wooden tap, a match struck, and the fuse catching
    with a fizz."""
    rng = np.random.default_rng(179)
    t = seconds(0.07)
    strike = band(rng.standard_normal(len(t)), 1800, 9000) * ((rng.random(len(t)) < 0.3) * 0.8 + 0.2)
    strike = band(strike, 1500, 10000) * np.sin(np.pi * t / 0.07) * 0.8
    strike /= np.abs(strike).max()
    whoosh = burst(rng, 0.12, 0.04, low=200, high=2500, amp=0.45, delay=0.13)
    catch = fizz(rng, 0.25, 0.4) * np.minimum(1, seconds(0.25) / 0.05)
    return finish(mix(
        mode(720, 0.012, 0.06, 0.7), mode(1450, 0.006, 0.04, 0.35),           # the tap
        burst(rng, 0.02, 0.003, low=1000, high=5000, amp=0.3),
        shift(strike * 0.75, 0.07),
        whoosh,
        shift(catch, 0.15),
    ), 0.4, peak_db=-2, fade=0.08)


def lantern_light():
    """An oil lantern being lit: a soft whoomph of the flame catching, then a warm
    bell chime."""
    rng = np.random.default_rng(181)
    t = seconds(0.25)
    noise = rng.standard_normal(len(t))
    whoomph = band(noise, 80, 700) * (1 - np.exp(-t / 0.03)) * np.exp(-t / 0.08)
    whoomph += band(noise, 700, 2500) * 0.3 * np.exp(-t / 0.05)
    whoomph *= 0.8 / np.abs(whoomph).max()
    return finish(mix(
        whoomph,
        chime_note(784, 0.55, delay=0.09, decay=0.35, length=0.8),           # G5
        chime_note(1175, 0.35, delay=0.12, decay=0.3, length=0.7),           # D6
    ), 0.8, peak_db=-2, fade=0.2)


def lantern_out():
    """An oil lantern going out: the flame splutters twice and dies in a soft puff, a
    low, dull chime under it."""
    rng = np.random.default_rng(182)
    return finish(mix(
        burst(rng, 0.05, 0.015, low=400, high=2500, amp=0.3),
        burst(rng, 0.05, 0.015, low=400, high=2500, amp=0.25, delay=0.09),
        burst(rng, 0.3, 0.08, low=120, high=1200, amp=0.7, delay=0.18),      # the puff
        chime_note(392, 0.3, delay=0.18, decay=0.2, length=0.4),             # G4
    ), 0.6, peak_db=-5, fade=0.15)


def death_poof():
    """A buddy vanishing in a puff: a startled boing, a soft puff, and a little
    whistle falling away. Comical, not violent."""
    rng = np.random.default_rng(183)
    t = seconds(0.14)
    f = 300 * (1 + 0.9 * np.minimum(1, t / 0.04)) * (1 + 0.08 * np.sin(2 * np.pi * 22 * t))
    boing = np.sin(2 * np.pi * np.cumsum(f) / RATE) * np.minimum(1, t / 0.003) * np.exp(-t / 0.05)
    t2 = seconds(0.4)
    wf = 1500 * 2 ** (-1.7 * t2 / 0.4) * (1 + 0.02 * np.sin(2 * np.pi * 7 * t2))
    whistle = np.sin(2 * np.pi * np.cumsum(wf) / RATE) * np.minimum(1, t2 / 0.02) * (1 - t2 / 0.4) * 0.3
    return finish(mix(
        boing * 0.7,
        burst(rng, 0.25, 0.07, low=150, high=1800, amp=0.7, delay=0.05),     # the puff
        shift(whistle, 0.16),
    ), 0.6, peak_db=-2, fade=0.08)


def respawn():
    """A buddy coming back: twinkling chimes running quickly up, ending in a bright
    ping."""
    rng = np.random.default_rng(187)
    notes = [1047, 1319, 1568, 2093, 2637, 3136]                             # C6 E6 G6 C7 E7 G7
    parts = [chime_note(f, 0.35 + 0.06 * i, delay=0.035 * i, decay=0.08) for i, f in enumerate(notes)]
    parts.append(chime_note(4186, 0.6, delay=0.035 * len(notes), decay=0.25))  # C8
    parts.append(grit(rng, 0.0, 0.5, 120, 0.08, low=6000, high=14000))
    return finish(mix(*parts), 0.8, peak_db=-2, fade=0.2)


def exit_enter():
    """Stepping through the glowing archway: a shimmering whoosh rising through the
    light, glittering chimes trailing off behind."""
    rng = np.random.default_rng(191)
    length = 1.0
    t = seconds(0.6)
    noise = rng.standard_normal(len(t))
    # The whoosh: noise through a band that sweeps up, by crossfading bands.
    bands = [band(noise, lo, lo * 2.2) for lo in (400, 900, 2000, 4500)]
    pos = np.clip(t / 0.45, 0, 1) * (len(bands) - 1)
    whoosh = sum(b * np.clip(1 - np.abs(pos - i), 0, 1) for i, b in enumerate(bands))
    whoosh *= np.minimum(1, t / 0.03) * np.sin(np.pi * np.clip(0.15 + 0.85 * t / 0.6, 0, 1)) ** 0.8
    whoosh *= 0.6 / np.abs(whoosh).max()
    parts = [whoosh]
    for i in range(9):
        at = 0.25 + i * 0.07 + rng.uniform(0, 0.03)
        parts.append(chime_note(rng.choice([1568, 2093, 2349, 2637, 3136, 3520]), 0.35 * (1 - i / 11), delay=at,
                                decay=0.12))
    parts.append(grit(rng, 0.2, 0.75, 140, 0.08, low=6000, high=14000))
    return finish(mix(*parts), length, peak_db=-2, fade=0.25)


# --- Enemies ----------------------------------------------------------------------

def glimmerbug_patter(seed):
    """A shiny beetle scuttling one step: the rapid pattering of many tiny feet,
    three at a time (a beetle walks on a tripod of legs), each a tiny, dry tick on
    stone, with the faintest scrape underneath. It runs through the whole step,
    so one step leads into the next."""
    rng = np.random.default_rng(seed)
    length = 0.17
    parts = []
    at = rng.uniform(0, 0.006)
    while at < length - 0.01:
        group = rng.uniform(0.4, 1.0)
        for k in range(3):  # one tripod: three feet, almost together
            foot = at + k * rng.uniform(0.0025, 0.0055)
            a = group * rng.uniform(0.5, 1.0)
            parts.append(burst(rng, 0.004, 0.0005, low=2500, high=10000, amp=a, delay=foot))
            parts.append(mode(rng.uniform(3500, 6500), 0.0015, 0.004, a * 0.35, delay=foot))
        at += rng.uniform(0.016, 0.026)
    t = seconds(length)
    scrape = band(rng.standard_normal(len(t)), 3000, 9000) * np.sin(np.pi * t / length) * 0.04
    return finish(mix(scrape, *parts), length, peak_db=-6, fade=0.015)


def flutter_flap(seed):
    """A moth on the wing: a few slow, soft, papery wing beats, each a little
    \"fff\" of air that swells and fades; the beats differ a little in strength and
    timing."""
    rng = np.random.default_rng(seed)
    length = 0.5
    parts = []
    at = rng.uniform(0.0, 0.03)
    while at < length - 0.12:
        beat = rng.uniform(0.09, 0.12)
        t = seconds(beat)
        env = np.sin(np.pi * t / beat) ** 2
        air = band(rng.standard_normal(len(t)), rng.uniform(250, 400), rng.uniform(2500, 3500))
        paper = band(rng.standard_normal(len(t)), 1500, 5000) * (rng.random(len(t)) < 0.06)
        parts.append(shift((air + paper * 1.5) * env * rng.uniform(0.6, 1.0), at))
        at += rng.uniform(0.13, 0.16)
    return finish(mix(*parts), length, peak_db=-11, fade=0.05)


def termite_walk(seed):
    """A termite on the move: its mandibles clicking, \"chk-chk\", with a little
    scratchy chitter."""
    rng = np.random.default_rng(seed)
    parts = []
    for i, at in enumerate([0.0, 0.055 + rng.uniform(-0.01, 0.01)]):
        a = 1.0 if i == 0 else 0.8
        f = rng.uniform(1700, 2200)
        parts.append(mode(f, 0.006, 0.04, a, delay=at))                      # the snap of the jaws
        parts.append(mode(f * 2.3, 0.004, 0.03, a * 0.5, delay=at))
        parts.append(burst(rng, 0.015, 0.002, low=1500, high=7000, amp=a * 0.7, delay=at))
    t = seconds(0.12)
    chitter = band(rng.standard_normal(len(t)), 3000, 8000) * (0.5 + 0.5 * np.sign(np.sin(2 * np.pi * 70 * t)))
    chitter *= np.sin(np.pi * t / 0.12) * 0.25 / np.abs(chitter).max()
    parts.append(shift(chitter, 0.01))
    return finish(mix(*parts), 0.14, peak_db=-4, fade=0.02)


def voice(syllables, rng, vibrato=0.025, jitter=0.02):
    """A cartoon creature's voice (FOF synthesis): a buzz of glottal pulses, each
    ringing the mouth's resonances (formants) as they are at that moment, so the
    vowel can glide. syllables: (start, length, pitch from, pitch to, [(time 0..1,
    formants [(freq, bandwidth, amp)], loudness)]). vibrato and jitter make it
    sound alive; without them it's a steady, robotic buzz."""
    end = max(start + length for start, length, *_ in syllables)
    out = np.zeros(int((end + 0.05) * RATE))
    for start, length, f0, f1, shape in syllables:
        t = 0.0
        while t < length:
            u = t / length
            # Where we are between the shape's keyframes.
            k = max(i for i, key in enumerate(shape) if key[0] <= u + 1e-9)
            k2 = min(k + 1, len(shape) - 1)
            span = max(shape[k2][0] - shape[k][0], 1e-9)
            w = min(1.0, (u - shape[k][0]) / span) if k2 != k else 0.0
            formants = [tuple(a * (1 - w) + b * w for a, b in zip(fa, fb)) for fa, fb in zip(shape[k][1], shape[k2][1])]
            loud = shape[k][2] * (1 - w) + shape[k2][2] * w
            at = int((start + t) * RATE)
            g = seconds(0.03)
            grain = sum(amp * np.sin(2 * np.pi * f * g) * np.exp(-np.pi * bw * g) for f, bw, amp in formants)
            grain *= np.minimum(1, g / 0.0008) * loud
            out[at:at + len(grain)] += grain[:len(out) - at]
            pitch = (f0 * (1 - u) + f1 * u) * (1 + vibrato * np.sin(2 * np.pi * 5.5 * (start + t)))
            t += 1 / pitch * (rng.uniform(1 - jitter, 1 + jitter) if jitter else 1.0)  # a little roughness
    return out


# Mouth shapes (formants: frequency, bandwidth, loudness).
VOWEL_Y = [(320, 80, 1.0), (2100, 120, 0.4), (2900, 160, 0.15)]
VOWEL_A = [(780, 90, 1.0), (1250, 110, 0.6), (2600, 160, 0.2)]
NASAL_M = [(260, 60, 0.7), (1000, 200, 0.08), (2300, 250, 0.03)]


def breath(rng, length, amp, delay=0.0):
    """A breathy \"h\": soft noise shaped like an open mouth."""
    t = seconds(length)
    out = band(rng.standard_normal(len(t)), 500, 3500) * np.sin(np.pi * t / length) ** 1.5
    return shift(out * amp / np.abs(out).max(), delay)


def nibbler_eat():
    """A Nibbler eating a gem: a greedy \"nom\" with a glassy crunch."""
    rng = np.random.default_rng(193)
    nom = [(0.0, NASAL_M, 0.5), (0.2, VOWEL_A, 1.0), (0.65, VOWEL_A, 0.9), (1.0, NASAL_M, 0.2)]
    out = voice([(0.0, 0.16, 210, 260, nom)], rng)
    crunch = mix(*(burst(rng, 0.02, 0.003, low=2500, high=10000, amp=rng.uniform(0.3, 0.6), delay=0.1 + i * 0.022)
                   for i in range(5)))
    crunch = mix(crunch, *(mode(rng.uniform(3000, 5000), 0.01, 0.05, 0.15, delay=0.1 + i * 0.03) for i in range(3)))
    return finish(mix(out / np.abs(out).max(), crunch), 0.35, peak_db=-2, fade=0.06)


def diamond_smash(chime):
    """A boulder smashing a diamond: a hard crack, glass shattering into a spray of
    tinkling shards, and the diamond's ring cut short."""
    rng = np.random.default_rng(197)
    parts = [burst(rng, 0.05, 0.006, low=1500, amp=1.0), mode(180, 0.03, 0.12, 0.5, glide=0.5)]
    for i in range(14):  # shards
        at = 0.01 + rng.uniform(0, 0.35) * (i / 14) ** 0.7
        a = rng.uniform(0.15, 0.4) * (1 - i / 20)
        parts.append(bell(rng.uniform(2500, 6500), 0.03, 0.12, a, delay=at))
    parts.append(shift(pitched(chime, 5)[:int(0.06 * RATE)] * 0.4, 0.0))  # the diamond's own ring, cut off
    parts.append(grit(rng, 0.02, 0.4, 500, 0.15, low=5000, high=14000))
    return finish(mix(*parts), 0.5, peak_db=-2, fade=0.12)


# --- Collecting -------------------------------------------------------------------

def chime_note(freq, amp, delay=0.0, decay=0.22, length=0.5):
    """One bright, glassy note: a ringing tone with a few overtones and a soft tick
    at the start."""
    return mix(
        mode(freq, decay, length, amp, delay=delay),
        mode(freq * 2, decay * 0.5, length, amp * 0.28, delay=delay),
        mode(freq * 3.01, decay * 0.25, length, amp * 0.12, delay=delay),
        mode(freq * 4.2, decay * 0.1, length * 0.5, amp * 0.08, delay=delay),
    )


def collect_emerald():
    """Picking up an emerald: a bright two-note chime going up."""
    return finish(mix(chime_note(1319, 0.8), chime_note(1976, 1.0, delay=0.065)), 0.35, fade=0.1)


def collect_diamond():
    """Picking up a diamond: a quick, sparkling run of four notes going up, richer
    than the emerald's (each note doubled, a hair apart), with glitter at the end."""
    rng = np.random.default_rng(151)
    parts = []
    for i, freq in enumerate([1568, 1976, 2349, 3136]):  # G6 B6 D7 G7
        at = i * 0.05
        amp = 0.7 + 0.1 * i
        parts.append(chime_note(freq, amp, delay=at, decay=0.18 + 0.08 * (i == 3)))
        parts.append(chime_note(freq * 1.004, amp * 0.6, delay=at + 0.004, decay=0.18))
    parts.append(grit(rng, 0.15, 0.4, 160, 0.1, low=6000, high=14000))
    return finish(mix(*parts), 0.6, fade=0.15)


def collect_key():
    """Picking up an iron key: a metallic jingle of the key on its ring, then a short
    happy chime."""
    rng = np.random.default_rng(157)
    parts = []
    for i in range(4):  # the key and its ring tapping together
        at = i * 0.028 + rng.uniform(0, 0.01)
        a = 0.6 * (1 - 0.15 * i)
        for ratio, d, aa in [(1, 0.05, 1), (2.32, 0.03, 0.6), (3.87, 0.02, 0.4), (5.6, 0.012, 0.3)]:
            parts.append(mode(rng.uniform(2300, 2700) * ratio / 1.5, d, 0.15, a * aa, delay=at))
        parts.append(burst(rng, 0.01, 0.0015, low=4000, amp=a * 0.4, delay=at))
    parts.append(chime_note(1175, 0.6, delay=0.14, decay=0.12))  # D6
    parts.append(chime_note(1568, 0.75, delay=0.2, decay=0.16))  # G6
    return finish(mix(*parts), 0.4, fade=0.1)


def boing(freq, length, amp, delay=0.0, bend=0.3):
    """A cheeky plucked note that bends up: a warm tone (a few harmonics) rising by
    bend over the note, plucked hard and dying away."""
    t = seconds(length)
    f = freq * (1 + bend * (1 - np.exp(-t / (length * 0.3))))
    phase = 2 * np.pi * np.cumsum(f) / RATE
    tone = np.sin(phase) + 0.45 * np.sin(2 * phase) + 0.2 * np.sin(3 * phase) + 0.08 * np.sin(4 * phase)
    env = np.minimum(1, t / 0.003) * np.exp(-t / (length * 0.3))
    return shift(tone * env * amp / 1.5, delay)


def collect_dynamite():
    """Picking up dynamite: a papery rustle, a soft wooden clack, and a cheeky
    plucked note bending up."""
    rng = np.random.default_rng(163)
    t = seconds(0.09)
    rustle = band(rng.standard_normal(len(t)), 1200, 7000) * (0.4 + 0.6 * (rng.random(len(t)) < 0.15))
    rustle = band(rustle, 1000, 8000) * np.sin(np.pi * t / 0.09)
    rustle *= 0.35 / np.abs(rustle).max()
    clack = mix(mode(880, 0.012, 0.06, 0.6, delay=0.06), mode(1740, 0.006, 0.04, 0.3, delay=0.06),
                burst(rng, 0.01, 0.002, low=1500, high=6000, amp=0.3, delay=0.06))
    return finish(mix(rustle, clack * 0.7, boing(392, 0.26, 1.0, delay=0.085, bend=0.33)), 0.35, fade=0.08)


# --- Terrain ----------------------------------------------------------------------

def crumble():
    """Old bricks crumbling: a dry crack, then grit and small stones trickling out."""
    rng = np.random.default_rng(111)
    return finish(mix(
        burst(rng, 0.04, 0.006, low=700, high=8000, amp=0.9),
        mode(160, 0.04, 0.2, 0.5, glide=0.3),
        grit(rng, 0.02, 0.55, 700, 0.45, low=1200, high=7000),
        pebbles(rng, 6, 0.06, 0.4, 0.3),
    ), 0.6, fade=0.12)


def ghost_reveal():
    """A hidden wall appearing: a hollow knock, and a soft, wavering shimmer that
    swells and fades, more curious than scary."""
    rng = np.random.default_rng(113)
    t = seconds(0.6)
    swell = np.sin(np.pi * np.clip(t / 0.55, 0, 1)) ** 2
    vibrato = 1 + 0.012 * np.sin(2 * np.pi * 6 * t)
    shimmer = sum(a * np.sin(2 * np.pi * np.cumsum(f * vibrato) / RATE)
                  for f, a in [(523, 0.5), (659, 0.35), (784, 0.25), (1568, 0.08)])
    return finish(mix(
        mode(190, 0.05, 0.25, 0.8, glide=0.05),                              # knock
        mode(370, 0.03, 0.2, 0.35),
        burst(rng, 0.02, 0.003, low=800, high=4000, amp=0.3),
        shimmer * swell * 0.35,
    ), 0.6, fade=0.1)


def sink():
    """Something heavy plopping into wet sand and sliding down: a soft plop, a sandy
    hiss and a gloopy sigh."""
    rng = np.random.default_rng(117)
    t = seconds(0.6)
    sigh = band(rng.standard_normal(len(t)), 80, 700) * np.exp(-((t - 0.25) / 0.16) ** 2)
    sigh *= 0.35 / np.abs(sigh).max()
    return finish(mix(
        mode(140, 0.06, 0.3, 0.9, glide=0.6),                                # plop
        burst(rng, 0.35, 0.07, low=900, high=5000, amp=0.3),                 # sand
        bubble(220, 0.12, 0.3, delay=0.05, rise=-0.4),
        sigh,
    ), 0.6, fade=0.12)


def goo_swallow():
    """Thick slime gulping something down: a deep gloopy gulp and a few bubbles."""
    rng = np.random.default_rng(119)
    t = seconds(0.25)
    f = 170 - 90 * t / 0.25
    gulp = np.sin(2 * np.pi * np.cumsum(f) / RATE) * np.sin(np.pi * t / 0.25) ** 1.5
    return finish(mix(
        gulp * 0.9,
        band(rng.standard_normal(len(t)), 100, 900) * np.sin(np.pi * t / 0.25) ** 2 * 0.08,
        bubble(380, 0.06, 0.5, delay=0.2),
        bubble(520, 0.05, 0.35, delay=0.3),
        bubble(300, 0.07, 0.4, delay=0.38),
        bubble(640, 0.04, 0.2, delay=0.47),
    ), 0.6, fade=0.08)


def prism_transform():
    """Something changing as it passes through the prism: a shimmering sweep rising
    through the glass, ending in a bright sparkle."""
    rng = np.random.default_rng(121)
    t = seconds(0.5)
    f = 500 * 2 ** (1.6 * t / 0.5)
    env = np.minimum(1, t / 0.05) * (1 - t / 0.5) ** 0.5
    sweep = sum(a * np.sin(2 * np.pi * np.cumsum(f * r) / RATE) for r, a in [(1, 1), (1.006, 0.8), (2, 0.4), (3.01, 0.2)])
    parts = [sweep * env * 0.3]
    for i, freq in enumerate([1568, 2093, 2637, 3136]):
        parts.append(bell(freq, 0.12, 0.4, 0.35 - i * 0.05, delay=0.38 + i * 0.045))
    parts.append(grit(rng, 0.05, 0.6, 80, 0.06, low=6000, rising=True))
    return finish(mix(*parts), 0.85, fade=0.15)


def moss_drip():
    """A drop of glowing slime pulling loose: a short stretchy creak, then a wet plip."""
    t = seconds(0.08)
    stretch = np.sin(2 * np.pi * np.cumsum(300 + 500 * t / 0.08) / RATE) * np.sin(np.pi * t / 0.08) * 0.25
    return finish(mix(stretch, bubble(700, 0.05, 1.0, delay=0.07, rise=1.4)), 0.3)


def moss_splash():
    """A blob of slime splatting onto stone: a wet splat with a faint fizz."""
    rng = np.random.default_rng(127)
    return finish(mix(
        burst(rng, 0.12, 0.02, low=250, high=3500, amp=0.9),
        mode(120, 0.04, 0.2, 0.6, glide=0.5),
        bubble(500, 0.05, 0.3, delay=0.04),
        bubble(820, 0.04, 0.2, delay=0.09),
        grit(rng, 0.03, 0.35, 900, 0.12, low=4000),                          # the fizz
    ), 0.4, fade=0.1)


def moss_creep(seed):
    """Glowmoss starting to creep into the next cell: a soft, slimy squelch that
    swells and stretches, with a slow gloopy glide up and a couple of small wet pops.
    Quiet: a big patch of moss does it often."""
    rng = np.random.default_rng(seed)
    length = 0.45
    t = seconds(length)
    swell = np.sin(np.pi * np.clip(t / length, 0, 1)) ** 1.5
    squelch = band(rng.standard_normal(len(t)), 120, 1400) * swell
    squelch *= (0.7 + 0.3 * np.sin(2 * np.pi * rng.uniform(9, 14) * t)) * 0.5 / np.abs(squelch).max()
    f = rng.uniform(140, 180) * (1 + 0.8 * t / length)
    gloop = np.sin(2 * np.pi * np.cumsum(f) / RATE) * swell * 0.35
    return finish(mix(
        squelch,
        gloop,
        bubble(rng.uniform(380, 520), 0.05, 0.3, delay=rng.uniform(0.12, 0.2)),
        bubble(rng.uniform(600, 800), 0.04, 0.2, delay=rng.uniform(0.25, 0.32)),
    ), length, peak_db=-7.0, fade=0.1)


def moss_harden_gems(chime):
    """Glowmoss crystallising into emeralds: crackling like ice forming, faster and
    faster, ending in a chord of the emerald's chime."""
    rng = np.random.default_rng(131)
    parts = [grit(rng, 0.0, 0.6, 900, 0.4, low=3000, high=12000, rising=True)]
    t = seconds(0.6)
    parts.append(np.sin(2 * np.pi * np.cumsum(900 * 2 ** (t / 0.6)) / RATE) * (t / 0.6) ** 2 * 0.12)
    for i, semis in enumerate([0, 4, 7, 12]):
        parts.append(shift(pitched(chime, semis) * (0.5 - i * 0.06), 0.58 + i * 0.06))
    return finish(mix(*parts), 1.2, fade=0.2)


def moss_harden_stone():
    """Soft moss setting into rock: a low grinding creak, then a dull heavy thunk."""
    rng = np.random.default_rng(137)
    t = seconds(0.75)
    grind = band(rng.standard_normal(len(t)), 60, 900)
    grind *= (0.6 + 0.4 * np.sin(2 * np.pi * 23 * t)) * np.sin(np.pi * t / 0.75) * 0.5 / np.abs(grind).max()
    creak_f = 210 - 50 * t / 0.75
    creak = np.sign(np.sin(2 * np.pi * np.cumsum(creak_f) / RATE)) * (0.5 + 0.5 * np.sin(2 * np.pi * 31 * t))
    creak = band(creak, 150, 1500) * np.sin(np.pi * t / 0.75) ** 2 * 0.12
    thunk = mix(mode(55, 0.12, 0.45, 1.0, glide=0.4), mode(110, 0.05, 0.3, 0.4),
                burst(rng, 0.06, 0.01, low=150, high=1500, amp=0.5))
    return finish(mix(grind, creak, shift(thunk, 0.72)), 1.2, fade=0.15)


# --- Doors, the exit, the clock, the level's end and the menus -----------------------

def note(name):
    """The frequency of a note such as "C5" or "F#4" (A4 = 440 Hz)."""
    names = {"C": -9, "C#": -8, "D": -7, "D#": -6, "E": -5, "F": -4, "F#": -3, "G": -2, "G#": -1, "A": 0,
             "A#": 1, "B": 2}
    return 440.0 * 2 ** ((names[name[:-1]] + 12 * (int(name[-1]) - 4)) / 12)


def marimba(freq, amp, delay=0.0, length=0.6):
    """A wooden bar struck with a soft mallet: a warm tone with its bright, quickly
    fading overtones (at 4x and 10x, as a tuned bar has) and a soft knock."""
    return mix(
        mode(freq, 0.16, length, amp, delay=delay),
        mode(freq * 3.93, 0.03, length, amp * 0.35, delay=delay),
        mode(freq * 9.7, 0.01, length, amp * 0.12, delay=delay),
    )


def door_open():
    """A key door opening: a heavy iron key turning in the lock (two clicks of the
    wards and a solid clunk as the bolt goes back), then a short creak of old
    hinges."""
    rng = np.random.default_rng(301)
    parts = []
    for at in (0.0, 0.07):  # the wards clicking
        parts.append(burst(rng, 0.02, 0.003, low=2000, high=7000, amp=0.4, delay=at))
        parts.append(mode(rng.uniform(1700, 2100), 0.01, 0.05, 0.35, delay=at))
    parts.append(burst(rng, 0.08, 0.02, low=80, high=900, amp=1.0, delay=0.16))  # the bolt: clunk
    parts.append(mode(170, 0.04, 0.2, 0.9, delay=0.16))
    parts.append(mode(640, 0.02, 0.1, 0.4, delay=0.16))
    # The creak: wood sticking and slipping, ever faster as the door swings.
    length = 0.42
    t = seconds(length)
    rate = 55 + 90 * (t / length) ** 0.7
    phase = np.cumsum(rate) / RATE
    pulses = (np.diff(np.floor(phase), prepend=0) > 0).astype(float) * (0.6 + 0.4 * rng.random(len(t)))
    creak = mix(*(band(pulses, f * 0.8, f * 1.25) * g for f, g in [(900, 1.0), (1500, 0.6), (2600, 0.3)]))
    creak *= np.sin(np.pi * np.minimum(1, t / length)) ** 0.6 * 0.5 / np.abs(creak).max()
    parts.append(shift(creak, 0.3))
    return finish(cave_reverb(mix(*parts), 0.4, 0.08, 0.15, 302), 0.78, peak_db=-3, fade=0.08)


def exit_open():
    """The exit opening: a warm, swelling shimmer of golden light under a rising
    cascade of glittering chimes, ending on a gentle, bright chord."""
    rng = np.random.default_rng(311)
    length = 1.4
    t = seconds(length)
    # The swell: a soft major chord, fading in and out, with a slow shimmer.
    swell = np.sin(np.pi * np.minimum(1, t / length)) ** 2
    pad = sum(np.sin(2 * np.pi * note(n) * t + rng.uniform(0, 6)) * (1 + 0.3 * np.sin(2 * np.pi * 5.5 * t + i))
              for i, n in enumerate(["C4", "E4", "G4", "C5"]))
    shimmer = band(rng.standard_normal(len(t)), 3000, 9000) * swell * 0.15
    parts = [pad * swell * 0.25, shimmer]
    # The cascade of chimes, rising through a bright scale.
    for i, n in enumerate(["G5", "A5", "C6", "D6", "E6", "G6", "A6", "C7"]):
        parts.append(chime_note(note(n), 0.5 + 0.05 * i, delay=0.08 + i * 0.075, decay=0.3, length=0.8))
    for n in ["C6", "E6", "G6"]:  # the final chord
        parts.append(chime_note(note(n), 0.5, delay=0.75, decay=0.45, length=0.65))
    return finish(cave_reverb(mix(*parts), 0.8, 0.25, 0.25, 312), length, peak_db=-2, fade=0.3)


def level_complete():
    """The "well done" jingle: a happy run up on marimba with bright bells on top,
    and a triumphant final chord that rings out."""
    beat = 0.12
    melody = [("C5", 0), ("E5", 1), ("G5", 2), ("C6", 3), ("G5", 4.5), ("C6", 5), ("E6", 6)]
    parts = []
    for n, at in melody:
        parts.append(marimba(note(n), 0.8, delay=at * beat))
        parts.append(bell(note(n) * 2, 0.15, 0.4, 0.15, delay=at * beat))
    end = 7 * beat
    for n in ["C5", "E5", "G5", "C6", "E6"]:  # the final chord, rolled a little
        i = ["C5", "E5", "G5", "C6", "E6"].index(n)
        parts.append(marimba(note(n), 0.7, delay=end + i * 0.015, length=1.6))
        parts.append(chime_note(note(n) * 2, 0.25, delay=end + i * 0.015, decay=0.6, length=1.6))
    parts.append(bell(note("C7"), 0.5, 1.5, 0.2, delay=end + 0.1))
    return finish(cave_reverb(mix(*parts), 1.0, 0.25, 0.2, 321), 2.4, peak_db=-2, fade=0.6)


def wobbly(freq, length, amp, delay=0.0, drop=0.0, wobble=0.02):
    """A soft, slightly sad note: a round tone with a slow wobble, sagging by drop
    over its length."""
    t = seconds(length)
    f = freq * (1 - drop * t / length) * (1 + wobble * np.sin(2 * np.pi * 6 * t))
    phase = 2 * np.pi * np.cumsum(f) / RATE
    tone = np.sin(phase) + 0.3 * np.sin(2 * phase) + 0.1 * np.sin(3 * phase)
    env = np.minimum(1, t / 0.015) * np.exp(-t / (length * 0.6))
    return shift(tone * env * amp, delay)


def level_failed():
    """The \"oh no\" jingle: a few descending, wobbly notes, sad but friendly,
    ending in a soft, comical plonk."""
    parts = []
    for i, (n, length) in enumerate([("G4", 0.28), ("F#4", 0.28), ("F4", 0.28), ("E4", 0.7)]):
        parts.append(wobbly(note(n), length, 0.7, delay=i * 0.27, drop=0.04 if i == 3 else 0.0,
                            wobble=0.035 if i == 3 else 0.02))
    parts.append(boing(note("C3"), 0.35, 0.6, delay=1.42, bend=-0.15))  # plonk
    return finish(cave_reverb(mix(*parts), 0.6, 0.15, 0.15, 331), 2.0, peak_db=-5, fade=0.25)


def drive_step(rng, at, amp):
    """One step of a floppy drive's head: a hard little clack, the thunk of the
    mechanism and the metal case ringing briefly."""
    return mix(mode(170, 0.009, 0.05, amp * 0.8, glide=0.3, delay=at),
               mode(640, 0.012, 0.05, amp * 0.45, delay=at),
               mode(rng.uniform(1050, 1250), 0.004, 0.03, amp * 0.5, delay=at),
               burst(rng, 0.01, 0.0015, low=2000, high=9000, amp=amp * 0.7, delay=at))


def disk_drive():
    """An Amiga's floppy drive loading a program: the motor spinning up and humming,
    the head seeking (steps so quick they blur into a grinding rattle), then
    stepping track by track with a loud clack each, and a short seek in between."""
    rng = np.random.default_rng(907)
    length = 2.5
    t = seconds(length)
    spin = np.minimum(1, t / 0.15)
    hum = (np.sin(2 * np.pi * 47 * t) + 0.5 * np.sin(2 * np.pi * 94 * t) + 0.25 * np.sin(2 * np.pi * 141 * t))
    whirr = band(rng.standard_normal(len(t)), 250, 900)
    whirr /= np.abs(whirr).max()
    motor = spin * (0.07 * hum + 0.05 * whirr)
    parts = [motor]
    # Seeking to the start of the program, then reading track after track.
    steps = [0.06 + 0.004 * i for i in range(16)]
    at = 0.3
    while at < length - 0.15:
        steps.append(at)
        if 1.05 < at < 1.3:  # a short seek on the way
            steps += [at + 0.05 + 0.004 * i for i in range(7)]
            at += 0.1
        at += rng.uniform(0.17, 0.24)
    for at in steps:
        parts.append(drive_step(rng, at, rng.uniform(0.8, 1.0)))
    return finish(mix(*parts), length, peak_db=-3.0, fade=0.08)


def clock_tick():
    """A single crisp tick of a small wooden clock, slightly urgent."""
    rng = np.random.default_rng(341)
    return finish(mix(
        burst(rng, 0.02, 0.0015, low=2500, high=9000, amp=0.6),
        mode(2400, 0.006, 0.04, 0.6),
        mode(950, 0.012, 0.05, 0.5),
    ), 0.08, peak_db=-6, fade=0.02)


def time_up():
    """Time's up: an alarm clock bell rattling briefly, then a deflating cartoon
    \"wah-wah\" on a muted horn."""
    rng = np.random.default_rng(351)
    parts = []
    at = 0.0
    while at < 0.42:  # the striker hammering the bell
        parts.append(bell(2300, 0.05, 0.12, rng.uniform(0.35, 0.5), delay=at))
        at += 1 / 24
    # The wah-wah: a buzzy horn note through a mute that opens and closes.
    for i, (f0, f1, start, length) in enumerate([(233, 220, 0.5, 0.22), (208, 165, 0.74, 0.5)]):
        t = seconds(length)
        f = (f0 + (f1 - f0) * (t / length)) * (1 + 0.025 * np.sin(2 * np.pi * 6 * t) * (i == 1))
        phase = np.cumsum(f) / RATE
        saw = 2 * (phase % 1.0) - 1
        mute = np.sin(np.pi * np.minimum(1, t / (length * 0.9)))  # wah: the mute opens, then closes
        cutoff = 300 + 1500 * mute
        # A one-pole low-pass whose cutoff follows the mute.
        out = np.zeros_like(saw)
        y = 0.0
        for k in range(len(saw)):
            a = 1 - np.exp(-2 * np.pi * cutoff[k] / RATE)
            y += a * (saw[k] - y)
            out[k] = y
        env = np.minimum(1, t / 0.02) * np.minimum(1, (length - t) / 0.06)
        parts.append(shift(out * env * 0.9, start))
    return finish(mix(*parts), 1.2, peak_db=-8, fade=0.1)


def menu_move():
    """Moving between menu items: a tiny soft click, like a pebble tapped on stone."""
    rng = np.random.default_rng(361)
    return finish(mix(
        mode(1900, 0.008, 0.05, 0.8),
        burst(rng, 0.01, 0.001, low=2000, high=8000, amp=0.3),
    ), 0.06, peak_db=-12, fade=0.02)


def menu_select():
    """Choosing a menu item: a bright, short confirmation chime with a little
    sparkle."""
    rng = np.random.default_rng(371)
    return finish(mix(
        chime_note(note("E6"), 0.8, decay=0.08, length=0.3),
        chime_note(note("B6"), 0.8, delay=0.05, decay=0.1, length=0.3),
        burst(rng, 0.15, 0.04, low=6000, high=12000, amp=0.12, delay=0.05),
    ), 0.28, peak_db=-6, fade=0.08)


def menu_back():
    """Going back: a soft, low two-note chime going down."""
    return finish(mix(
        chime_note(note("E5"), 0.8, decay=0.07, length=0.25),
        chime_note(note("A4"), 0.8, delay=0.07, decay=0.09, length=0.2),
    ), 0.24, peak_db=-8, fade=0.06)


def pause():
    """Pausing and resuming: a soft, muffled whoosh with a gentle bell, like time
    being put on hold."""
    rng = np.random.default_rng(381)
    return finish(mix(
        swish(rng, 0.22, 150, 1500, grit=0.0, amp=0.6),
        bell(note("A5"), 0.12, 0.3, 0.45, delay=0.05),
    ), 0.3, peak_db=-8, fade=0.08)


def read_wav(path):
    with wave.open(path) as w:
        data = np.frombuffer(w.readframes(w.getnframes()), np.int16).astype(float) / 32768
        return data.reshape(-1, w.getnchannels()).mean(axis=1)


def write_wav(path, x):
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(np.round(np.clip(x, -1, 1) * 32767).astype("<i2").tobytes())
    print(f"wrote {path} ({len(x) / RATE:.2f} s)")


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "assets", "sfx")
    os.makedirs(folder, exist_ok=True)
    for i in range(3):
        write_wav(os.path.join(folder, f"boulder_land_{i + 1}.wav"), boulder_land(11 + i))
    write_wav(os.path.join(folder, "nut_land.wav"), nut_land())
    chime = read_wav(os.path.join(folder, "emerald_land.wav"))
    write_wav(os.path.join(folder, "nut_crack.wav"), nut_crack(chime))
    write_wav(os.path.join(folder, "explosion.wav"), explosion())
    write_wav(os.path.join(folder, "glimmerbug_burst.wav"), glimmerbug_burst(chime))
    write_wav(os.path.join(folder, "dig_4.wav"), dig(214))
    for name, make in [("door_open", door_open), ("exit_open", exit_open), ("level_complete", level_complete),
                       ("level_failed", level_failed), ("clock_tick", clock_tick), ("time_up", time_up),
                       ("menu_move", menu_move), ("menu_select", menu_select), ("menu_back", menu_back),
                       ("pause", pause), ("disk_drive", disk_drive)]:
        write_wav(os.path.join(folder, name + ".wav"), make())
    for i in range(6):
        write_wav(os.path.join(folder, f"dig_walk_{i + 1}.wav"), dig_walk(231 + i))
    for i in range(3):
        write_wav(os.path.join(folder, f"step_{i + 1}.wav"), step(201 + i))
        write_wav(os.path.join(folder, f"dig_{i + 1}.wav"), dig(211 + i))
        write_wav(os.path.join(folder, f"termite_walk_{i + 1}.wav"), termite_walk(241 + i))
        write_wav(os.path.join(folder, f"flutter_flap_{i + 1}.wav"), flutter_flap(251 + i))
    write_wav(os.path.join(folder, "push.wav"), push())
    write_wav(os.path.join(folder, "leash_bump.wav"), leash_bump())
    write_wav(os.path.join(folder, "dynamite_place.wav"), dynamite_place())
    write_wav(os.path.join(folder, "fuse_loop.wav"), fuse_loop())
    write_wav(os.path.join(folder, "lantern_light.wav"), lantern_light())
    write_wav(os.path.join(folder, "lantern_out.wav"), lantern_out())
    write_wav(os.path.join(folder, "death_poof.wav"), death_poof())
    write_wav(os.path.join(folder, "respawn.wav"), respawn())
    write_wav(os.path.join(folder, "exit_enter.wav"), exit_enter())
    for i in range(3):
        write_wav(os.path.join(folder, f"glimmerbug_patter_{i + 1}.wav"), glimmerbug_patter(221 + i))
    write_wav(os.path.join(folder, "nibbler_eat.wav"), nibbler_eat())
    write_wav(os.path.join(folder, "diamond_smash.wav"), diamond_smash(chime))
    write_wav(os.path.join(folder, "collect_emerald.wav"), collect_emerald())
    write_wav(os.path.join(folder, "collect_diamond.wav"), collect_diamond())
    write_wav(os.path.join(folder, "collect_key.wav"), collect_key())
    write_wav(os.path.join(folder, "collect_dynamite.wav"), collect_dynamite())
    write_wav(os.path.join(folder, "crumble.wav"), crumble())
    write_wav(os.path.join(folder, "ghost_reveal.wav"), ghost_reveal())
    write_wav(os.path.join(folder, "sink.wav"), sink())
    write_wav(os.path.join(folder, "goo_swallow.wav"), goo_swallow())
    write_wav(os.path.join(folder, "prism_transform.wav"), prism_transform())
    write_wav(os.path.join(folder, "moss_drip.wav"), moss_drip())
    write_wav(os.path.join(folder, "moss_splash.wav"), moss_splash())
    for i in range(3):
        write_wav(os.path.join(folder, f"moss_creep_{i + 1}.wav"), moss_creep(141 + i))
    write_wav(os.path.join(folder, "moss_harden_gems.wav"), moss_harden_gems(chime))
    write_wav(os.path.join(folder, "moss_harden_stone.wav"), moss_harden_stone())


if __name__ == "__main__":
    main()
