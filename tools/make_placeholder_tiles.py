"""
make_placeholder_tiles.py - Draws the placeholder sprite sheet, assets/graphics/tiles.png.

Programmer art so the game is playable and readable until real art exists. The sheet
is 48x48 sprites, 8 per row, in the order of the Sprite enum in src/game/tileset.h --
an artist can replace tiles.png as long as that order and size stay.

The style is cartoon-arcade: every shape is a signed distance function, drawn at 4x
size and scaled down, so edges are smooth. Objects get cel shading from a five-tone
ramp whose hue shifts (shadows lean blue-violet, highlights warm yellow), a coloured
dark outline, and a highlight. Terrain tiles wrap at their edges, so they tile
seamlessly. The most common terrain comes in three variants, and these join each other
seamlessly too: every variant has the same edges (see noise() and bedrock()), and the
details that make them different stay away from the edges.

It also draws the player sheet, assets/graphics/players.png (see player_sprites()).

Art made elsewhere can take the place of any sprite or terrain texture: see tools/art
(paste_art() and texture()).

Needs numpy:
    python tools/make_placeholder_tiles.py [output folder]

Part of Boulder Buddies, a retro cave exploration and puzzle game.
Copyright (c) 2026 Alex Schumacher

Licensed under the MIT License; see the LICENSE file for details.
https://opensource.org/licenses/MIT
"""

import colorsys
import functools
import math
import os
import struct
import sys
import zlib

import numpy as np

SIZE = 48         # sprite size in the sheet, in pixels; all coordinates below use it
SUPER = 4         # drawn this many times bigger, then scaled down (anti-aliasing)
COLUMNS = 8
N = SIZE * SUPER

# Pixel centres, in sprite coordinates (0..SIZE).
_c = (np.arange(N) + 0.5) / SUPER
X, Y = np.meshgrid(_c, _c)

INK = (28, 18, 38)  # outlines and dark details
WHITE = (255, 255, 255)


# --- Colour --------------------------------------------------------------------

def ramp(base, spread=0.2, hue_shift=0.07):
    """Five tones of a colour, darkest first; base is the middle one.

    Darker tones drift towards blue-violet and gain saturation; lighter ones drift
    towards yellow."""
    h, l, s = colorsys.rgb_to_hls(*(v / 255 for v in base[:3]))
    tones = []
    for step in (-2, -1, 0, 1, 2):
        t = step / 2
        target = 0.72 if t < 0 else 0.14
        dh = (target - h + 0.5) % 1.0 - 0.5  # the shortest way round the colour wheel
        hh = (h + dh * hue_shift * abs(t) * 2) % 1.0
        ll = min(0.97, max(0.03, l + spread * t * (1.15 if t < 0 else 1.0)))
        ss = min(1.0, max(0.0, s * (1.12 if t < 0 else 0.92 if t > 0 else 1.0)))
        r, g, b = colorsys.hls_to_rgb(hh, ll, ss)
        tones.append((round(r * 255), round(g * 255), round(b * 255)))
    return tones


def dark(c, f=0.4):
    """A deep version of a colour, for outlines: darker, a little towards violet."""
    return tuple(round(v * f + w * (1 - f) * 0.35) for v, w in zip(c, INK))


def mix(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(3))


CAVE = ramp((34, 26, 54), 0.05, 0.0)
DIRT = ramp((140, 90, 54), 0.16)
ROCK = ramp((84, 80, 112), 0.15)
BRICK = ramp((178, 82, 58), 0.18)
SAND = ramp((214, 176, 100), 0.14)
MOSS = ramp((124, 188, 46), 0.17)
MOSS_DEEP = (34, 58, 30)        # inside the moss's holes
MOSS_GLOW = (236, 255, 170)
STONE = ramp((146, 138, 150), 0.22)
METAL = ramp((140, 144, 166), 0.22)
SKIN = ramp((246, 198, 158), 0.12)
WOOD = ramp((156, 104, 60), 0.16)
GOLD = ramp((246, 190, 44), 0.18)
BLONDE = ramp((236, 190, 80), 0.16)
DENIM = ramp((60, 84, 160), 0.16)
KEY_COLORS = [(226, 58, 50), (246, 194, 40), (58, 190, 84), (58, 120, 236)]
FRANKA = (222, 52, 46)   # red blouse and sneakers
TILDA = (138, 70, 200)   # purple shirt and sneakers


# --- Shapes: signed distance functions (negative inside) ------------------------

def circle(cx, cy, r):
    return np.hypot(X - cx, Y - cy) - r


def ellipse(cx, cy, rx, ry):
    return (np.hypot((X - cx) / rx, (Y - cy) / ry) - 1) * min(rx, ry)


def egg(cx, cy, rx, ry, taper=0.14):
    """An upright egg: an ellipse that narrows towards the top by taper."""
    width = rx * (1 + taper * np.clip((Y - cy) / ry, -1, 1))
    return (np.hypot((X - cx) / width, (Y - cy) / ry) - 1) * min(rx, ry)


def box(cx, cy, hw, hh, r=0.0):
    qx = np.abs(X - cx) - (hw - r)
    qy = np.abs(Y - cy) - (hh - r)
    outside = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0))
    return outside + np.minimum(np.maximum(qx, qy), 0) - r


def segment(x0, y0, x1, y1, width):
    dx, dy = x1 - x0, y1 - y0
    t = np.clip(((X - x0) * dx + (Y - y0) * dy) / max(dx * dx + dy * dy, 1e-9), 0, 1)
    return np.hypot(X - (x0 + t * dx), Y - (y0 + t * dy)) - width / 2


def poly(points):
    d = np.full(X.shape, np.inf)
    inside = np.zeros(X.shape, bool)
    n = len(points)
    for i in range(n):
        x0, y0 = points[i]
        x1, y1 = points[(i + 1) % n]
        dx, dy = x1 - x0, y1 - y0
        t = np.clip(((X - x0) * dx + (Y - y0) * dy) / max(dx * dx + dy * dy, 1e-9), 0, 1)
        d = np.minimum(d, np.hypot(X - (x0 + t * dx), Y - (y0 + t * dy)))
        crosses = ((y0 > Y) != (y1 > Y)) & (X < (x1 - x0) * (Y - y0) / ((y1 - y0) or 1e-9) + x0)
        inside ^= crosses
    return np.where(inside, -d, d)


def union(*sdfs):
    return np.minimum.reduce(sdfs)


def cut(a, b):
    """a with b taken away."""
    return np.maximum(a, -b)


def wrapped(make, *args):
    """A shape and its copies one sprite over in every direction, so terrain details
    that cross an edge continue on the other side and tiles join seamlessly."""
    copies = []
    for ox in (-SIZE, 0, SIZE):
        for oy in (-SIZE, 0, SIZE):
            copies.append(make(args[0] + ox, args[1] + oy, *args[2:]))
    return union(*copies)


# --- Fills ---------------------------------------------------------------------

def cel(tones, cx, cy, rx, ry=None, light=(-0.55, -0.83), soft=False):
    """Cel shading for a roundish shape centred at (cx, cy): bands of the ramp, lit
    from the top left, with a bounce of light on the lower right rim."""
    ry = rx if ry is None else ry
    dx, dy = (X - cx) / rx, (Y - cy) / ry
    d2 = dx * dx + dy * dy
    v = (dx * light[0] + dy * light[1]) * 0.85 + (1 - np.minimum(d2, 1)) * 0.55
    if soft:
        idx = np.clip((v + 0.7) * 2.2, 0, 4)
        lo = np.floor(idx).astype(int)
        hi = np.minimum(lo + 1, 4)
        f = (idx - lo)[..., None]
        t = np.array(tones, float)
        return t[lo] * (1 - f) + t[hi] * f
    index = np.select([v > 0.95, v > 0.45, v > -0.05, v > -0.5], [4, 3, 2, 1], 0)
    rim = (d2 > 0.7) & (dx * light[0] + dy * light[1] < -0.55)
    index = np.where(rim & (index < 2), 2, index)
    return np.array(tones, float)[index]


def vgrad(c0, c1, y0, y1):
    t = np.clip((Y - y0) / (y1 - y0), 0, 1)[..., None]
    return np.array(c0, float) * (1 - t) + np.array(c1, float) * t


def noise(seed, cells, octaves=2, edge_seed=None):
    """Smooth value noise in 0..1 that wraps at the sprite edges.

    With an edge_seed, the lattice values on the sprite's edges come from that seed
    instead. The noise along an edge depends only on those, and smoothstep makes it
    flat across the lattice lines, so all variants that share an edge_seed join each
    other without a seam, whatever their own seed."""
    rng = np.random.default_rng(seed)
    total = np.zeros(X.shape)
    weight = 0
    amp = 1.0
    for o in range(octaves):
        n = cells * 2 ** o
        grid = rng.random((n, n))
        if edge_seed is not None:
            edge = np.random.default_rng(edge_seed * 16 + o).random((2, n))
            grid[0, :] = edge[0]
            grid[:, 0] = edge[1]
            grid[0, 0] = edge[0, 0]
        gx = X / SIZE * n
        gy = Y / SIZE * n
        x0 = np.floor(gx).astype(int)
        y0 = np.floor(gy).astype(int)
        fx = gx - x0
        fy = gy - y0
        fx = fx * fx * (3 - 2 * fx)
        fy = fy * fy * (3 - 2 * fy)
        x0 %= n
        y0 %= n
        x1 = (x0 + 1) % n
        y1 = (y0 + 1) % n
        top = grid[y0, x0] * (1 - fx) + grid[y0, x1] * fx
        bottom = grid[y1, x0] * (1 - fx) + grid[y1, x1] * fx
        total += (top * (1 - fy) + bottom * fy) * amp
        weight += amp
        amp *= 0.5
    return total / weight


# --- Canvas --------------------------------------------------------------------

class Sprite:
    def __init__(self, background=None):
        self.rgb = np.zeros((N, N, 3))
        self.alpha = np.zeros((N, N), bool)
        if background is not None:
            self.rgb[:] = background
            self.alpha[:] = True

    def paint(self, mask, color):
        color = np.asarray(color, float)
        if color.ndim == 1:
            self.rgb[mask] = color
        else:
            self.rgb[mask] = color[mask]
        self.alpha |= mask

    def fill(self, sdf, color, outline=None, width=2.0):
        """Fills a shape; with an outline colour, a border of that width goes round it
        (outside the shape)."""
        if outline is not None:
            self.paint(sdf <= width, outline)
        self.paint(sdf <= 0, color)
        return self

    def line(self, x0, y0, x1, y1, width, color):
        self.paint(segment(x0, y0, x1, y1, width) <= 0, color)

    def outline(self, color=INK, width=2.0):
        """A border round the whole sprite, in the clear area next to it."""
        r = int(round(width * SUPER))
        grown = self.alpha.copy()
        padded = np.pad(self.alpha, r)
        for oy in range(-r, r + 1):
            for ox in range(-r, r + 1):
                if ox * ox + oy * oy <= r * r:
                    grown |= padded[r + oy:r + oy + N, r + ox:r + ox + N]
        self.paint(grown & ~self.alpha, color)
        return self

    def glow(self, x, y, radius, color, strength=0.8):
        """A soft glow of colour over what's already drawn, strongest at (x, y) and
        fading out at radius; it doesn't spill onto the transparent background."""
        d = circle(x, y, 0) / radius
        w = np.clip(1 - d, 0, 1) ** 2 * strength
        w = np.where(self.alpha, w, 0)[..., None]
        self.rgb = self.rgb * (1 - w) + np.asarray(color, float) * w

    def sparkle(self, x, y, size, color=WHITE):
        """A four-pointed twinkle."""
        self.paint(poly([(x, y - size), (x + size * 0.25, y - size * 0.25), (x + size, y),
                         (x + size * 0.25, y + size * 0.25), (x, y + size), (x - size * 0.25, y + size * 0.25),
                         (x - size, y), (x - size * 0.25, y - size * 0.25)]) <= 0, color)

    def pixels(self):
        """Scaled down to SIZE x SIZE, as rows of RGBA tuples."""
        a = self.alpha.astype(float)
        premultiplied = self.rgb * a[..., None]
        small_rgb = premultiplied.reshape(SIZE, SUPER, SIZE, SUPER, 3).mean(axis=(1, 3))
        small_a = a.reshape(SIZE, SUPER, SIZE, SUPER).mean(axis=(1, 3))
        safe = np.where(small_a > 0, small_a, 1)[..., None]
        rgb = np.clip(np.round(small_rgb / safe), 0, 255).astype(np.uint8)
        alpha = np.clip(np.round(small_a * 255), 0, 255).astype(np.uint8)
        return np.dstack([rgb, alpha])


# --- Terrain -------------------------------------------------------------------

def textured(tones, seed, cells, levels=(0.38, 0.5, 0.62), octaves=2, edge_seed=None):
    """Mottled terrain: smooth noise cut into bands of the ramp."""
    n = noise(seed, cells, octaves, edge_seed)
    index = np.digitize(n, levels)  # 0..3
    return np.array(tones, float)[np.clip(index, 0, 3)]


def per_pixel(field):
    """A field averaged over each pixel and spread back over its points, so what's
    drawn from it is crisp pixel art rather than smooth."""
    small = field.reshape(SIZE, SUPER, SIZE, SUPER).mean(axis=(1, 3))
    return np.repeat(np.repeat(small, SUPER, 0), SUPER, 1)


# A 4x4 ordered dither, 0..1, over the pixels: for thinning things out evenly.
_BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 + 1 / 32
BAYER = np.repeat(np.repeat(np.tile(_BAYER, (SIZE // 4, SIZE // 4)), SUPER, 0), SUPER, 1)
# Random grain, 0..1, over the pixels: for thinning out clouds of dust and smoke,
# which a regular dither would turn into a mesh.
_GRAIN = np.random.default_rng(5).random((SIZE * 3, SIZE * 3))
GRAIN = np.repeat(np.repeat(_GRAIN[:SIZE, :SIZE], SUPER, 0), SUPER, 1)


def empty(variant=0):
    """The open cave: the rock face far behind, dark and quiet, so everything in
    front of it reads. Gently mottled, shaded in a few close tones with a dithered
    step between them (like old pixel art), crossed by faint hairline cracks, with
    a dim speck of mineral here and there. Every variant has the same edges (the
    noise's and the cracks'), and the specks keep off them, so the variants join
    each other seamlessly. A texture in tools/art replaces it, one per variant or the
    same for all (see texture())."""
    art = texture("empty", variant)
    if art is not None:
        return Sprite(art)
    s = Sprite()
    tones = np.array(CAVE, float)
    # The mottling: smooth noise, cut into four tones, dithered where they meet.
    n = per_pixel(0.7 * noise(10 + variant, 3, 3, edge_seed=19) + 0.3 * noise(15 + variant, 6, 2, edge_seed=23))
    level = n * 3.6 - 0.4
    index = np.clip(np.floor(level + (BAYER - 0.5) * 0.9), 0, 3).astype(int)
    s.paint(np.ones(X.shape, bool), tones[index])
    # Cracks: thin lines along the ridges of another noise, only where a third
    # lets them show, so there are a few short ones rather than a net.
    ridge = noise(24 + variant, 3, 3, edge_seed=29)
    show = noise(34 + variant, 4, 1, edge_seed=39)
    crack = (np.abs(ridge - 0.5) < 0.01) & (show > 0.6)
    crack = per_pixel(crack.astype(float)) > 0.3
    s.paint(crack, mix(tones[0], tones[1], 0.2))
    # Specks of mineral catching what light there is.
    rng = np.random.default_rng(20 + variant)
    for _ in range(2):
        x, y = rng.integers(8, 40, 2)
        s.paint((np.floor(X) == x) & (np.floor(Y) == y), mix(tones[4], (150, 140, 190), 0.2))
    return s


DIRT_VARIANTS = 6  # 0..2 plain, 3 roots, 4 a big stone, 5 a streak of clay


DIRT_CLOD_BAND = 5  # clods centred this close to an edge are the same in every variant


def dirt_clods(s, rng, count, where, tones):
    """Small clods of earth, each a lumpy little mound lit on its upper left, shaded
    on its lower right, with a faint shadow; where(rng, r) places one. Each is drawn
    again a sprite over in every direction, so the clods by the edges wrap round."""
    for _ in range(count):
        r = rng.uniform(1.3, 2.6)
        x, y = where(rng, r)
        spin = rng.uniform(0, 2 * math.pi)
        corners = [(spin + k * 2 * math.pi / 5, rng.uniform(0.8, 1.15)) for k in range(5)]
        light = rng.integers(0, 2)
        for ox in (-SIZE, 0, SIZE):
            for oy in (-SIZE, 0, SIZE):
                cx, cy = x + ox, y + oy
                if not (-r - 2 < cx < SIZE + r + 2 and -r - 2 < cy < SIZE + r + 2):
                    continue
                lump = poly([(cx + math.cos(a) * r * k, cy + math.sin(a) * r * 0.8 * k) for a, k in corners])
                shadow = poly([(cx + 0.7 + math.cos(a) * r * k, cy + 0.8 + math.sin(a) * r * 0.8 * k)
                               for a, k in corners])
                s.paint((shadow <= 0) & (lump > 0), tones[0])
                s.paint(lump <= 0, tones[2 + light])
                s.paint((lump <= 0) & ((X - cx) * 0.55 + (Y - cy) * 0.83 > r * 0.2), tones[1 + light])
                s.paint((lump <= -0.3) & ((X - cx) * 0.55 + (Y - cy) * 0.83 < -r * 0.35), tones[3 + light])


def dirt_base(variant):
    """The dirt's earth, different for every variant inside but the same along the
    edges, so any variants sit next to each other without a seam: gentle mottling,
    strewn with small clods (see dirt_clods). A texture in tools/art replaces it,
    one per variant or the same for all (see texture()); the variants also differ
    by what dirt() adds."""
    art = texture("dirt", variant)
    if art is not None:
        return art
    tones = [mix(DIRT[1], DIRT[2], 0.45), mix(DIRT[1], DIRT[2], 0.75), DIRT[2], mix(DIRT[2], DIRT[3], 0.4)]
    s = Sprite(textured(tones, 30 + variant * 7, 3, (0.3, 0.45, 0.68), octaves=3, edge_seed=39))
    clod = [mix(DIRT[0], DIRT[1], 0.35), mix(DIRT[1], DIRT[2], 0.2), mix(DIRT[1], DIRT[2], 0.8),
            mix(DIRT[2], DIRT[3], 0.7), mix(DIRT[3], DIRT[4], 0.5)]
    band = DIRT_CLOD_BAND

    def by_edge(rng, r):  # along the top or the left edge (wrapping to the bottom and right)
        along, across = rng.uniform(0, SIZE), rng.uniform(-band, band)
        return (along, across) if rng.random() < 0.5 else (across, along)

    def inside(rng, r):
        return tuple(rng.uniform(band + r + 1, SIZE - band - r - 1, 2))

    dirt_clods(s, np.random.default_rng(77), 6, by_edge, clod)
    dirt_clods(s, np.random.default_rng(130 + variant), 17, inside, clod)
    return s.rgb


def pebble(s, x, y, r, tones):
    """A small round stone half sunk in the earth: lit on its upper left, shaded on
    its lower right, with a little shadow below."""
    s.paint(ellipse(x + 0.6, y + 0.8, r + 0.5, r * 0.75 + 0.5) <= 0, DIRT[0])
    body = ellipse(x, y, r, r * 0.75) <= 0
    s.paint(body, tones[2])
    s.paint(body & ((X - x) * 0.55 + (Y - y) * 0.83 > r * 0.25), tones[1])
    s.paint(ellipse(x - r * 0.3, y - r * 0.3, r * 0.45, r * 0.28) <= 0, tones[4])


def dirt(variant=0):
    """Earth to dig through. Gentle mottling and a few pebbles, so the objects on it
    stand out; the rarer variants have a feature: thin roots (3), a big stone
    sunk in the earth (4), a streak of pale clay with a tiny snail shell (5).
    Everything keeps off the edges, so the variants sit next to each other in any
    order."""
    s = Sprite()
    s.paint(np.ones(X.shape, bool), dirt_base(variant))
    rng = np.random.default_rng(40 + variant * 13)
    if variant == 3:  # a root: pale, wandering down, tapering, with side shoots
        root = ramp((206, 168, 116), 0.16)
        for k in range(1):
            x, y = rng.uniform(20, 28), 5.0
            angle = rng.uniform(1.4, 1.75)
            for i in range(9):
                angle = np.clip(angle + rng.uniform(-0.5, 0.5), 0.7, 2.4)
                nx = np.clip(x + math.cos(angle) * 4.4, 5, 43)
                ny = np.clip(y + math.sin(angle) * 4.4, 5, 43)
                width = 1.9 - i * 0.15
                s.paint(segment(x, y, nx, ny, width + 0.8) <= 0, DIRT[0])
                x, y, prev = nx, ny, (x, y)
                s.paint(segment(prev[0], prev[1], x, y, width) <= 0, root[2])
                s.paint(segment(prev[0] - 0.4, prev[1] - 0.4, x - 0.4, y - 0.4, width * 0.35) <= 0, root[4])
                if i in (1, 3, 5, 7):  # thin side shoots, left and right in turn
                    side = angle + (1 if i % 4 == 1 else -1) * rng.uniform(0.8, 1.2)
                    length = rng.uniform(4, 7) * (1 - i * 0.07)
                    mx, my = x + math.cos(side) * length * 0.55, y + math.sin(side) * length * 0.55
                    bend = side + rng.uniform(-0.5, 0.5)
                    sx = np.clip(mx + math.cos(bend) * length * 0.5, 4, 44)
                    sy = np.clip(my + math.sin(bend) * length * 0.5, 4, 44)
                    shoot = union(segment(x, y, mx, my, 0.65), segment(mx, my, sx, sy, 0.45))
                    s.paint(shoot <= 0.45, DIRT[0])
                    s.paint(shoot <= 0, root[2])
    elif variant == 4:  # a big, lumpy stone sunk in the earth
        x, y = rng.uniform(16, 32), rng.uniform(18, 30)
        rock = ramp((150, 140, 128), 0.18)
        points = []
        for i in range(8):
            a_ = i / 8 * 2 * math.pi
            r = rng.uniform(0.85, 1.1)
            points.append((x + math.cos(a_) * 6.5 * r, y + math.sin(a_) * 4.6 * r))
        stone = poly(points)
        s.fill(stone, cel(rock, x - 1.5, y - 1.5, 6.5, 4.6, soft=True), DIRT[0], 1.2)
        s.paint(segment(x - 1.5, y - 1, x + 1.5, y + 1.2, 0.45) <= 0, rock[0])  # a crack
        s.paint(ellipse(x - 2.6, y - 2.1, 2, 0.9) <= 0, rock[4])
        s.paint((stone > 0) & (ellipse(x, y + 4.6, 7, 1.5) <= 0), DIRT[0])  # its shadow in the earth
    elif variant == 5:  # a streak of pale clay, and a tiny snail shell in it
        clay = ramp((178, 132, 92), 0.14)
        y0, tilt = rng.uniform(18, 30), rng.uniform(-0.18, 0.18)
        streak = (np.abs(Y - (y0 + (X - 24) * tilt + 1.6 * np.sin(X / 5.5))) - 2.6)
        inside = (X > 5) & (X < 43)
        taper = np.clip(np.minimum(X - 5, 43 - X) / 6, 0, 1)
        s.paint(inside & (streak <= -2.6 * (1 - taper) + 0.0), clay[2])
        s.paint(inside & (np.abs(Y - (y0 - 1.2 + (X - 24) * tilt + 1.6 * np.sin(X / 5.5))) < 0.5) & (taper > 0.5),
                clay[3])
        sx = rng.uniform(16, 32)
        sy = y0 + (sx - 24) * tilt + 1.6 * math.sin(sx / 5.5)
        shell = ramp((222, 206, 176), 0.14)
        s.fill(circle(sx, sy, 2.8), cel(shell, sx - 0.7, sy - 0.7, 2.8, 2.8), DIRT[0], 1.0)
        spiral = [(sx + math.cos(a_) * (2.0 - a_ * 0.15), sy + math.sin(a_) * (2.0 - a_ * 0.15))
                  for a_ in np.linspace(0, 4 * math.pi * 0.9, 30)]
        for (x0, y0_), (x1, y1) in zip(spiral, spiral[1:]):
            s.paint(segment(x0, y0_, x1, y1, 0.32) <= 0, dark(shell[0]))
    # Pebbles.
    for _ in range(int(rng.integers(2, 6)) if variant < 3 else (0 if variant == 4 else 2)):
        r = rng.uniform(1.4, 3.0)
        x, y = rng.uniform(r + 3, SIZE - r - 3, 2)
        pebble(s, x, y, r, [STONE, ROCK, SAND][rng.integers(3)])
    # Specks of grit.
    for _ in range(int(rng.integers(6, 12))):
        x, y = rng.uniform(1.5, SIZE - 1.5, 2)
        s.paint(circle(x, y, 0.6) <= 0, DIRT[0] if rng.random() < 0.6 else DIRT[4])
    return s


DIRT_EDGE_VARIANTS = 3

# How deep the ragged bite is over the last few pixels at either end of every edge,
# whatever its look: the same everywhere, so the edges of neighbouring tiles run on
# into each other, and the pieces that round off a tile's corners (edge_corner)
# fit whatever looks its two sides have.
EDGE_END = [3, 3, 4, 4, 3, 3]
CORNER = len(EDGE_END)  # corner pieces stay inside this many pixels of the corner


def edge_depth(variant):
    """The shape of a ragged edge, shared by dirt and glowmoss, so a cell
    keeps its outline when it turns from one into another (moss taking dirt): how
    deep the bite is at each pixel along the edge, jagged, and EDGE_END at both
    ends."""
    rng = np.random.default_rng(90 + variant)
    # The depth of the bite along the edge, one value per pixel: a slow wave and a
    # rough, pixel-sized jitter.
    i = np.arange(SIZE)
    wave_ = 1.3 * np.sin(i / SIZE * 2 * np.pi * rng.uniform(1.5, 3) + rng.uniform(0, 6.3))
    bumps = np.repeat(rng.choice([-2, -1, 0, 0, 1, 1, 2, 3], SIZE // 2 + 1), 2)[:SIZE]  # 2 px wide
    depth = np.clip(np.round(3.4 + wave_ + bumps), 1, 7).astype(int)
    ends = np.minimum(i, SIZE - 1 - i)
    return np.where(ends < CORNER, np.array(EDGE_END)[np.minimum(ends, CORNER - 1)], depth)


def dirt_edge(side, variant):
    """Where dirt meets open cave, its edge is ragged: a jagged bite out of that
    side, pixel by pixel, showing the dark cave behind, with a dark rim of earth
    along it. side 0..3: top, right, bottom, left. The game draws it over a dirt
    tile on each side that borders something open. The bite is EDGE_END deep at
    both ends, so the edges of neighbouring tiles run on into each other."""
    return ragged_edge(side, edge_depth(variant), DIRT_RIM)


def pixel_coords():
    """Each (supersampled) point's pixel, as whole numbers."""
    return np.floor(X).astype(int).clip(0, SIZE - 1), np.floor(Y).astype(int).clip(0, SIZE - 1)


def bite_paint(bitten, rimmed, rim_color, bite=True, rim=True, behind=None):
    """A sprite with the dark cave (or the colours of behind, per pixel) where
    bitten, and rim_color where rimmed: transparent elsewhere. Without bite or rim,
    only the other part."""
    cave = empty(0).rgb if behind is None else behind
    s = Sprite()
    if bite:
        s.rgb[bitten] = cave[bitten]
        s.alpha |= bitten
    if rim:
        s.paint(rimmed, rim_color)
    return s


def ragged_edge(side, depth, rim_color, bite=True, rim=True, behind=None):
    """A bite out of side (0..3: top, right, bottom, left) of a tile, depth[i] pixels
    deep at pixel i along the edge, showing the dark cave behind (or the colours of
    behind, per pixel), with a rim of rim_color one pixel wide along it. Without bite
    or rim, only the other part: the game draws glowmoss's rim dimmed with the moss,
    but not the cave."""
    px, py = pixel_coords()
    # Pixel coordinates along the edge (u) and into the tile (v), for this side.
    u, v = [(px, py), (py, SIZE - 1 - px), (SIZE - 1 - px, SIZE - 1 - py), (SIZE - 1 - py, px)][side]
    d = depth[u]
    return bite_paint(v < d, (v >= d) & (v < d + 1), rim_color, bite, rim, behind)


def edge_corner(corner, inner, rim_color, bite=True, rim=True, behind=None):
    """A piece that rounds off a corner (0..3: top left, top right, bottom right,
    bottom left) of a tile, drawn over the bites of its sides, within CORNER pixels
    of the corner. Outer: where the tile bites into what's on both sides of the
    corner, the bites overlap in a sharp corner; this cuts it round. Inner: where
    the tile joins up with both its neighbours by the corner, but they both bite
    into what's diagonally across it, their bites stop short of each other in a
    notch; this bites a small hollow out of the corner to join them up."""
    px, py = pixel_coords()
    # Pixel coordinates from the corner, across (u) and down (v) into the tile.
    u = px if corner in (0, 3) else SIZE - 1 - px
    v = py if corner in (0, 1) else SIZE - 1 - py
    k = CORNER
    end = np.array(EDGE_END + [0] * SIZE)
    if inner:
        bitten = (u < end[v]) & (v < end[u])
    else:
        # The overlap of the two sides' bites, cut round towards the corner.
        bitten = (v < end[u]) | (u < end[v])
        c = k - 0.5
        bitten |= (u < k) & (v < k) & ((u + 0.5 - c) ** 2 + (v + 0.5 - c) ** 2 > (c - 1.8) ** 2)
    bitten &= (u < k) & (v < k)
    # The rim: next to the bite, inside the piece.
    near = np.zeros_like(bitten)
    for du, dv in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        uu, vv = u + du, v + dv
        if inner:
            nb = (uu < end[np.clip(vv, 0, None)]) & (vv < end[np.clip(uu, 0, None)]) & (uu >= 0) & (vv >= 0)
        else:
            nb = (vv < end[np.clip(uu, 0, None)]) | (uu < end[np.clip(vv, 0, None)])
            nb |= (uu < k) & (vv < k) & ((uu + 0.5 - c) ** 2 + (vv + 0.5 - c) ** 2 > (c - 1.8) ** 2)
            nb |= (uu < 0) | (vv < 0)
        near |= nb & (uu < k) & (vv < k)
    rimmed = ~bitten & near & (u < k) & (v < k)
    return bite_paint(bitten, rimmed, rim_color, bite, rim, behind)


# What each set of edges shows (see the Sprite enum): the rim colour, whether it has
# a bite and a rim, and what shows in the bite (None: the cave).
DIRT_RIM = mix(DIRT[0], DIRT[1], 0.4)


def edge_sets():
    return [
        dict(rim_color=DIRT_RIM),                                       # DirtEdge
        dict(rim_color=None, rim=False),                                # MossEdge
        dict(rim_color=MOSS[0], bite=False),                            # MossRim
        dict(rim_color=None, rim=False, behind=dirt_base(0)),           # MossDirtEdge
    ]


def corner_pieces():
    """For each set of edges, in the order of edge_sets: the outer corners, then
    the inner ones, each top left, top right, bottom right, bottom left."""
    return [edge_corner(corner, inner, **look) for look in edge_sets() for inner in (False, True)
            for corner in range(4)]


def moss_edge(side, variant):
    """Where glowmoss meets open cave: dirt's bite, cave only (see moss_rim)."""
    return ragged_edge(side, edge_depth(variant), None, rim=False)


def moss_dirt_edge(side, variant):
    """Where glowmoss meets dirt: the same bite, but with the earth showing in
    it. Dirt wraps at its edges, so the earth of the tile next door runs on into the
    bite (all dirt looks share their edges, and the bite stays close to it)."""
    return ragged_edge(side, edge_depth(variant), None, rim=False, behind=dirt_base(0))


def moss_rim(side, variant):
    """The dark rim along moss_edge, drawn dimmed with the moss as it pulses."""
    return ragged_edge(side, edge_depth(variant), MOSS[0], bite=False)


COBBLE = 12  # bedrock cobbles: one seed point per COBBLE x COBBLE cell


def cobble_points(variant):
    """Seed points of the bedrock cobbles: one, jittered, in each cell of a 4x4 grid.
    The ring of cells along the edges is the same for every variant; only the 2x2 in
    the middle differ."""
    ring = np.random.default_rng(55)
    middle = np.random.default_rng(56 + variant)
    cells = SIZE // COBBLE
    points = []
    for cy in range(cells):
        for cx in range(cells):
            inner = 0 < cx < cells - 1 and 0 < cy < cells - 1
            jx, jy, shade = (middle if inner else ring).uniform(0, 1, 3)
            points.append(((cx + 0.2 + jx * 0.6) * COBBLE, (cy + 0.2 + jy * 0.6) * COBBLE, shade, inner))
    return points


def cobble_field(points, neighbour_points):
    """For every pixel: the nearest seed point, and how far the next one is beyond it
    (0 on the joint between two cobbles). Copies of the points one sprite over in each
    direction stand in for the neighbouring tiles."""
    everything = []
    for ox in (-SIZE, 0, SIZE):
        for oy in (-SIZE, 0, SIZE):
            source = points if ox == 0 and oy == 0 else neighbour_points
            everything += [(x + ox, y + oy, shade) for x, y, shade, _ in source]
    d = np.stack([np.hypot(X - x, Y - y) for x, y, _ in everything])
    order = np.argsort(d, axis=0)
    nearest, second = order[0], order[1]
    d1 = np.take_along_axis(d, nearest[None], 0)[0]
    d2 = np.take_along_axis(d, second[None], 0)[0]
    centres = np.array([(x, y, shade) for x, y, shade in everything])
    return centres[nearest], (d2 - d1) / 2


def bedrock(variant=0, neighbour_variant=None):
    """Rounded cobbles set in dark mortar, lit from the top left. A texture in
    tools/art replaces it, one per variant or the same for all (see texture())."""
    art = texture("bedrock", variant)
    if art is not None:
        return Sprite(art)
    points = cobble_points(variant)
    neighbours = cobble_points(variant if neighbour_variant is None else neighbour_variant)
    centre, edge = cobble_field(points, neighbours)
    cx, cy, shade = centre[..., 0], centre[..., 1], centre[..., 2]
    # Where on its cobble a pixel is, towards the light (top left) or away from it.
    lit = ((X - cx) * -0.6 + (Y - cy) * -0.8) / (COBBLE * 0.6)
    index = np.where(lit > 0.35, 3, np.where(lit < -0.45, 1, 2))
    index = np.where(edge < 2.2, np.where(lit > 0, 4, 1), index)  # bevel
    index = np.clip(index + np.round((shade - 0.5) * 1.4).astype(int), 1, 4)
    tones = np.array(ROCK, float)
    s = Sprite(ROCK[0])
    face = edge > 0.9
    s.paint(face, tones[index])
    speck = (noise(57, 4, 2, edge_seed=58) > 0.66) & (edge > 3.2) & (lit < 0.35)
    s.paint(face & speck, mix(ROCK[2], ROCK[1], 0.5))
    return s


def brick_wall(tones=BRICK, mortar=None, seed=60):
    """Bricks in mortar. The red brick wall (and the crumble wall, which is that
    wall cracked) can come from a texture in tools/art."""
    art = texture("brick-wall") if tones is BRICK else None
    if art is not None:
        return Sprite(art)
    mortar = mortar or ramp(dark(tones[1], 0.6), 0.05)
    s = Sprite(mortar[1])
    rng = np.random.default_rng(seed)
    for row in range(4):
        y = row * 12 + 6
        offset = 0 if row % 2 == 0 else -12
        for col in range(3):
            cx = offset + col * 24 + 12
            shade = rng.integers(-1, 2)
            t = [tones[max(0, min(4, i + shade))] for i in range(5)]
            brick = box(cx, y, 10.8, 4.6, 1.6)
            s.paint(brick <= 0, t[1])
            s.paint(box(cx - 0.4, y - 0.6, 10.4, 4.0, 1.4) <= 0, t[3])
            s.paint(box(cx + 0.2, y + 0.2, 10.0, 3.6, 1.2) <= 0, t[2])
            hx = cx + rng.uniform(-6, 6)
            s.paint(ellipse(hx, y + 1, 1.2, 0.8) <= 0, t[1])
    return s


def crumble_wall():
    s = brick_wall(seed=61)
    crack = dark(BRICK[0], 0.5)
    for (x0, y0, x1, y1) in [(10, 0, 15, 8), (15, 8, 13, 16), (13, 16, 17, 22), (30, 24, 35, 32), (35, 32, 32, 40),
                             (32, 40, 34, 48), (6, 30, 10, 37)]:
        s.line(x0, y0, x1, y1, 1.2, crack)
    # A chunk already gone at the top right, with a jagged edge.
    s.paint(poly([(36, 0), (48, 0), (48, 10), (44, 8), (41, 5), (38, 4)]) <= 0, CAVE[1])
    return s


def ghost_wall():
    """A wall that isn't there: bricks in a cold, ghostly blue with a sheen and a
    few sparkles. With a brick texture in tools/art, it is those bricks, recoloured
    (their light and shade mapped onto the ghostly blues), so it matches the brick
    wall; else drawn bricks."""
    tones, mortar = ramp((110, 126, 168), 0.16), ramp((58, 64, 100), 0.06)
    art = texture("brick-wall")
    if art is not None:
        lum = art @ np.array([0.3, 0.55, 0.15])
        t = np.clip((lum - np.percentile(lum, 2)) / (np.percentile(lum, 99.5) - np.percentile(lum, 2)), 0, 1)
        stops = np.array([mortar[0], mortar[2], tones[1], tones[2], tones[3], tones[4]], float)
        at = np.linspace(0, 1, len(stops))
        s = Sprite(np.stack([np.interp(t, at, stops[:, c]) for c in range(3)], axis=-1))
    else:
        s = brick_wall(tones, mortar, 62)
    sheen = (np.sin((X + Y) * 0.35) > 0.85) & (noise(63, 2) > 0.45)
    s.paint(sheen, (206, 220, 255))
    for (x, y) in [(10, 9), (34, 30), (20, 41)]:
        s.sparkle(x, y, 2.6, (230, 240, 255))
    return s


def quicksand():
    """Quicksand, in dirt's own browns but rippled: zigzag crests catching the light,
    with dark hollows behind them, and no stones. Wraps at its edges, so a bar of it
    runs on without a seam. A texture in tools/art replaces it."""
    art = texture("quicksand")
    if art is not None:
        return Sprite(art)
    tones = [mix(DIRT[1], DIRT[2], 0.45), mix(DIRT[1], DIRT[2], 0.75), DIRT[2], mix(DIRT[2], DIRT[3], 0.6)]
    phase = (Y / SIZE * 5 + np.abs(X / SIZE * 2 - 1) * 1.6) % 1  # 0 at a crest, rising downwards
    height = np.interp(per_pixel(phase), [0, 0.13, 0.22, 0.42, 0.7, 1], [3, 3, 0, 0, 1, 2])
    return Sprite(np.array(tones, float)[np.round(height).astype(int)])


def glowmoss():
    """A spongy, glowing green mass full of round holes, like a mouldy green cheese.
    A texture in tools/art replaces it."""
    art = texture("glowmoss")
    if art is not None:
        return Sprite(art)
    s = Sprite()
    s.paint(np.ones(X.shape, bool), textured(MOSS, 80, 2, (0.35, 0.62, 0.9)))
    rng = np.random.default_rng(81)
    holes = []
    while len(holes) < 9:
        x, y, r = rng.uniform(0, SIZE), rng.uniform(0, SIZE), rng.uniform(2.4, 6.2)
        # Keep the holes apart (also across the wrapped edges), so the cheese holds together.
        if all(math.hypot((x - hx + SIZE / 2) % SIZE - SIZE / 2, (y - hy + SIZE / 2) % SIZE - SIZE / 2) > r + hr + 2.5
               for hx, hy, hr in holes):
            holes.append((x, y, r))
    for x, y, r in holes:
        # A dark rim, the far wall of the hole lit from the top left, the near wall in
        # shadow, and a glint of slime on the lower lip.
        s.paint(wrapped(circle, x, y, r + 0.8) <= 0, MOSS[1])
        s.paint(wrapped(circle, x, y, r) <= 0, MOSS_DEEP)
        s.paint((wrapped(circle, x, y, r) <= 0) & (wrapped(circle, x + r * 0.45, y + r * 0.45, r * 0.85) <= 0),
                MOSS[0])
        s.paint((wrapped(circle, x, y, r + 1.6) <= 0) & (wrapped(circle, x, y, r + 0.6) > 0) &
                (wrapped(circle, x + r * 0.6, y + r * 0.6, r) <= 0), MOSS[4])
    for _ in range(6):
        x, y = rng.uniform(0, SIZE, 2)
        if min(math.hypot((x - hx + SIZE / 2) % SIZE - SIZE / 2, (y - hy + SIZE / 2) % SIZE - SIZE / 2) - hr
               for hx, hy, hr in holes) > 2.5:
            s.paint(wrapped(ellipse, x, y, 1.6, 1.0) <= 0, MOSS_GLOW)
    return s


PRISM_FRAMES = 8


def prism_glow(mask, radius):
    """A soft glow round what's bright in the mask, wrapping at the edges."""
    k = np.exp(-(np.arange(-3 * radius, 3 * radius + 1) / radius) ** 2 / 2)
    for axis in (0, 1):
        mask = sum(w * np.roll(mask, i - 3 * radius, axis) for i, w in enumerate(k / k.sum()))
    return mask


def prism_wall(active=False, frame=0):
    """The magic wall: our cobblestone with veins of crystal running through it
    (tools/art/textures/prism-wall.png is the bedrock texture with the veins drawn in,
    glowing). Asleep, its stones are violet and the veins pale and dull, so it can be
    told from bedrock. Active, light runs through the veins, one wave per cell and per
    PRISM_FRAMES frames, so it's seamless from cell to cell. The game adds the glints."""
    stone, veined = texture("bedrock"), texture("prism-wall")
    if stone is None or veined is None:
        return prism_wall_drawn(active)
    weights = np.array([0.3, 0.55, 0.15])
    vein = np.clip(np.abs(veined - stone).max(-1) / 45 - 0.25, 0, 1)[..., None]
    light = np.clip(((veined - stone) @ weights) / 110, 0, 1)[..., None]
    violet = (stone @ weights)[..., None] * np.array([1.05, 0.78, 1.5])
    pale = vein * np.clip(light * 1.6, 0, 1) * 0.8
    asleep = (stone * 0.4 + violet * 0.6) * (1 - pale) + np.array([178, 130, 235]) * (0.55 + 0.45 * light) * pale
    if not active:
        return Sprite(np.clip(asleep, 0, 255))
    wave = 0.5 + 0.5 * np.sin(2 * math.pi * ((X + Y) / SIZE - frame / PRISM_FRAMES))
    strength = (0.15 + 0.85 * wave)[..., None]
    lit = asleep + (veined * 1.08 - asleep) * vein * strength
    glow = np.stack([prism_glow(veined[..., c] * (vein * strength)[..., 0], 7) for c in range(3)], axis=-1)
    return Sprite(np.clip(255 - (255 - lit) * (1 - np.clip(glow * 0.5, 0, 255) / 255), 0, 255))


def prism_wall_drawn(active):
    """The magic wall without its textures: a violet crystal."""
    tones = ramp((176, 146, 250) if active else (100, 68, 170), 0.22)
    s = Sprite(tones[1])
    s.paint(poly([(0, 0), (24, 0), (0, 24)]) <= 0, tones[3])
    s.paint(poly([(48, 24), (48, 48), (24, 48)]) <= 0, tones[0])
    s.paint(poly([(24, 0), (48, 0), (48, 24), (24, 48), (0, 48), (0, 24)]) <= 0, tones[2])
    s.paint(poly([(24, 7), (41, 24), (24, 41), (7, 24)]) <= 0, tones[3])
    s.paint(poly([(24, 7), (24, 24), (7, 24)]) <= 0, tones[4])
    s.paint(poly([(24, 24), (41, 24), (24, 41)]) <= 0, tones[1])
    for (x0, y0, x1, y1) in [(0, 24, 24, 0), (24, 0, 48, 24), (48, 24, 24, 48), (24, 48, 0, 24)]:
        s.line(x0, y0, x1, y1, 0.8, tones[4] if active else tones[3])
    if active:
        for (x, y, r) in [(15, 13, 3.4), (33, 31, 2.8), (10, 38, 2.2), (38, 9, 2.0)]:
            s.sparkle(x, y, r, (255, 252, 226))
    else:
        s.sparkle(15, 13, 2.2, tones[4])
    return s


LAVA_FRAMES = 8
# From the hottest to the coldest.
# Flat tones for what splashes out of the lava; the pool itself is a texture.
LAVA_YELLOW, LAVA_LIGHT, LAVA_BASE, LAVA_DARK = (255, 226, 92), (255, 168, 44), (248, 122, 28), (222, 78, 26)
CAVE_FLAT = (27, 22, 45)  # the cave's colour, over the waves



class PixelSprite:
    """A sprite given as its finished SIZE x SIZE pixels, with soft transparency."""

    def __init__(self, rgb, alpha=1.0):
        self.rgba = np.zeros((SIZE, SIZE, 4))
        self.rgba[..., :3] = rgb
        self.rgba[..., 3] = np.asarray(alpha) * 255

    def pixels(self):
        return np.clip(np.round(self.rgba), 0, 255).astype(np.uint8)


def wrapped_noise(seed, cells, width, height):
    """Smooth noise in 0..1 over width x height pixels that wraps at the edges."""
    grid = np.random.default_rng(seed).random((cells, cells))
    y, x = np.mgrid[0:height, 0:width]
    u, v = (x + 0.5) * cells / width, (y + 0.5) * cells / height
    i, k = u.astype(int), v.astype(int)
    fu, fv = u - i, v - k
    fu, fv = fu * fu * (3 - 2 * fu), fv * fv * (3 - 2 * fv)
    at = lambda b, a: grid[b % cells, a % cells]
    return (at(k, i) * (1 - fu) + at(k, i + 1) * fu) * (1 - fv) + (at(k + 1, i) * (1 - fu) + at(k + 1, i + 1) * fu) * fv


LAVA_CELLS = 4  # the pool's pattern is this many cells wide and high


@functools.lru_cache(maxsize=None)
def lava_pool(frame):
    """Still lava over LAVA_CELLS x LAVA_CELLS cells, wrapping all round: the texture
    tools/art/textures/lava.png (4 pixels to one here), churning slowly on the spot,
    with a faint glow wandering over it. frame 0..7 loops."""
    texture = read_png(os.path.join(ART, "textures", "lava.png"))[..., :3].astype(float)
    size = texture.shape[0]
    if texture.shape[:2] != (LAVA_CELLS * N, LAVA_CELLS * N):
        raise ValueError(f"lava.png: must be {LAVA_CELLS * N} x {LAVA_CELLS * N}")
    t = 2 * math.pi * frame / LAVA_FRAMES
    k = 2 * math.pi / size
    y, x = np.mgrid[0:size, 0:size]
    # Every spot goes round in a small circle of its own, neighbours nearly together.
    phase = t + 2.2 * np.sin(3 * x * k + 1.5 * np.sin(2 * y * k)) + 2.2 * np.sin(3 * y * k + 1.5 * np.sin(2 * x * k + 1))
    dx, dy = np.round(5 * np.sin(phase)).astype(int), np.round(4 * np.cos(phase)).astype(int)
    rgb = texture[(y + dy) % size, (x + dx) % size]
    glow = np.sin((x + y) * k - t) + np.sin((2 * y - x) * k + t + 1)
    rgb = np.clip(rgb * (1 + 0.025 * glow[..., None]), 0, 255)
    return rgb.reshape(size // SUPER, SUPER, size // SUPER, SUPER, 3).mean((1, 3))


def quarter(image, column, row):
    return image[row * SIZE:(row + 1) * SIZE, column * SIZE:(column + 1) * SIZE]


def lava_frame(frame, cell=0):
    """One cell of the pool's pattern, counted row by row."""
    return PixelSprite(quarter(lava_pool(frame), cell % LAVA_CELLS, cell // LAVA_CELLS))


def lava_surface(frame, column):
    """Laid over a cell of lava that is the top of a pool: the cave above its heaving
    edge, and a soft glow just below, without any outline. Two cells wide, wrapping."""
    y, x = np.mgrid[0:N, 0:N] / SUPER
    x = x + column * SIZE
    t = 2 * math.pi * frame / LAVA_FRAMES
    k = 2 * math.pi / SIZE
    top = 4.0 + 1.6 * np.sin(x * k * 1.5) * math.sin(t) + 1.2 * np.cos(x * k) * math.cos(t)
    down = y - top
    cave = down < 0
    alpha = np.where(cave, 1, 0.3 * np.clip(1 - down / 9, 0, 1))
    small = lambda a: a.reshape(SIZE, SUPER, SIZE, SUPER).mean((1, 3))
    alpha, cave = small(alpha), small(cave.astype(float))
    share = (cave / np.maximum(alpha, 1e-6))[..., None]  # how much of the colour is cave
    return PixelSprite(np.array(CAVE_FLAT) * share + np.array(LAVA_LIGHT) * (1 - share), alpha)


def lava_bubble(frame, kind):
    """In the open cell above lava, once in a while: a small bubble that swells and
    bursts into a few droplets (kind 0), or a little spurt (kind 1)."""
    tones = [LAVA_YELLOW, LAVA_LIGHT, LAVA_BASE, LAVA_DARK]
    if kind == 1:
        return spray(frame, LAVA_FRAMES, tones, 21, 12, 20, 9)
    if frame >= 5:
        return spray(frame - 4, 5, tones, 33, 10, 10, 13)
    s = Sprite()
    r = 1.8 + 0.8 * frame
    s.paint(ellipse(24, SIZE, r, r) <= 0, LAVA_LIGHT)
    s.paint(ellipse(24 - r * 0.3, SIZE - r * 0.55, r * 0.35, r * 0.25) <= 0, LAVA_YELLOW)
    return s


def goo_pool():
    """The goo pool (lava): its still frame, for when the animations are missing."""
    return lava_frame(0)


def stone_arch(s, stone, keystone=False):
    """A masonry arch filling the cell: blocks round a half-elliptical top (flatter
    than a circle, so it fits), on straight jambs. Returns the opening's shape."""
    opening = union(box(24, 33, 15, 15), ellipse(24, 18, 15, 9.5))
    frame = union(box(24, 33, 20.5, 15), ellipse(24, 18, 20.5, 15.2))
    s.fill(frame, cel(stone, 20, 14, 22, 22), INK, 1.4)
    for i in range(9):  # the joints between the arch stones
        a = math.pi + i * math.pi / 8
        s.line(24 + math.cos(a) * 15, 18 + math.sin(a) * 9.5, 24 + math.cos(a) * 20.5, 18 + math.sin(a) * 15.2, 0.8,
               stone[0])
    for y in (25, 34, 43):
        for x in (3.5, 44.5):
            s.paint(box(x, y, 3.5, 0.4) <= 0, stone[0])
    if keystone:
        key = poly([(20.5, 2.2), (27.5, 2.2), (26.2, 9.6), (21.8, 9.6)])
        s.fill(key, stone[3], INK, 1.0)
        s.paint(poly([(20.5, 2.2), (27.5, 2.2), (27.2, 3.8), (20.8, 3.8)]) <= 0, stone[4])
    return opening


def door(color):
    """An old wooden door, painted in its key's colour: an arched top in a stone frame,
    planks held by iron straps with curly hinges, a brass lock plate and a ring pull.
    Outside the arch it's see-through: the cave shows there."""
    tones = ramp(color, 0.2)
    stone = ramp((128, 120, 132), 0.16)
    iron = ramp((70, 66, 80), 0.16)
    s = Sprite()
    opening = stone_arch(s, stone)
    # The door: painted planks.
    s.fill(opening, cel(tones, 20, 16, 16, 20, soft=True), INK, 1.3)
    for x in (16.5, 24, 31.5):
        s.paint((opening <= 0) & (box(x, 26, 0.5, 30) <= 0), tones[0])
    for x, y0 in [(12.5, 14), (20, 9), (27.5, 22), (35, 12), (14, 34), (29, 38)]:  # grain
        s.paint((opening <= -1) & (segment(x, y0, x + 0.6, y0 + 6, 0.35) <= 0), tones[1])
    s.paint((opening <= -1) & (segment(12, 14, 17, 10.5, 0.7) <= 0), tones[4])
    # Iron straps with rivets, ending in curly hinges on the left.
    for y in (19, 39):
        s.fill(union(box(24, y, 15, 1.7), circle(10, y, 3.2)),
               iron[2], INK, 0.9)
        s.paint(circle(10, y, 1.4) <= 0, iron[1])
        for x in (17, 24, 31, 37):
            s.paint(circle(x, y, 0.8) <= 0, iron[4])
    # Brass lock plate with a keyhole, and a ring pull.
    s.fill(box(32.5, 27, 3.4, 5, 1), GOLD[2], dark(GOLD[0]), 1.0)
    s.paint(union(circle(32.5, 26, 1.2), poly([(31.7, 26.5), (33.3, 26.5), (33.8, 30), (31.2, 30)])) <= 0, INK)
    s.fill(cut(circle(26.5, 27.5, 3), circle(26.5, 27.5, 1.6)), iron[3], INK, 0.8)
    s.paint(box(24, 47, 20, 1.2) <= 0, stone[1])  # the step
    return s


def door_open(color, front=False):
    """The door swung open while a buddy goes through: the dark cave beyond in the
    arch, and the door seen edge on against the left jamb, in shadow. With front,
    only what's in front of the buddy (the arch, the door leaf and the step), the
    opening left see-through: the game draws that over them, so they pass behind it."""
    tones = ramp(dark(color, 0.7), 0.2)
    stone = ramp((128, 120, 132), 0.16)
    iron = ramp((70, 66, 80), 0.16)
    s = Sprite()
    opening = stone_arch(s, stone)
    inside = opening <= 0
    if front:
        s.alpha[inside] = 0  # the arch is drawn solid; open it up
    else:
        s.paint(inside, vgrad(CAVE[0], dark(CAVE[1], 0.8), 8, 46))
        s.paint(inside & (ellipse(24, 46, 13, 4) <= 0), CAVE[1])
    # The door leaf, turned away from us on its hinges: narrow, taller near us.
    leaf = poly([(9, 13), (16, 17), (16, 44), (9, 47)])
    s.fill(np.maximum(leaf, opening + 0.5), cel(tones, 12, 22, 6, 20, soft=True), INK, 1.0)
    for y0, y1 in ((19, 21.5), (39, 37.8)):  # the straps, in perspective
        s.line(9.5, y0, 15.5, y1, 1.3, iron[2])
    s.paint(box(24, 47, 20, 1.2) <= 0, stone[1])  # the step
    return s


def tilted_ellipse(cx, cy, rx, ry, angle):
    """An ellipse whose rx axis points along angle (radians)."""
    c, s_ = math.cos(angle), math.sin(angle)
    u = (X - cx) * c + (Y - cy) * s_
    v = -(X - cx) * s_ + (Y - cy) * c
    return (np.hypot(u / rx, v / ry) - 1) * min(rx, ry)


def chain(s, x0, y0, x1, y1, tones, link=3.6):
    """A chain stretched from (x0, y0) to (x1, y1): links alternating face on (a
    ring) and edge on (a bar)."""
    angle = math.atan2(y1 - y0, x1 - x0)
    count = int(math.hypot(x1 - x0, y1 - y0) / link) + 1
    for i in range(count):
        t = i / (count - 1)
        x, y = x0 + (x1 - x0) * t, y0 + (y1 - y0) * t
        if i % 2 == 0:
            ring = cut(tilted_ellipse(x, y, 3.2, 2.1, angle), tilted_ellipse(x, y, 1.9, 0.8, angle))
            s.fill(ring, tones[2], INK, 0.7)
            s.paint((ring <= 0) & ((X - x) * math.sin(angle) - (Y - y) * math.cos(angle) > 0.6), tones[3])
        else:
            dx, dy = math.cos(angle) * 3.0, math.sin(angle) * 3.0
            s.fill(segment(x - dx, y - dy, x + dx, y + dy, 1.8), tones[2], INK, 0.7)
            s.paint(segment(x - dx, y - dy, x + dx, y + dy, 0.6) <= 0, tones[4])


def chains_and_padlock(s):
    """Two chains stretched crosswise over the shut exit's opening, held by a
    padlock where they cross: no way through yet."""
    iron = ramp((132, 128, 146), 0.2)
    ends = [(9, 14, 39, 44), (39, 14, 9, 44)]
    for x0, y0, x1, y1 in ends:
        chain(s, x0, y0, x1, y1, iron)
    for x, y in [(9, 14), (39, 14), (9, 44), (39, 44)]:  # bolted into the stone
        s.fill(circle(x, y, 2.2), iron[2], INK, 0.8)
        s.paint(circle(x - 0.6, y - 0.6, 0.8) <= 0, iron[4])
    # The padlock: a shackle over the crossing, a brass body with a keyhole.
    shackle = cut(ellipse(24, 28.5, 3.8, 4.6), ellipse(24, 28.5, 2.3, 3.1))
    s.fill(np.maximum(shackle, Y - 31), iron[3], INK, 0.8)
    body = box(24, 34.5, 5.6, 4.6, 1.4)
    s.fill(body, cel(GOLD, 22.5, 32.5, 7, 6), INK, 1.0)
    s.paint(union(circle(24, 33.6, 1.1), poly([(23.3, 34), (24.7, 34), (25.1, 37), (22.9, 37)])) <= 0, INK)


# Glitter inside the open exit: x, y, size, phase (in frames).
EXIT_GLITTER = [(15, 40, 2.6, 0), (31, 37, 3.2, 1), (22, 30, 2.2, 2), (35, 25, 2.6, 3), (12, 26, 2.0, 1),
                (27, 18, 2.8, 0), (18, 16, 2.0, 3), (33, 44, 2.0, 2), (24, 41, 1.6, 3), (20, 22, 1.4, 0)]


def lift(open_, frame=0):
    """The level exit: an open masonry archway, no door, with a keystone and a
    threshold. Shut, it's dark inside; open, it's full of golden light and glitter
    that rises and twinkles, looping over four frames. Outside the arch it's
    see-through: the cave shows there."""
    s = Sprite()
    stone = ramp((150, 136, 120), 0.16)  # warmer than the doors' grey
    if open_:
        stone = ramp(mix((150, 136, 120), (255, 214, 120), 0.25), 0.16)
    opening = stone_arch(s, stone, keystone=True)
    inside = opening <= 0
    if open_:
        pulse = [0.0, 0.5, 1.0, 0.5][frame]
        glow = ramp(mix((255, 214, 120), (255, 228, 150), pulse), 0.12)
        s.paint(inside, glow[1])
        s.paint(inside & (ellipse(24, 32, 13, 17) <= 0), glow[2])
        s.paint(inside & (ellipse(24, 34, 9.5 + pulse, 13 + pulse) <= 0), glow[3])
        s.paint(inside & (ellipse(24, 36, 5.5 + pulse, 9 + pulse) <= 0), glow[4])
        s.paint(inside & (ellipse(24, 38, 2.6, 5.5) <= 0), (255, 252, 230))
        for x, y, size, phase in EXIT_GLITTER:
            t = ((frame + phase) % 4) / 4
            r = size * (0.55 + 0.6 * math.sin(math.pi * (t + 0.15)))
            yy = y - t * 6
            if r > 0.7:
                s.sparkle(x, yy, r * 1.6, WHITE if phase % 2 else (255, 246, 190))
            else:
                s.paint(circle(x, yy, 0.6) <= 0, WHITE)
        # Light catching the inner edge of the arch.
        rim = (opening > 0) & (opening <= 1.2) & (Y < 46)
        s.paint(rim, mix(stone[4], (255, 236, 170), 0.6))
    else:
        s.paint(inside, vgrad(CAVE[0], dark(CAVE[1], 0.8), 8, 46))
        s.paint(inside & (ellipse(24, 46, 13, 4) <= 0), CAVE[1])  # a little light on the floor
        chains_and_padlock(s)
    # The threshold: a worn stone step.
    s.fill(box(24, 46.2, 17, 1.6, 0.6), stone[2], INK, 0.8)
    s.paint(box(24, 45.2, 16, 0.5) <= 0, stone[4] if not open_ else (255, 240, 190))
    return s


# --- Objects -------------------------------------------------------------------

def drop():
    """A drop of glowing moss slime, falling."""
    s = Sprite()
    shape = union(circle(24, 30, 12), poly([(24, 5), (35, 25), (13, 25)]))
    s.paint(shape <= 0, cel(MOSS, 24, 28, 13, 17))
    s.paint(ellipse(18.5, 27, 2.4, 4.4) <= 0, MOSS_GLOW)
    s.paint(circle(20, 20, 1.2) <= 0, WHITE)
    return s.outline(dark(MOSS[0]), 2.0)


# Boulders and nuts share one egg shape, so they read as the same kind of thing:
# heavy stones. Only the surface tells them apart.
STONE_EGG = (24, 25.5, 19.5, 20.5)

# Seven greys for the boulder, from the shadow to the lit top, a touch cool.
GREYS = [(54, 52, 64), (78, 76, 88), (102, 100, 112), (128, 126, 136), (154, 152, 160), (182, 180, 186),
         (212, 210, 214)]


def boulder():
    """A natural grey stone, the same egg as a nut but a little lumpy: lit from the top
    left, its light broken up by bumps in the surface into patches of many greys,
    with a few pits and some grain."""
    s = Sprite()
    cx, cy, rx, ry = STONE_EGG
    shape = egg(*STONE_EGG) + (noise(61, 4) - 0.5) * 2.4  # lumpy at the edge
    dx, dy = (X - (cx - 2)) / rx, (Y - (cy - 2)) / ry
    d2 = dx * dx + dy * dy
    light = (dx * -0.55 + dy * -0.83) * 1.1 + (1 - np.minimum(d2, 1)) * 0.6
    # Bumps: two sizes of noise tilt the surface towards or away from the light.
    light = light + (noise(62, 5) - 0.5) * 0.8 + (noise(63, 11, 1) - 0.5) * 0.4
    tone = np.clip((light + 1.0) * 2.5, 0, 6).astype(int)
    rim = (d2 > 0.75) & (dx * -0.55 + dy * -0.83 < -0.5)  # light bouncing up on the lower right
    tone = np.where(rim & (tone < 2), 2, tone)
    s.paint(shape <= 0, np.array(GREYS, float)[tone])
    inside = shape <= -2
    # Pits: a dark hollow with light catching its lower edge.
    for x, y, r in [(30, 21, 1.5), (16, 32, 1.3), (27, 36, 1.1), (35, 30, 0.9), (20, 15, 0.8), (11, 24, 0.9)]:
        s.paint(inside & (circle(x + 0.5, y + 0.6, r) <= 0), GREYS[5])
        s.paint(inside & (circle(x, y, r) <= 0), GREYS[1])
    # A highlight, broken up by the bumps like the rest.
    s.paint((ellipse(16.5, 14.5, 5, 3.2) <= 0) & (noise(64, 8) > 0.42), GREYS[6])
    # Grain: specks, darker and lighter.
    rng = np.random.default_rng(41)
    for _ in range(24):
        x, y = rng.uniform(8, 40), rng.uniform(8, 43)
        s.paint((shape <= -2.5) & (circle(x, y, 0.5) <= 0), GREYS[6] if rng.random() < 0.35 else GREYS[1])
    return s.outline(dark(STONE[0]), 2.0)


def shade(tones, x, y, cx, cy, bias=0.0):
    """The ramp tone (fractional) of a flat facet facing out from (cx, cy) towards
    (x, y), lit from the top left."""
    dx, dy = x - cx, y - cy
    d = max((dx * dx + dy * dy) ** 0.5, 1e-6)
    v = (dx * -0.55 + dy * -0.83) / d + bias  # -1.4 .. 1.4
    t = np.clip((v + 1.1) / 2.2 * 4, 0, 4)
    lo = int(t)
    hi = min(lo + 1, 4)
    return mix(tones[lo], tones[hi], t - lo)


def emerald():
    """An emerald: a table in the middle, ringed by facets running out to the rim.
    Like the diamond: each facet split in two and shaded by the way it faces, with
    bright edges on the lit side."""
    s = Sprite()
    tones = ramp((36, 196, 96), 0.22)
    rim = [(15, 4), (33, 4), (44, 15), (44, 31), (24, 45), (4, 31), (4, 15)]
    table = [(18.5, 9.5), (29.5, 9.5), (35.5, 16), (32, 26), (16, 26), (12.5, 16)]
    cx, cy = 24, 19
    s.paint(poly(rim) <= 0, tones[2])
    r, t = rim, table
    facets = [[r[0], r[1], t[1], t[0]], [r[1], r[2], t[2], t[1]], [r[2], r[3], t[3], t[2]], [r[3], r[4], t[3]],
              [t[3], r[4], t[4]], [r[4], r[5], t[4]], [r[5], r[6], t[5], t[4]], [r[6], r[0], t[0], t[5]]]
    for f in facets:
        tris = [f] if len(f) == 3 else [[f[0], f[1], f[2]], [f[0], f[2], f[3]]]
        for k, tri in enumerate(tris):
            mx = sum(p[0] for p in tri) / 3
            my = sum(p[1] for p in tri) / 3
            s.paint(poly(tri) <= 0, shade(tones, mx, my, cx, cy, 0.18 if k == 0 else -0.18))
    # The table, lit, with a brighter corner.
    s.paint(poly(table) <= 0, vgrad(mix(tones[3], tones[4], 0.3), tones[3], 10, 26))
    s.paint(poly([t[0], t[1], t[5]]) <= 0, mix(tones[3], tones[4], 0.65))
    # Not quite clear: faint patches of lighter and darker green through the stone...
    stone = poly(rim) <= -0.5
    cloud = noise(29, 5)
    s.rgb[stone & (cloud > 0.62)] = s.rgb[stone & (cloud > 0.62)] * 0.82 + np.array(tones[4], float) * 0.18
    s.rgb[stone & (cloud < 0.36)] = s.rgb[stone & (cloud < 0.36)] * 0.86 + np.array(tones[0], float) * 0.14
    # ...and inclusions: a wispy feather, and a few flecks, pale and dark.
    for (x0, y0), (x1, y1) in [((27, 29), (30, 31.5)), ((30, 31.5), (31.5, 35)), ((29, 31), (27.5, 34))]:
        s.paint(segment(x0, y0, x1, y1, 0.3) <= 0, mix(tones[3], WHITE, 0.35))
    for x, y, c in [(15.5, 21, mix(tones[4], WHITE, 0.5)), (21, 35.5, dark(tones[0], 0.9)),
                    (34, 21.5, mix(tones[4], WHITE, 0.5)), (11, 28, dark(tones[0], 0.9)),
                    (25.5, 13.5, (214, 255, 200))]:
        s.paint(circle(x, y, 0.85) <= 0, c)
    # Edges: bright on the lit side, dark in the shadow.
    def edge(a, b):
        lit = ((a[0] + b[0]) / 2 - cx) * -0.55 + ((a[1] + b[1]) / 2 - cy) * -0.83 > -2
        s.line(*a, *b, 0.4, mix(tones[4], WHITE, 0.45) if lit else dark(tones[1], 0.9))
    for i in range(len(table)):
        edge(table[i], table[(i + 1) % len(table)])
    for a, b in [(r[0], t[0]), (r[1], t[1]), (r[2], t[2]), (r[3], t[3]), (r[4], t[3]), (r[4], t[4]),
                 (r[5], t[4]), (r[6], t[5]), (r[0], t[1]), (r[1], t[2]), (r[2], t[3]), (r[5], t[5]), (r[6], t[0])]:
        edge(a, b)
    s.sparkle(17, 11, 4.2)
    s.sparkle(36, 33, 1.8, mix(tones[4], WHITE, 0.6))
    return s.outline(dark(tones[0]), 2.0)


def diamond():
    """A brilliant-cut diamond: a crown of alternating triangle facets over the
    girdle, a pavilion of slivers narrowing to the point, bright edges and a little
    fire."""
    s = Sprite()
    tones = ramp((150, 214, 252), 0.22, 0.03)
    shape = [(12, 6), (36, 6), (46, 18), (24, 44), (2, 18)]
    s.paint(poly(shape) <= 0, tones[2])
    top = [(12, 6), (20, 6), (28, 6), (36, 6)]
    girdle = [(2, 18), (13, 18), (24, 18), (35, 18), (46, 18)]
    zig = [girdle[0], top[0], girdle[1], top[1], girdle[2], top[2], girdle[3], top[3], girdle[4]]
    crown_tones = [3, 4, 2.5, 3.5, 1.5, 2.5, 0.5]  # left to right; upward and downward triangles
    for k in range(7):
        tri = zig[k:k + 3]
        t = crown_tones[k]
        tone = mix(tones[int(t)], tones[min(int(t) + 1, 4)], t - int(t))
        s.paint(poly(tri) <= 0, tone)
    # Table: the middle of the top, the brightest.
    s.paint(poly([top[1], top[2], girdle[2]]) <= 0, mix(tones[4], WHITE, 0.15))
    # Pavilion: slivers from the girdle to the point, light on the left, dark on the right.
    point = (24, 44)
    marks = [2, 7.5, 13, 18.5, 24, 29.5, 35, 40.5, 46]
    pav_tones = [3, 2, 2.5, 1.5, 1.5, 0.5, 1, 0]
    for k in range(8):
        t = pav_tones[k]
        tone = mix(tones[int(t)], tones[min(int(t) + 1, 4)], t - int(t))
        s.paint(poly([(marks[k], 18), (marks[k + 1], 18), point]) <= 0, tone)
    # Girdle: a thin bright band.
    s.paint((poly(shape) <= 0) & (box(24, 18.3, 23, 0.55) <= 0), tones[4])
    # Edges: bright lines on the crown, softer ones on the pavilion.
    for k, ((x0, y0), (x1, y1)) in enumerate(zip(zig, zig[1:])):
        s.line(x0, y0, x1, y1, 0.4, mix(tones[4], WHITE, 0.5) if k < 5 else tones[3])
    for k in (1, 3, 5, 7):
        s.line(marks[k], 18, *point, 0.4, mix(tones[3], WHITE, 0.3) if k < 4 else tones[2])
    # Fire: a few flecks of colour.
    for x, y, c in [(30.5, 24, (255, 168, 214)), (18, 27, (255, 236, 150)), (27, 32, (170, 255, 214)),
                    (38.5, 13, (255, 200, 150))]:
        s.paint(circle(x, y, 0.9) <= 0, c)
    s.sparkle(15, 12, 4.2)
    s.sparkle(33, 27, 1.8, mix(tones[4], WHITE, 0.6))
    return s.outline(dark(tones[0]), 2.0)


def nut():
    """A nut: the same egg shape as a boulder, but a rough, knobbly brown crust, like
    a geode before it's cracked open."""
    s = Sprite()
    crust = ramp((156, 112, 74), 0.2)
    shape = egg(*STONE_EGG)
    s.paint(shape <= 0, cel(crust, 22, 23, 21, 22))
    # Knobs all over: small bumps, lit on top, with a shadow below.
    rng = np.random.default_rng(97)
    knobs = [(gx * 6.5 + 4 + rng.uniform(-1.6, 1.6) + (gy % 2) * 3.2, gy * 6 + 6 + rng.uniform(-1.4, 1.4),
              rng.uniform(1.7, 2.8)) for gy in range(7) for gx in range(7)]  # evenly spread
    for x, y, r in knobs:
        inside = egg(*STONE_EGG) <= -r - 0.5
        lit = 1 if (x - 24) * -0.6 + (y - 25) * -0.8 > -4 else 0
        s.paint(inside & (circle(x + 0.5, y + 0.7, r) <= 0), crust[0 + lit])
        s.paint(inside & (circle(x, y, r) <= 0), crust[1 + lit * 2])
        s.paint(inside & (circle(x - r * 0.35, y - r * 0.35, r * 0.4) <= 0), crust[2 + lit * 2])
    # A few pits.
    for (x, y) in [(30, 20), (17, 31), (27, 37), (34, 30)]:
        s.paint(circle(x, y, 1.0) <= 0, dark(crust[0], 0.7))
    s.paint(ellipse(16.5, 14.5, 3.6, 2.2) <= 0, crust[4])
    return s.outline(dark(crust[0]), 2.0)


def star_opal():
    """A star opal: a smooth, deep blue and violet stone with patches of coloured fire
    in it and a six-rayed star of light. Nothing else in the caves looks like it."""
    s = Sprite()
    shape = ellipse(24, 25, 20, 18)
    down = np.clip((Y - 8) / 34, 0, 1)[..., None]
    body = np.array((74, 128, 250.0)) * (1 - down) + np.array((132, 56, 224.0)) * down
    # The fire: soft-edged patches, each colour with a noise of its own.
    for seed, color, level in ((81, (40, 226, 206), 0.52), (84, (255, 84, 178), 0.52), (88, (255, 196, 84), 0.62)):
        patch = np.clip((noise(seed, 5) - level) * 7, 0, 0.9)[..., None]
        body = body * (1 - patch) + np.array(color, float) * patch
    glow = np.clip(1 - np.hypot(X - 23, Y - 24) / 14, 0, 1)[..., None] ** 1.5 * 0.4  # round the star
    body = body * (1 - glow) + 255 * glow
    shadow = np.clip(((X - 19) / 22) ** 2 + ((Y - 19) / 21) ** 2 - 0.55, 0, 1)[..., None] * 0.6
    body = body * (1 - shadow) + np.array((44, 22, 110.0)) * shadow
    s.paint(shape <= 0, body)
    for k in range(3):
        a, r = math.pi * (k / 3 + 0.5), 14 if k == 0 else 12.5
        dx, dy = math.cos(a), math.sin(a)
        px, py = -dy * 1.5, dx * 1.5
        ray = [(23 + dx * r, 24 + dy * r), (23 + px, 24 + py), (23 - dx * r, 24 - dy * r), (23 - px, 24 - py)]
        s.paint((shape <= -1) & (poly(ray) <= 0), WHITE)
    s.paint(circle(23, 24, 2.6) <= 0, WHITE)
    s.paint(ellipse(14.5, 14.5, 3.4, 2) <= 0, WHITE)
    return s.outline((40, 22, 88), 2.0)


def hard_nut(cracked=False):
    """PLACEHOLDER. A hard nut: the nut's egg in a dark iron-blue shell with two
    bands of rivets; cracked: the opal gleams through the cracks."""
    s = Sprite()
    shell = ramp((92, 100, 132), 0.2)
    shape = egg(*STONE_EGG)
    s.paint(shape <= 0, cel(shell, 22, 23, 21, 22))
    for y in (17, 34):
        s.paint((shape <= 0) & (np.abs(Y - y - (X - 24) ** 2 / 90) <= 2.6), shell[1])
        for x in (10, 17, 24, 31, 38):
            yy = y + (x - 24) ** 2 / 90
            s.paint((shape <= -1) & (circle(x, yy, 1.5) <= 0), shell[4])
    s.paint(ellipse(16.5, 12.5, 3.6, 2.2) <= 0, shell[4])
    if cracked:
        points = [(25, 6), (21, 14), (28, 20), (21, 27), (27, 34), (23, 43)]
        for width, color in ((2.4, dark(shell[0], 0.6)), (1.0, (255, 206, 246))):
            for a, b in zip(points, points[1:]):
                s.paint((shape <= 0) & (segment(*a, *b, width) <= 0), color)
            for a, b in (((28, 20), (37, 17)), ((21, 27), (11, 25))):
                s.paint((shape <= 0) & (segment(*a, *b, width * 0.8) <= 0), color)
    return s.outline(dark(shell[0]), 2.0)


def chest(full=False):
    """PLACEHOLDER. A wooden treasure chest; full: open a crack, gems gleaming."""
    s = Sprite()
    wood, iron = ramp((150, 92, 48), 0.18), ramp((236, 180, 62), 0.2)
    lid = 14 if full else 18
    if full:
        s.paint(box(24, 22, 17, 7) <= 0, (52, 28, 30))
        for x, y, c in ((12, 24, (60, 214, 116)), (19, 22, (240, 60, 90)), (27, 23, (170, 224, 255)),
                        (35, 24, (60, 214, 116))):
            s.fill(circle(x, y, 4), c, INK, 0.8)
            s.paint(circle(x - 1.2, y - 1.4, 1.1) <= 0, WHITE)
    s.paint(box(24, 34, 19, 9, 1.5) <= 0, vgrad(wood[3], wood[1], 25, 43))
    s.paint(cut(ellipse(24, lid, 20, 11), box(24, lid + 12, 24, 10)) <= 0, vgrad(wood[4], wood[2], lid - 10, lid + 2))
    for x in (9, 39):
        s.paint(box(x, 34, 2, 9) <= 0, iron[2])
        s.paint(box(x, lid - 3, 2, 5) <= 0, iron[3])
    s.paint(box(24, 26.5, 19, 1.4) <= 0, iron[3])
    s.fill(box(24, 30, 4, 4.5, 1), iron[3], dark(iron[0]), 1)
    s.paint(circle(24, 30, 1.5) <= 0, INK)
    return s.outline(dark(wood[0]), 2.0)


def dwarf(pose="walk", frame=0):
    """PLACEHOLDER. The greedy dwarf, heading right: a round steel helmet, a big red
    beard, a green coat and boots. pose: walk, dig, angry (stamping his foot), beer
    (0: a full mug, 1: drinking, 2: foam in his beard), panic, or, with a dark red
    face, fury-run, fury-dig or fury-stamp (both fists up)."""
    s = Sprite()
    fury, panic = pose.startswith("fury"), pose == "panic"
    run, stamp = pose == "fury-run", pose == "fury-stamp"
    roar = fury and (frame == 1 or run)
    angry = pose == "angry" or fury
    coat, steel = ramp((62, 128, 92), 0.18), ramp((150, 164, 186), 0.2)
    helmet, brass = ramp((132, 172, 222), 0.2), ramp((236, 180, 62), 0.2)
    beard = ramp((226, 78, 34), 0.17)
    skin = ramp((206, 26, 34) if fury else (236, 104, 84) if angry else (244, 190, 150), 0.14)
    boots, glove = (96, 62, 44), (166, 112, 66)
    top = -1 if panic else 0 if pose == "beer" else 1 - 2 * frame if run else frame  # how far he's sunk down
    if run:  # long strides: legs apart, then one passing the other with a knee up
        back, front = ((11, 41.5), (38, 42.5)) if frame == 0 else ((21, 43), (31, 38))
    elif pose == "fury-dig":  # braced
        back, front = (13, 43), (37, 43)
    else:
        step = 3 if frame and pose in ("walk", "dig") else 0
        up = 0 if not frame else 5 if pose == "angry" else 7 if stamp else 0
        back, front = (18 - step, 43), (31 + step, 43 - up)
    for x, y in (back, front):
        s.fill(ellipse(x, y, 6, 3.6), boots, INK, 1.4)

    def arm(x0, y0, x1, y1):
        s.line(x0, y0, x1, y1, 4.2, INK)
        s.line(x0, y0, x1, y1, 2.8, coat[2])
        s.fill(circle(x1, y1, 3.6), glove, INK, 1.2)
    if stamp:  # shaking both fists
        arm(13, 31, 6, 17 + 4 * frame)
        arm(35, 31, 43, 21 - 4 * frame)
    if run:  # the arm behind him
        arm(14, 31, *((5, 35) if frame == 0 else (8, 26)))
    if panic:  # arms up in the air
        for x0, x1 in ((13, 6), (35, 42)):
            s.line(x0, 31, x1, 15, 4.4, INK)
            s.line(x0, 31, x1, 15, 3.0, coat[2])
            s.fill(circle(x1, 13, 3), skin[2], INK, 1.2)
    s.fill(ellipse(24, 33 + top * 0.6, 14, 10), cel(coat, 24, 32, 14, 10), INK, 1.6)
    s.fill(ellipse(25, 21 + top, 11.5, 9.5), cel(skin, 25, 20, 12, 10), INK, 1.6)
    s.fill(poly([(12, 24 + top), (39, 24 + top), (36, 34 + top), (27, 41 + top * 0.6), (16, 35 + top)]),
           vgrad(beard[3], beard[1], 22 + top, 42), INK, 1.4)
    for x in (18, 24, 30):
        s.line(x, 28 + top, x + 1.5, 35 + top, 0.5, beard[0])
    if roar:
        s.fill(ellipse(26, 31.5 + top, 7.5, 4.6), (74, 20, 30), INK, 1)
        for x in (21, 24.4, 27.8, 31.2):
            s.paint(poly([(x - 1.6, 28 + top), (x + 1.6, 28 + top), (x, 31.4 + top)]) <= 0, WHITE)
    elif panic:
        s.fill(ellipse(26, 31 + top, 4.2, 5), (74, 30, 40), INK, 1)
    elif angry:
        s.fill(box(26, 30.5 + top, 5, 1.8, 1), WHITE, INK, 1)  # gritted teeth
        for x in (23.5, 26, 28.5):
            s.line(x, 29 + top, x, 32 + top, 0.3, INK)
    s.fill(ellipse(30, 23.5 + top, 5, 3.8), skin[2], INK, 1.2)
    if panic:
        eyes(s, 16.5 + top, (20.5, 32), 4.4, (0, 0))
    elif pose == "beer" and frame:  # shut with delight
        for x in (21, 32):
            s.line(x - 2.4, 18.5, x, 16.6, 0.8, INK)
            s.line(x, 16.6, x + 2.4, 18.5, 0.8, INK)
    elif fury:
        for x in (22, 32):
            s.fill(ellipse(x, 17.8 + top, 3.6, 3.4), (255, 226, 70), INK, 1.2)
            s.paint(circle(x + 0.8, 18.4 + top, 1.2) <= 0, INK)
    else:
        eyes(s, 17.5 + top, (22, 32), 3.0, (1, 0.2))
    lift = 3 if panic else 0  # the helmet jumps off his head
    s.fill(cut(ellipse(25, 14 + top - lift, 14, 11), box(25, 24 + top - lift, 18, 9)),
           cel(helmet, 25, 11 + top - lift, 14, 11), INK, 1.6)
    s.fill(box(25, 14.5 + top - lift, 15, 1.7, 1), brass[3], INK, 1)
    if run:
        arm(33, 33, *((42, 26) if frame == 0 else (39, 36)))
    if angry:
        for (x0, y0), (x1, y1) in (((17, 15), (25.5, 19)), ((37, 15), (28.5, 19))):
            s.line(x0, y0 + top, x1, y1 + top, 1.5, dark(beard[0], 0.7))
        steam = (232, 236, 244)
        if run:  # it trails behind him
            for x, y, r in ((7, 14, 3.4), (3, 8, 2.4)) if frame == 0 else ((6, 11, 3.0), (3.5, 18, 2.4)):
                s.fill(circle(x, y, r), steam, INK, 1)
        else:  # out of both ears
            for x, side in ((7, -1), (43, 1)):
                for k in range(1 + frame):
                    if pose != "fury-dig" or side < 0:
                        s.fill(circle(x + side * k * 0.5, (9 if stamp else 14) - 6.5 * k, 3.2 - 0.6 * k), steam, INK, 1)
    if pose == "beer":
        ale, foam = (242, 176, 52), (255, 250, 236)
        if frame == 1:  # tipped up in front of his mouth
            mug = poly([(27, 25), (36, 16), (44, 24), (35, 33)])
            s.fill(mug, ale, INK, 1.4)
            s.paint((mug <= 0) & (X + Y < 56), foam)
            s.line(37, 20, 40, 23, 0.7, (255, 220, 130))
        else:
            s.paint(np.abs(circle(43, 33, 3.4)) <= 1.8, INK)
            s.paint(np.abs(circle(43, 33, 3.4)) <= 0.8, (206, 214, 226))
            s.fill(box(36, 33, 5, 6, 1), ale, INK, 1.4)
            for x in (33.5, 37):
                s.line(x, 31, x, 37, 0.6, (255, 220, 130))
            if frame == 0:
                for x, y, r in ((32.5, 27, 2.8), (36.5, 26, 3.2), (40, 27.4, 2.4)):
                    s.fill(circle(x, y, r), foam, INK, 1)
                s.paint(box(36, 27.6, 4.6, 1.8) <= 0, foam)
        if frame == 2:
            for x, y, r in ((21, 26.5, 2.4), (25, 27.6, 2.8), (29.5, 28, 2.8), (33.5, 27, 2.2)):
                s.paint(circle(x, y, r) <= 0, foam)
            for x, y, r in ((42, 20, 1.6), (45, 15, 2.1), (42.5, 8.5, 2.6)):  # hic!
                s.fill(circle(x, y, r), (190, 222, 250), INK, 0.8)
    if pose == "fury-dig":  # with both hands, as hard as he can
        hand, tip = ((33, 27), (41, 5)) if frame == 0 else ((35, 33), (45, 38))
        s.paint(segment(26, 33, *tip, 2.8) <= 0, INK)
        s.paint(segment(26, 33, *tip, 1.6) <= 0, (150, 96, 54))
        blade = [(31, 3), (41, 4.5), (46, 13)] if frame == 0 else [(45, 26), (46, 37), (38, 45)]
        for width, color in ((3.2, INK), (1.9, steel[3])):
            for a, b in zip(blade, blade[1:]):
                s.paint(segment(*a, *b, width) <= 0, color)
        for x, y in ((hand[0] - 5, hand[1] + (4 if frame == 0 else 0)), hand):
            s.fill(circle(x, y, 3.2), glove, INK, 1.2)
        if frame:  # chips fly
            for x, y in ((40, 24), (34, 43), (45, 20)):
                s.fill(circle(x, y, 1.4), (255, 214, 96), INK, 0.8)
    if pose == "dig":
        tip = (42, 8) if frame == 0 else (44, 36)
        s.paint(segment(24, 32, *tip, 2.4) <= 0, INK)
        s.paint(segment(24, 32, *tip, 1.3) <= 0, (150, 96, 54))
        dx, dy = (5, 6) if frame == 0 else (-3, 8)
        s.paint(segment(tip[0] - dx, tip[1] - dy, tip[0] + dx * 0.6, tip[1] + dy * 0.9, 2.8) <= 0, INK)
        s.paint(segment(tip[0] - dx, tip[1] - dy, tip[0] + dx * 0.6, tip[1] + dy * 0.9, 1.6) <= 0, steel[3])
    return s


def dwarf_sack():
    """PLACEHOLDER. The sack on his back, drawn over him while there's something in it."""
    s = Sprite()
    cloth = ramp((198, 164, 108), 0.17)
    s.fill(ellipse(9.5, 30, 7.5, 8.5), cel(cloth, 9, 29, 8, 9), INK, 1.4)
    s.fill(ellipse(13, 21, 3, 2.4), cloth[3], INK, 1.2)
    return s


def bomb(frame=None):
    """An iron ball with a riveted brass belt round its middle, a ridged neck and a
    twisted fuse; frame: the spark's flicker (None: the still sprite)."""
    s = Sprite()
    iron = ramp((54, 56, 90), 0.2)
    brass = ramp((190, 146, 70), 0.2)
    ball = circle(24, 28, 17)
    s.paint(ball <= 0, cel(iron, 24, 28, 17))
    # Rim light on the lower right, a cool blue.
    s.paint((ball <= 0) & (ball >= -1.4) & (X > 27) & (Y > 31), mix(iron[3], (120, 150, 230), 0.4))
    # The belt follows the ball's middle, seen a little from above.
    dx = np.clip((X - 24) / 17, -1, 1)
    mid = 26.5 + 3.5 * np.sqrt(1 - dx * dx)
    inside = ball <= -0.2
    s.paint(inside & (np.abs(Y - mid) <= 2.4), cel(brass, 20, 26, 20, 20))
    s.paint(inside & (np.abs(Y - (mid - 2.0)) <= 0.45), brass[4])
    s.paint(inside & (np.abs(Y - (mid + 2.1)) <= 0.45), brass[0])
    for x in (12, 18, 24, 30, 36):
        y = 26.5 + 3.5 * (1 - ((x - 24) / 17) ** 2) ** 0.5
        s.paint(circle(x, y, 1.15) <= 0, brass[1])
        s.paint(circle(x - 0.3, y - 0.3, 0.75) <= 0, brass[3])
        s.paint(circle(x - 0.5, y - 0.5, 0.3) <= 0, brass[4])
    # Scratches, and the shine.
    for x0, y0, x1, y1 in [(31, 18, 34, 20.5), (33, 17, 35, 18.5), (13, 37, 15.5, 39)]:
        s.line(x0, y0, x1, y1, 0.35, iron[3])
    s.paint(ellipse(17, 20, 4.5, 2.6) <= 0, (200, 204, 236))
    s.paint(circle(23, 16.5, 1.0) <= 0, (200, 204, 236))
    # The neck: a metal collar with ridges.
    s.fill(box(24, 10.5, 5, 3.2, 1), METAL[2], dark(METAL[0]), 1.2)
    s.paint(box(21, 10.5, 1.1, 2.6) <= 0, METAL[4])
    s.paint(box(27.5, 10.5, 1.0, 2.6) <= 0, METAL[1])
    for y in (9.2, 11.8):
        s.paint(box(24, y, 4.6, 0.3) <= 0, dark(METAL[0], 0.8))
    s.outline(INK, 2.0)
    # The fuse, twisted.
    s.line(25, 7, 28, 3, 1.6, WOOD[2])
    for t in (0.2, 0.5, 0.8):
        x, y = 25 + 3 * t, 7 - 4 * t
        s.line(x - 0.9, y - 0.4, x + 0.9, y + 0.6, 0.35, WOOD[0])
        s.paint(circle(x - 0.5, y - 0.6, 0.45) <= 0, WOOD[4])
    if frame is None:
        s.sparkle(30.5, 2.5, 3, (255, 220, 90))
    else:
        size = [3.0, 4.2, 2.4, 3.6][frame]
        color = [(255, 220, 90), (255, 240, 150), (255, 170, 70), (255, 230, 120)][frame]
        s.sparkle(30.5, 2.5 + (frame % 2) * 0.3, size, color)
    return s


def dynamite(lit=False):
    """A single, fat stick of dynamite, standing up: a red paper tube rolled in a
    spiral, a cardboard end cap, a cream label with red stripes and TNT on it, and
    a twisted fuse curling out of the top; lit, the fuse's end sparks."""
    s = Sprite()
    red = ramp((214, 50, 40), 0.2)
    tube = box(24, 30.5, 6.2, 15.5, 2.2)
    s.fill(tube, cel(red, 24, 30, 7, 16, soft=True), dark(red[0]), 1.4)
    paper = tube <= -0.8
    # The rolled paper: spiral seams, lit above and shadowed below.
    for y in (19.5, 24, 39.5, 44):
        s.paint(paper & (segment(17.8, y + 1.8, 30.2, y - 1.8, 0.3) <= 0), red[3])
        s.paint(paper & (segment(17.8, y + 2.6, 30.2, y - 1.0, 0.3) <= 0), red[1])
    s.paint((tube <= -1) & (box(20.6, 30.5, 1.3, 14) <= 0), red[4])  # shine
    s.paint((tube <= -1) & (box(28.2, 30.5, 0.9, 14) <= 0), red[1])  # shadow side
    # The label, shaded round the tube, with red stripes and a warning diamond.
    band = box(24, 32, 6.6, 3.2, 0.5)
    s.fill(band, SAND[3], dark(SAND[0]), 1.0)
    s.paint((band <= 0) & (X < 19.8), SAND[4])
    s.paint((band <= 0) & (X > 28.2), SAND[1])
    for y in (29.7, 34.3):
        s.paint((band <= 0) & (box(24, y, 6.6, 0.4) <= 0), red[2])
    for x in (19.9, 28.1):  # T N T, in tiny block letters
        s.paint((box(x, 30.9, 1.6, 0.45) <= 0) | (box(x, 32.4, 0.45, 1.9) <= 0), INK)
    s.paint((box(22.6, 32, 0.45, 1.6) <= 0) | (box(25.4, 32, 0.45, 1.6) <= 0) |
            (segment(22.8, 30.6, 25.2, 33.4, 0.45) <= 0), INK)
    # The end cap on top: a cardboard disc with a ring pressed in.
    s.fill(ellipse(24, 15.5, 5.8, 2.0), SAND[2], dark(SAND[0]), 1.0)
    s.paint((ellipse(24, 15.5, 3.6, 1.2) <= 0) & (ellipse(24, 15.5, 2.9, 0.8) > 0), SAND[1])
    s.paint(ellipse(21.5, 15.0, 1.4, 0.5) <= 0, SAND[4])
    s.outline(INK, 1.4)
    # The fuse, curling out of the cap, twisted.
    fuse = [(24, 15.5), (24.5, 11), (28, 7.5), (31, 6)]
    for (x0, y0), (x1, y1) in zip(fuse, fuse[1:]):
        s.line(x0, y0, x1, y1, 1.4, WOOD[1])
    for x, y in [(24.2, 13.2), (24.8, 10.4), (26.6, 8.8), (29.3, 6.8)]:
        s.paint(circle(x - 0.3, y - 0.3, 0.5) <= 0, WOOD[3])
    if lit:
        s.paint(circle(32, 5, 4.4) <= 0, (255, 150, 40))
        s.paint(circle(32, 5, 2.6) <= 0, (255, 230, 120))
        s.sparkle(32, 5, 4.2, (255, 255, 230))
        for (x, y) in [(38, 4), (27, 2.5), (36, 10)]:
            s.paint(circle(x, y, 0.8) <= 0, (255, 200, 80))
    else:
        s.paint(circle(31.3, 5.8, 1.2) <= 0, (255, 200, 70))
    return s


def checkpoint(lit=False, flicker=0):
    """An old hurricane oil lantern: a wire bail over a domed, vented cap, air tubes
    down both sides with collars at their joints, a bulging glass globe in a wire
    guard, and a squat brass fuel tank with a pressed ring, a filler cap and a wick
    knob. Unlit, it's dark and sooty, its glass dim; lit, the globe glows brightest
    round the flame, which leans and stretches by flicker (0..3)."""
    s = Sprite()
    if lit:
        brass = ramp((172, 136, 84), 0.17, 0.04)  # old, dull brass
        iron = ramp((104, 100, 104), 0.16, 0.03)
        glass = ramp((255, 226, 140), 0.1)
        rust = [(98, 50, 34), (140, 72, 40), (178, 102, 56)]
    else:
        brass = ramp((100, 84, 62), 0.13, 0.03)
        iron = ramp((62, 58, 64), 0.12, 0.03)
        glass = ramp((66, 52, 54), 0.08)
        rust = [(66, 36, 28), (94, 52, 34), (120, 70, 44)]
    edge = dark(iron[0], 0.7)  # dark metal edges, not black ink lines
    # The bail: a wire loop over the top, with a wooden grip.
    bail = cut(ellipse(24, 14, 13, 12.5), ellipse(24, 14, 11.8, 11.3))
    s.fill(np.maximum(bail, Y - 13), iron[3], edge, 0.9)
    s.paint((np.maximum(bail, Y - 13) <= 0) & (Y < 6.5) & (np.abs(X - 24) < 2.2), iron[4])
    # The air tubes, with collars where they join the cap and the tank.
    for x in (12, 36):
        s.fill(box(x, 27, 1.7, 13, 0.9), cel(iron, x, 27, 2.5, 16, soft=True), edge, 1.0)
        s.paint(box(x - 0.6, 27, 0.5, 11.5) <= 0, iron[4])
        for y in (18.5, 36.5):
            s.fill(box(x, y, 2.3, 0.8, 0.3), iron[2], edge, 0.7)
            s.paint(box(x - 0.6, y - 0.3, 1.2, 0.3) <= 0, iron[4])
    s.fill(box(24, 14.2, 13, 1.3, 0.6), iron[2], edge, 1.0)
    # The globe: glass, brightest round the flame and dimmer to its edge when lit;
    # dark and smoky when not.
    globe = ellipse(24, 25.5, 9, 10.5)
    r = np.sqrt(((X - 24) / 9) ** 2 + ((Y - 28.5) / 10.5) ** 2)[..., None]
    if lit:
        inner, outer = np.array((255, 248, 214), float), np.array(glass[1], float)
        shade = np.clip(r * 1.1, 0, 1)
    else:
        inner, outer = np.array(glass[2], float), np.array(glass[0], float)
        shade = np.clip(r * 0.9 + (25.5 - Y[..., None]) / 22, 0, 1)  # soot towards the top
    s.fill(globe, inner * (1 - shade) + outer * shade, edge, 1.2)
    # The back of the wire guard, seen through the glass.
    for x in (21.5, 26.5):
        s.paint((globe <= -1) & (segment(x, 17, x, 34, 0.35) <= 0), glass[1] if lit else glass[3])
    s.fill(box(24, 34.5, 2.6, 1.2, 0.4), brass[1], edge, 0.6)  # the wick's burner
    if lit:
        lean = [0.0, 0.8, 0.0, -0.8][flicker]
        h = [10.0, 11.0, 10.5, 9.5][flicker]
        base = 33.2

        def flame(rx, height, dx=0.0):
            # A teardrop standing on the wick, its tip leaning.
            cy = base - height * 0.5
            tip = poly([(24 + lean * 2.2 + dx, base - height * 1.05), (24 + rx * 0.95 + dx, cy + 0.5),
                        (24 - rx * 0.95 + dx, cy + 0.5)])
            return union(egg(24 + dx, cy + height * 0.15, rx, height * 0.38, 0.3), tip)

        s.fill(flame(4.2, h), (255, 120, 24), dark((200, 70, 20), 0.6), 0.8)
        s.paint(flame(2.9, h * 0.78, lean * 0.4) <= 0, (255, 204, 60))
        s.paint(flame(1.6, h * 0.5, lean * 0.2) <= 0, (255, 252, 222))
        s.paint(ellipse(24, base - 0.6, 1.1, 0.9) <= 0, (90, 140, 255))  # blue at the wick
    else:
        s.line(24, 33.5, 24, 31.8, 1.2, INK)  # a cold, black wick
    # Reflections: a long glint down the left of the glass, a short one on the right.
    s.paint(cut(ellipse(24, 25.5, 6.8, 8.8), ellipse(25.6, 25.5, 6.8, 9.4)) <= 0, WHITE if lit else glass[4])
    s.paint(segment(30.2, 21, 30.8, 24.5, 0.45) <= 0, WHITE if lit else glass[3])
    s.paint(circle(29.6, 19.4, 0.5) <= 0, WHITE if lit else glass[3])
    # The front of the guard: two wires down, one round the middle.
    for x in (19.2, 28.8):
        s.paint(segment(x, 17, x, 34.5, 0.7) <= 0, iron[1])
    ring = [(15.6, 25.2), (19.2, 26.6), (24, 27.2), (28.8, 26.6), (32.4, 25.2)]
    for (x0, y0), (x1, y1) in zip(ring, ring[1:]):
        s.paint(segment(x0, y0, x1, y1, 0.55) <= 0, iron[1])
        s.paint(segment(x0, y0 - 0.45, x1, y1 - 0.45, 0.2) <= 0, iron[3])
    # The cap: a brass dome, ridged, with a row of vent holes.
    dome = np.maximum(ellipse(24, 15, 9.5, 6), Y - 15.5)
    s.fill(dome, cel(brass, 21, 13, 9, 6), edge, 1.2)
    s.paint((dome <= -0.6) & (np.abs(Y - 11.4) < 0.35), brass[4])
    for x in (18.5, 21.5, 24.5, 27.5):
        s.paint(ellipse(x + 0.3, 13.3, 0.9, 0.7) <= 0, brass[0])
        s.paint(ellipse(x + 0.3, 13.9, 0.8, 0.25) <= 0, brass[3])
    s.fill(box(24, 15.5, 10, 1.2, 0.6), brass[2], edge, 1.0)
    for x in (16, 32):  # rivets on the rim
        s.paint(circle(x, 15.4, 0.55) <= 0, brass[4])
    s.fill(circle(24, 8.6, 2), brass[3], edge, 0.9)
    s.paint(circle(23.3, 7.9, 0.6) <= 0, brass[4])
    # The tank: a pressed ring round it, a filler cap and the wick's knob.
    s.fill(ellipse(24, 39.5, 13, 5), cel(brass, 20, 37.5, 14, 6), edge, 1.2)
    s.paint(box(24, 36.2, 8, 0.6, 0.3) <= 0, brass[4])
    tank = ellipse(24, 39.5, 13, 5) <= -0.6
    s.paint(tank & (np.abs(ellipse(24, 38.7, 12, 4.4)) < 0.35) & (Y > 39.5), brass[1])
    s.paint(tank & (np.abs(ellipse(24, 39.5, 12, 4.4)) < 0.3) & (Y > 40.2), brass[3])
    for x, y in [(17, 41.5), (30, 42.5), (21.5, 43)]:  # tarnish
        s.paint(circle(x, y, 0.5) <= 0, brass[1])
    s.fill(ellipse(16, 37.2, 2.0, 1.0), brass[3], edge, 0.7)  # filler cap
    s.fill(box(33.5, 39.6, 1.1, 1.3, 0.4), iron[2], edge, 0.7)  # wick knob
    s.paint(box(33.2, 39.2, 0.4, 0.8) <= 0, iron[4])
    s.fill(box(24, 45, 9, 1.1, 0.5), brass[1], edge, 0.9)
    s.paint(box(24, 44.5, 8, 0.3) <= 0, brass[3])
    # Rust on the cap, the tank and the tubes (inside their edges): patches worked
    # into the metal, worst low down, fine specks, and streaks run down from the joints.
    metal = (dome <= -0.6) | (ellipse(24, 39.5, 13, 5) <= -0.6) | (box(12, 27, 1.7, 13, 0.9) <= -0.3) | \
        (box(36, 27, 1.7, 13, 0.9) <= -0.3) | (box(24, 14.2, 13, 1.3, 0.6) <= -0.3)

    def corrode(mask, color, amount):
        s.rgb[mask] = s.rgb[mask] * (1 - amount) + np.array(color, float) * amount

    blotch = noise(81, 6) - np.clip((Y - 30) / 60, 0, 0.08)
    corrode(metal & (blotch < 0.3), rust[1], 0.5)
    corrode(metal & (blotch < 0.24), rust[0], 0.45)
    speck = noise(82, 16, 1)
    corrode(metal & (speck > 0.76), rust[2], 0.7)
    corrode(metal & (speck < 0.2), rust[0], 0.6)
    for x, y0, y1 in [(17.5, 16.5, 19.5), (29, 16.5, 18.8), (12.4, 19.5, 23), (36.4, 19.5, 22), (19.5, 38, 42.5),
                      (28.5, 37.5, 41.5), (16, 38.2, 41)]:
        corrode(metal & (segment(x, y0, x, y1, 0.35) <= 0), rust[1], 0.6)
    return s


def key(color):
    tones = ramp(color, 0.2)
    s = Sprite()
    bow = cut(circle(15, 24, 10), circle(15, 24, 4.2))
    s.paint(bow <= 0, cel(tones, 15, 24, 10))
    s.paint(box(32, 24, 12, 2.8, 1) <= 0, tones[2])
    s.paint(box(32, 22.4, 12, 0.8) <= 0, tones[4])
    s.paint(box(36, 30, 2.0, 4, 0.6) <= 0, tones[1])
    s.paint(box(42, 29, 2.0, 3, 0.6) <= 0, tones[1])
    s.outline(dark(tones[0]), 2.0)
    s.sparkle(10, 17, 3)
    return s


# --- Enemies -------------------------------------------------------------------

def eyes(s, y, xs, r=4.2, look=(1, 0), iris=None):
    """Big cartoon eyes: white, a coloured iris, a pupil and a shine."""
    for x in xs:
        s.fill(ellipse(x, y, r, r * 1.15), WHITE, INK, 1.2)
        px, py = x + look[0] * r * 0.3, y + look[1] * r * 0.3
        if iris:
            s.paint(circle(px, py, r * 0.62) <= 0, iris)
        s.paint(circle(px, py, r * 0.38) <= 0, INK)
        s.paint(circle(px - r * 0.25, py - r * 0.3, r * 0.2) <= 0, WHITE)


# Enemy animation frames (enemies.png, see src/game/enemyanim.h). Walkers step their
# legs in two alternating sets of three, the way insects do: STEP says, per frame,
# which set is lifted (+1 or -1, 0 for none).
STEP = [0, 1, 0, -1]


def leg_lift(frame, i, flip):
    """How far up (0..1) leg i on side flip is in this frame of the scuttle."""
    group = 1 if (i + (flip > 0)) % 2 == 0 else -1
    return 1.0 if STEP[frame] == group else 0.0


JAW_OPEN = [0.0, 0.45, 0.05, 0.62]  # termite: how far the jaws are opened, radians


def termite(frame=0, walking=False):
    """A chubby little green termite: a big round head with beaded antennae, big shiny
    eyes, two pincer jaws under the chin, a plump striped body and six jointed legs.
    Frames 0..3: the antennae wiggle and the jaws snap open and shut; walking, the
    legs step too."""
    s = Sprite()
    wiggle = STEP[frame]
    skin = ramp((96, 206, 124), 0.2)
    belly = ramp((150, 226, 150), 0.2)
    jaws = ramp((196, 134, 60), 0.2)
    # Six jointed legs: out and up to the knee, then down to a little foot.
    for flip in (-1, 1):
        def px(x):
            return 24 + flip * (x - 24)
        for i, (hip, knee, foot) in enumerate([((17, 30), (10, 27.5), (7.5, 33)), ((16, 35), (8.5, 35), (7, 41)),
                                               ((17.5, 40), (11.5, 42), (11, 46.5))]):
            up = leg_lift(frame, i, flip) if walking else 0.0
            knee = (knee[0] - up * 1.0, knee[1] - up * 3.0)
            foot = (foot[0] + up * 2.0, foot[1] - up * 4.5)
            leg = union(segment(px(hip[0]), hip[1], px(knee[0]), knee[1], 1.9),
                        segment(px(knee[0]), knee[1], px(foot[0]), foot[1], 1.6))
            s.fill(leg, skin[1], INK, 1.0)
            # Lit along the top of the thigh, a darker knee joint, a darker foot.
            s.paint(segment(px(hip[0]), hip[1] - 0.5, px(knee[0]), knee[1] - 0.5, 0.5) <= 0, skin[3])
            s.paint(circle(px(knee[0]), knee[1], 0.9) <= 0, skin[0])
            s.paint(circle(px(foot[0]), foot[1], 0.9) <= 0, skin[0])
    # The plump body, with soft stripes.
    abdomen = ellipse(24, 36.5, 10, 8.5)
    s.fill(abdomen, cel(belly, 23, 34, 10, 8, soft=True), INK, 1.4)
    # Shaded round towards the lower right, with light bouncing up on the lower left.
    s.paint((abdomen <= -1) & ((X - 24) * 0.55 + (Y - 36.5) * 0.83 > 4.5), mix(belly[1], belly[0], 0.3))
    s.paint((abdomen <= -0.8) & (abdomen >= -2) & (X < 22) & (Y > 39), belly[3])
    # Overlapping plates: each edge a dark line with the next plate's lit rim below.
    for y in (32, 35.5, 39.5, 43):
        bow = 0.04 * (X - 24) ** 2  # the plates curve round the body
        s.paint((abdomen <= -1) & (np.abs(Y - y - bow * 0.1) < 0.45), belly[0])
        s.paint((abdomen <= -1.4) & (np.abs(Y - y - 0.9 - bow * 0.1) < 0.35) & (X < 28), belly[3])
    s.paint(ellipse(19.5, 31.8, 2.6, 1.1) <= 0, mix(belly[4], WHITE, 0.4))  # a glossy spot
    # Beaded antennae, angled up and out, drooping a little at the ends.
    for flip in (-1, 1):
        beads = [(7, 8.5), (9.5, 6), (12.5, 4.2), (15.5, 3.6), (18, 4.8)]
        for i, (bx, by) in enumerate(beads):
            # Both antennae lean the same way, more towards the tips.
            bx, by = 24 + flip * bx + wiggle * i * 0.9, by - flip * wiggle * i * 0.6
            s.fill(circle(bx, by, 1.9 - i * 0.1), skin[2] if i % 2 else skin[1], INK, 0.9)
            s.paint(circle(bx - 0.5, by - 0.6, 0.55) <= 0, skin[4])
    # The big round head.
    head = ellipse(24, 17, 12, 10.5)
    s.fill(head, cel(skin, 22, 14, 12, 10), INK, 1.6)
    # Its shell: shaded towards the lower right, a rim of bounced light on the lower
    # left, and fine pores.
    s.paint((head <= -1) & (((X - 24) / 12) * 0.55 + ((Y - 17) / 10.5) * 0.83 > 0.55), mix(skin[1], skin[0], 0.3))
    s.paint((head <= -0.8) & (head >= -2) & (X < 19) & (Y > 20), skin[3])
    s.paint((head <= -2) & (GRAIN > 0.9) & (np.abs(X - 24) > 9.5) | (head <= -2) & (GRAIN > 0.9) & (Y < 12),
            skin[1])
    s.paint(ellipse(18.5, 10.5, 3.4, 1.7) <= 0, skin[4])  # shine
    s.paint(ellipse(17.6, 10, 1.3, 0.7) <= 0, mix(skin[4], WHITE, 0.6))
    # Big shiny eyes, rosy cheeks and a small smile.
    for flip in (-1, 1):
        ex = 24 + flip * 5.3
        s.fill(ellipse(ex, 16.5, 3.3, 3.9), (34, 30, 52), INK, 0.6)
        s.paint(circle(ex - 1.1, 15, 1.4) <= 0, WHITE)
        s.paint(circle(ex + 1.2, 18.6, 0.7) <= 0, (200, 230, 255))
        s.paint(ellipse(24 + flip * 9.2, 21, 2.1, 1.1) <= 0, (236, 150, 150))
    s.line(21.8, 22.3, 24, 23.6, 1.1, (40, 70, 40))
    s.line(24, 23.6, 26.2, 22.3, 1.1, (40, 70, 40))
    # Two little pincer jaws at the corners of the mouth, hooking in to sharp tips,
    # snapping open and shut: each turns outwards on its hinge.
    open_ = JAW_OPEN[frame]
    for flip in (-1, 1):
        def px(x):
            return 24 + flip * (x - 24)
        hinge = (px(28.5), 24.5)
        turn = -open_ * flip
        c, s_ = math.cos(turn), math.sin(turn)

        def rot(p):
            dx, dy = p[0] - hinge[0], p[1] - hinge[1]
            return (hinge[0] + dx * c - dy * s_, hinge[1] + dx * s_ + dy * c)
        jaw = poly([rot(p) for p in [(px(27.5), 23.5), (px(30.5), 24.5), (px(31), 28), (px(29), 31), (px(26), 32.5),
                                     (px(27.8), 29.5), (px(28.3), 26.5)]])
        shine = [rot((px(29.6), 25.5)), rot((px(29.6), 28.5))]
        s.fill(jaw, cel(jaws, rot((px(29.5), 26))[0], 26, 3, 4), INK, 1.1)
        s.paint(segment(shine[0][0], shine[0][1], shine[1][0], shine[1][1], 0.6) <= 0, jaws[4])
    return s


EYE_PULSE = [0.75, 0.9, 1.0, 0.9]  # flutter: how brightly its eyes glow, per frame
WINGSPAN = [1.0, 0.78, 0.56, 0.78]  # flutter: the wings, seen from above, narrow as they beat up and down


def flutter(frame=0):
    """A little cave moth, seen from above, head up (the game turns it to face where
    it's heading): a fuzzy body, big feathery antennae, and broad dusty wings with
    a dark band on the forewings and an eyespot on each hindwing. Frames 0..3 beat
    the wings: spread, up, folded, down; as they rise and fall they look narrower,
    and a raised wing catches more light. An eerie night creature: ashen wings and
    glowing red eyes, pulsing with the wing beat, that cast a red glow on its
    head."""
    s = Sprite()
    span = WINGSPAN[frame]
    lift = 1 - span  # 0 spread .. ~0.45 folded
    fore = ramp(mix((168, 158, 170), (196, 186, 196), lift), 0.2)
    hind = ramp(mix((140, 108, 140), (166, 132, 164), lift), 0.2)
    fur = ramp((120, 104, 118), 0.2)
    scales = per_pixel(noise(451, 14, 2))  # the wings' dusty mottling
    hair = per_pixel(noise(452, 40, 1) * 0.7 + noise(453, 20, 1) * 0.3)  # the body's fur, fine
    for flip in (-1, 1):
        def px(x):
            return 24 + flip * (x - 24) * span
        # Hindwing: rounded, behind and below the forewing, with an eyespot.
        hw = poly([(px(22), 22), (px(13), 22.5), (px(7), 25.5), (px(4.5), 31), (px(6.5), 37), (px(11), 40),
                   (px(16), 39), (px(21.5), 32)])
        s.fill(hw, hind[2], INK, 1.3)
        s.paint(hw <= -2.6, hind[3])
        s.paint((hw <= -0.8) & (scales < 0.36), hind[1])  # dusty with scales
        s.paint((hw <= -0.8) & (scales < 0.2), hind[0])
        s.paint((hw <= -2.6) & (scales > 0.66), hind[4])
        for ax, ay in [(7, 27), (5.5, 33), (9.5, 39)]:  # veins fanning out from the root
            s.paint((hw <= -0.8) & (segment(px(21), 26, px(ax), ay, 0.4) <= 0), hind[0])
        s.paint((hw <= -0.8) & (ellipse(px(21), 27, 4 * span + 1, 5) <= 0), hind[1])  # darker at the root
        ex = px(11.5)
        s.paint(ellipse(ex, 31.5, 4.3 * span + 0.7, 4.3) <= 0, hind[4])  # a pale ring round the eyespot
        s.paint(ellipse(ex, 31.5, 3.6 * span + 0.6, 3.6) <= 0, (52, 34, 50))
        s.paint(ellipse(ex, 31.5, 2.5 * span + 0.4, 2.5) <= 0, (200, 186, 150))
        s.paint(ellipse(ex - flip * 0.5 * span, 31, 0.9 * span + 0.3, 0.9) <= 0, WHITE)
        # Forewing: long and pointed, swept forward to the tip.
        fw = poly([(px(21.5), 14.5), (px(13), 9), (px(6), 6.5), (px(2.8), 7), (px(1.6), 10), (px(3), 15.5),
                   (px(8), 21.5), (px(14), 24.5), (px(21), 25)])
        s.fill(fw, fore[2], INK, 1.3)
        s.paint(fw <= -2.6, fore[3])
        s.paint((fw <= -0.8) & (scales < 0.36), fore[1])  # dusty with scales
        s.paint((fw <= -0.8) & (scales < 0.2), fore[0])
        s.paint((fw <= -2.6) & (scales > 0.66), fore[4])
        for ax, ay in [(3, 9), (2.5, 13.5), (6, 19), (11, 23)]:  # veins fanning out from the root
            s.paint((fw <= -0.8) & (segment(px(20.5), 17, px(ax), ay, 0.4) <= 0), fore[0])
        s.paint((fw <= -0.8) & (ellipse(px(21), 18, 4 * span + 1, 5) <= 0), fore[1])  # darker at the root
        # A dark wavy band across it, and a pale spot near the tip.
        band = poly([(px(17), 10.5), (px(14.5), 10), (px(9.5), 21.5), (px(12.5), 23)])
        s.paint((fw <= -0.8) & (band <= 0), fore[0])
        s.paint((fw <= -0.8) & (ellipse(px(6), 11, 1.8 * span + 0.4, 1.6) <= 0), fore[4])
        s.paint((fw <= -0.8) & (segment(px(20), 16.5, px(4), 10, 0.5) <= 0), fore[1])  # a vein
    # Feathery antennae: two broad, combed feathers sweeping out from the head.
    for flip in (-1, 1):
        cx, cy, angle = 24 + flip * 7, 4.2, -flip * 0.42
        feather = tilted_ellipse(cx, cy, 6.6, 2.3, angle)
        s.fill(feather, fur[3], INK, 0.8)
        c, sn = math.cos(angle), math.sin(angle)
        for i in range(-5, 6):  # the comb: little barbs across the feather
            u = i * 1.05
            x, y = cx + c * u, cy + sn * u
            s.paint((feather <= 0) & (segment(x - sn * 2.4, y + c * 2.4, x + sn * 2.4, y - c * 2.4, 0.45) <= 0), fur[1])
        s.paint(segment(cx - c * 6.6, cy - sn * 6.6, cx + c * 6.6, cy + sn * 6.6, 0.7) <= 0, fur[0])  # the stem
    # The fuzzy body: a round, furry thorax and a striped abdomen tapering to a tip.
    abdomen = egg(24, 31, 4.2, 9.5, -0.3)
    s.fill(abdomen, cel(fur, 23, 29, 5, 10, soft=True), INK, 1.2)
    for y in (27, 31, 35):
        s.paint((abdomen <= -0.6) & (box(24, y, 5, 0.5) <= 0), fur[1])
    s.paint((abdomen <= -0.8) & (hair > 0.66), fur[3])  # tufts of fur
    s.paint((abdomen <= -0.8) & (hair < 0.32), fur[1])
    thorax = union(circle(24, 18.5, 5.6), *[circle(24 + 5.2 * math.cos(a), 18.5 + 5.2 * math.sin(a), 1.3)
                                           for a in np.linspace(0, 2 * math.pi, 14, endpoint=False)])
    s.fill(thorax, cel(fur, 22.5, 16.5, 6, 6, soft=True), INK, 1.2)
    s.paint((thorax <= -0.8) & (hair > 0.66), fur[3])
    s.paint((thorax <= -0.8) & (hair < 0.32), fur[1])
    s.paint(circle(22.3, 16.8, 1.6) <= 0, fur[4])
    # A round, fuzzy head with big, glowing red eyes: no pupils, a hot core, and a
    # red glow on the head and antennae around them.
    s.fill(circle(24, 10.8, 5.2), cel(fur, 23, 9.5, 5, 5, soft=True), INK, 1.2)
    pulse = EYE_PULSE[frame]
    for x in (21.2, 26.8):
        s.glow(x, 9.6, 9.5, (255, 40, 30), 0.75 * pulse)
    for x in (21.2, 26.8):
        s.fill(ellipse(x, 10, 2.5, 2.8), (200, 20, 24), INK, 1.0)
        s.paint(ellipse(x, 9.8, 1.7, 1.9) <= 0, (255, 70, 40))
        s.paint(ellipse(x, 9.6, 0.9, 1.0) <= 0, mix((255, 170, 110), (255, 236, 190), pulse - 0.6))
    return s


# Glimmerbug: its glowing spots (x, y, colour), and which one twinkles, per frame.
WEEVIL_SPOTS = [(20, 29, (236, 226, 255)), (28, 32, (236, 226, 255)), (20.5, 38, (150, 255, 214)),
                (27.5, 41, (255, 222, 150))]
GLINT_SPOTS = [(20, 29), (28, 32), (27.5, 41), (20.5, 38)]


def glimmerbug(frame=0, walking=False):
    """A purple weevil, seen from above, head up: a long snout with elbowed, clubbed
    antennae, a small head with big eyes, a rounded neck shield and a long,
    straight-sided back with grooves along it and glowing spots. Its spots twinkle in
    turn (frames 0..3) and its antennae twitch; walking, it also steps its legs."""
    s = Sprite()
    shell = ramp((100, 68, 222), 0.22)
    dark_shell = ramp((76, 52, 170), 0.2)
    leg = ramp((178, 156, 238), 0.18)  # light, so they show up on the dark cave
    # Six long, thin legs: the front pair from the neck shield reaching forwards,
    # the others from the back reaching out and back.
    for flip in (-1, 1):
        for i, (hip, knee, foot) in enumerate([((17, 20), (10, 16), (8.5, 10.5)), ((15.5, 27), (8, 28), (5.5, 33)),
                                               ((16.5, 33), (10, 38), (9, 44.5))]):
            up = leg_lift(frame, i, flip) if walking else 0.0
            knee = (knee[0] - up * 1.0, knee[1] - up * 2.0)
            foot = (foot[0] + up * 1.5, foot[1] - up * 3.0)
            hx, kx, fx = 24 - flip * (24 - hip[0]), 24 - flip * (24 - knee[0]), 24 - flip * (24 - foot[0])
            limb = union(segment(hx, hip[1], kx, knee[1], 2.0), segment(kx, knee[1], fx, foot[1], 1.7))
            s.fill(limb, leg[2], INK, 1.0)
            s.paint(segment(hx, hip[1] - 0.4, kx, knee[1] - 0.4, 0.6) <= 0, leg[4])
            s.paint(circle(kx, knee[1], 0.9) <= 0, leg[1])  # the knee joint
            s.fill(ellipse(fx - flip * 0.5, foot[1] + 0.3, 1.6, 1.1), leg[1], INK, 0.8)
    # Elbowed antennae from the middle of the snout: out to the side, then forwards,
    # ending in a club; they twitch now and then.
    for flip in (-1, 1):
        twitch = STEP[frame] * 0.8
        root, elbow, tip = (24 + flip * 1.6, 5.5), (24 + flip * 7.5, 7 + twitch), (24 + flip * 11, 2.8 + twitch)
        stalk = union(segment(*root, *elbow, 1.15), segment(*elbow, *tip, 1.15))
        s.fill(stalk, leg[3], INK, 0.8)
        s.fill(ellipse(tip[0], tip[1], 1.7, 2.1), leg[3], INK, 0.8)
    # The long back: egg-shaped, a seam down the middle and grooves along it.
    back = union(box(24, 30, 8, 8, 4), egg(24, 35, 8, 11, -0.35))  # long, straight-sided, rounded behind
    s.fill(back, cel(shell, 22, 31, 9, 14, soft=True), INK, 1.5)
    s.paint((back <= -0.5) & (box(24, 33, 0.55, 13) <= 0), shell[0])
    for dx in (-5.5, -3, 3, 5.5):  # the grooves along it, closing in behind
        groove = union(segment(24 + dx, 23.5, 24 + dx, 36, 0.35), segment(24 + dx, 36, 24 + dx * 0.45, 45, 0.35))
        s.paint((back <= -1.2) & (groove <= 0), shell[1])
        # Rows of tiny pits in the grooves, each lit on its lower edge.
        for y in np.arange(25, 44, 2.6):
            x = 24 + dx if y <= 36 else 24 + dx * (1 - 0.55 * (y - 36) / 9)
            s.paint((back <= -1.5) & (circle(x, y, 0.62) <= 0), dark(shell[0], 0.8))
            s.paint((back <= -1.5) & (circle(x + 0.3, y + 0.8, 0.4) <= 0), shell[3])
    # Shaded towards the lower right, light bouncing up on the lower left, and a
    # glossy streak with a bright core.
    s.paint((back <= -1) & ((X - 24) * 0.55 + (Y - 33) * 0.83 > 6.5), dark_shell[1])
    s.paint((back <= -0.7) & (back >= -1.9) & (X < 21) & (Y > 37), shell[3])
    s.paint(ellipse(20, 27, 1.8, 5.5) <= 0, shell[4])  # shine
    s.paint(ellipse(19.7, 25.6, 0.7, 2.4) <= 0, mix(shell[4], WHITE, 0.55))
    for (x, y, c) in WEEVIL_SPOTS:
        s.paint(circle(x, y, 2.1) <= 0, c)
        s.paint(circle(x - 0.5, y - 0.5, 0.8) <= 0, WHITE)
    # The neck shield, rounded, a little narrower than the back.
    shield = ellipse(24, 19, 6.2, 4.4)
    s.fill(shield, cel(dark_shell, 23, 18, 6.2, 4.4, soft=True), INK, 1.4)
    for x, y in [(21, 18.5), (24, 17.5), (27, 18.6), (22.5, 21), (25.8, 21.2), (19.8, 20.6), (28.4, 20.4)]:
        s.paint((shield <= -1) & (circle(x, y, 0.45) <= 0), dark_shell[0])  # pitted
    s.paint(ellipse(21.5, 17.2, 1.8, 0.7) <= 0, dark_shell[4])
    # The long snout, rounded at the tip, and the small head with big eyes.
    s.fill(box(24, 7.2, 2.1, 6.2, 2.0), cel(shell, 23.5, 6, 2.2, 6), INK, 1.1)
    s.paint(box(23.2, 6.5, 0.55, 4.5) <= 0, shell[4])
    s.fill(ellipse(24, 13.2, 5.4, 3.9), cel(shell, 23, 12.5, 5.4, 3.9), INK, 1.2)
    eyes(s, 13, (21, 27), 2.2, (0, -0.3))
    gx, gy = GLINT_SPOTS[frame]
    s.sparkle(gx - 1.5, gy - 3.5, 3.4)
    return s


CHOMP = [1.0, 0.55, 0.12, 0.55]  # nibbler: how far its mouth is open


def nibbler(frame=0):
    """A round, orange gem-muncher, a little mean: heavy lids slanting down to dark,
    frowning brows over its eyes, and a wide grin full of pointed teeth with two
    longer fangs. Shaded round, with a darker underside, light bouncing up along
    its lower edge, and a slightly bumpy skin. Frames 0..3 chomp: open, closing,
    shut, opening."""
    s = Sprite()
    o = CHOMP[frame]
    tones = ramp((246, 136, 72), 0.15, 0.02)  # little hue shift: no red in the shadows
    ball = ellipse(24, 25, 20, 19)
    body = cel(tones, 24, 25, 20, 19, soft=True)
    # Darker underneath, and towards the right.
    under = np.clip((Y - 26) / 18, 0, 1) * 0.35 + np.clip((X - 30) / 16, 0, 1) * 0.15
    body = body * (1 - under[..., None]) + np.array(tones[0], float) * under[..., None]
    # A slightly bumpy skin.
    bumps = noise(71, 10, 1)
    body = np.where((bumps > 0.64)[..., None], body * 0.9 + np.array(tones[0], float) * 0.1, body)
    body = np.where((bumps < 0.3)[..., None], body * 0.92 + np.array(tones[4], float) * 0.08, body)
    s.fill(ball, body, dark(tones[0]), 1.6)
    s.paint((ball <= 0) & (ball >= -1.0) & (X > 22) & (Y > 36), mix(tones[2], tones[3], 0.5))  # light bouncing up
    s.paint(ellipse(15, 12.5, 4.5, 2.6) <= 0, tones[4])  # shine
    s.paint(ellipse(13.5, 11.8, 1.6, 0.9) <= 0, mix(tones[4], WHITE, 0.5))
    # The grin: a half-moon opening, darkest deep inside, with a pink tongue.
    depth = 10.5 * o + 2.2 * (1 - o)  # how far down the lower lip is; shut, the teeth still show
    mouth = cut(ellipse(24, 27, 13, depth), box(24, 21.5, 15, 5.5))
    s.fill(mouth, (74, 40, 64), dark(tones[0]), 1.0)
    throat = np.clip(1 - np.sqrt(((X - 24) / 9) ** 2 + ((Y - 30) / max(depth, 1)) ** 2), 0, 1)[..., None]
    s.paint(mouth <= 0, np.array((86, 46, 70), float) * (1 - throat) + np.array((40, 18, 38), float) * throat)
    low = 27 + depth  # the lower lip
    if o > 0.3:
        s.paint((mouth <= 0) & (ellipse(24, low - 0.5, 7 * o, 3.6 * o) <= 0), (236, 132, 156))
        s.paint((mouth <= 0) & (segment(24, low - 2.7 * o, 24, low, 0.6) <= 0), (200, 96, 124))
    # The lip under the mouth catches the light; the one over it casts a shadow.
    s.paint((ball <= 0) & (mouth > 1.0) & (mouth <= 1.9) & (Y > 28), tones[3])
    bite = min(1, o + 0.3)
    for x in range(13, 36, 4):  # top teeth; the outer two are fangs
        fang = x in (13, 33)
        tip = 27 + (5.2 if fang else 3.6) * bite
        s.paint(poly([(x - 0.2, 27), (x + 3.4, 27), (x + 1.6, tip)]) <= 0, WHITE)
        s.paint(poly([(x + 1.6, 27), (x + 3.4, 27), (x + 1.6, tip)]) <= 0, (222, 214, 220))  # shaded side
    for x in (17.5, 22.5, 27.5):  # a few bottom teeth, pointing up
        tooth = poly([(x, low - 1.3), (x + 3, low - 1.3), (x + 1.5, low - 1.3 - 3.4 * bite)])
        s.paint((mouth <= 0) & (tooth <= 0), WHITE)
    # Cheeks: only a faint flush now.
    for x in (10.5, 37.5):
        s.paint(ellipse(x, 24.5, 3.0, 1.7) <= 0, mix(tones[3], (255, 170, 150), 0.35))
    # Eyes, looking a little down, under heavy lids and frowning brows.
    eyes(s, 15, (17, 31), 5.0, (0.1, 0.2), (90, 190, 110))
    for x in (17, 31):
        s.paint(circle(x + 1.4, 17.6, 0.8) <= 0, WHITE)
    for x, side in ((17, -1), (31, 1)):
        outer, inner = (x + 5.5 * side, 10.6), (x - 5.5 * side, 14.8)  # the lid's edge, lower inside
        socket = ellipse(x, 15, 6.2, 5.75 + 1.2) <= 0
        above = (X - outer[0]) * (inner[1] - outer[1]) - (Y - outer[1]) * (inner[0] - outer[0])
        lid = socket & ((above * side) < 0)
        s.paint(lid, body)
        s.paint(socket & (segment(*outer, *inner, 0.75) <= 0), INK)
        s.paint(segment(outer[0] + 0.6 * side, outer[1] - 2.2, inner[0] - 0.4 * side, inner[1] - 1.8, 1.0) <= 0,
                dark(tones[0], 0.7))  # the brow
    return s


# --- Effects -------------------------------------------------------------------

# --- Players -------------------------------------------------------------------

def face(s, cx, cy, r, eyes_shut=False, yawn=False, expression=None, shape=(1.0, 0.95, 0.0)):
    """A head with a determined, self-assured look: eyebrows drawn down towards the
    middle, eyes looking ahead, and a lopsided, confident smirk. Or, for the idle
    poses, eyes shut (a blink) and a big yawn. expression "shock": wide eyes, raised
    brows and an O of a mouth; "cheer": happy shut eyes and a big open grin."""
    # The head: round for Tilda; a little longer and narrower to the chin for
    # Franka, who is taller (shape: width, height, taper).
    wide, tall, taper = shape
    s.fill(egg(cx, cy + (tall - 0.95) * r * 0.5, r * wide, r * tall, taper), cel(SKIN, cx, cy, r * 1.05, r, soft=True),
           INK, 1.2)
    ey = cy + r * 0.12
    brow = dark(BLONDE[0], 0.7)
    if expression:
        my = cy + r * 0.52
        for flip in (-1, 1):
            ex = cx + flip * r * 0.4
            s.paint(ellipse(cx + flip * r * 0.62, cy + r * 0.48, r * 0.17, r * 0.1) <= 0, (246, 150, 140))
            if expression == "shock":
                s.fill(ellipse(ex, ey, r * 0.24, r * 0.3), WHITE, INK, 0.9)
                s.paint(circle(ex, ey + r * 0.04, r * 0.09) <= 0, INK)
                s.line(ex - r * 0.2, ey - r * 0.56, ex + r * 0.2, ey - r * 0.62, 1.4, brow)
            else:
                s.line(ex - r * 0.18, ey + r * 0.06, ex, ey - r * 0.1, 1.3, INK)  # happy, shut: ^ ^
                s.line(ex, ey - r * 0.1, ex + r * 0.18, ey + r * 0.06, 1.3, INK)
                s.line(ex - r * 0.2, ey - r * 0.42, ex + r * 0.2, ey - r * 0.46, 1.4, brow)
        if expression == "shock":
            s.fill(ellipse(cx, my, r * 0.14, r * 0.19), (110, 36, 50), INK, 0.8)
        else:
            grin = cut(ellipse(cx, my - r * 0.06, r * 0.34, r * 0.3), box(cx, my - r * 0.3, r * 0.5, r * 0.24))
            s.fill(grin, (130, 40, 52), INK, 0.8)
            s.paint((grin <= 0) & (ellipse(cx, my + r * 0.2, r * 0.18, r * 0.09) <= 0), (236, 120, 130))
        return
    for flip in (-1, 1):
        ex = cx + flip * r * 0.4
        if eyes_shut:
            s.line(ex - r * 0.17, ey + r * 0.02, ex, ey + r * 0.1, 1.2, INK)
            s.line(ex, ey + r * 0.1, ex + r * 0.17, ey + r * 0.02, 1.2, INK)
        else:
            s.paint(ellipse(ex, ey, r * 0.17, r * 0.24) <= 0, INK)
            s.paint(circle(ex - r * 0.05, ey - r * 0.1, r * 0.07) <= 0, WHITE)
        # Brows: lower at the inner end (raised and relaxed in a yawn).
        if yawn:
            s.line(ex - r * 0.22, ey - r * 0.42, ex + r * 0.22, ey - r * 0.42, 1.5, dark(BLONDE[0], 0.7))
        else:
            s.line(ex - flip * r * 0.25, ey - r * 0.3, ex + flip * r * 0.22, ey - r * 0.44, 1.5,
                   dark(BLONDE[0], 0.7))
        s.paint(ellipse(cx + flip * r * 0.62, cy + r * 0.48, r * 0.17, r * 0.1) <= 0, (246, 150, 140))
    my = cy + r * 0.5
    if yawn:
        s.fill(ellipse(cx, my + r * 0.05, r * 0.2, r * 0.27), (130, 40, 52), INK, 0.8)
        s.paint(ellipse(cx, my + r * 0.2, r * 0.12, r * 0.08) <= 0, (226, 110, 120))  # tongue
        return
    # Smirk: a small smile pulled up on one side.
    smile = cut(ellipse(cx + r * 0.08, my, r * 0.3, r * 0.2), box(cx, my - r * 0.18, r * 0.6, r * 0.2))
    smile = cut(smile, box(cx - r * 0.38, my + r * 0.05, r * 0.14, r * 0.3))
    s.paint(smile <= 0, (130, 40, 52))
    s.line(cx + r * 0.3, my + r * 0.02, cx + r * 0.4, my - r * 0.12, 1.0, (130, 40, 52))


def sneaker(s, x, y, tones, flip):
    s.fill(ellipse(x + flip * 1.2, y, 4.6, 2.6), tones[2], INK, 1.1)
    s.paint(ellipse(x + flip * 0.2, y - 0.9, 2.2, 0.9) <= 0, tones[4])
    s.paint(box(x + flip * 1.2, y + 2.1, 4.4, 0.6) <= 0, WHITE)  # sole


# --- Posed buddies -------------------------------------------------------------
#
# Franka and Tilda are drawn from one description each, in three views (front:
# walking down; back: walking up; side: walking right, mirrored in the game for left)
# and the poses in POSES: standing, a four-frame walk cycle (two frames make one step,
# and a step takes one cell, so the cycle covers two cells), pushing, reaching and
# crouching.

KIDS = {
    # Franka: taller; high ponytail, red blouse, blue overalls, red sneakers.
    "franka": dict(head=(24, 15, 10), face=(0.9, 1.02, -0.14), lift=-1.0, cap=(24, 14, 11.5, 10.5), shoulder=26.5, torso=(29.5, 8.5, 5.5), hip=35.5,
                   foot=44.5, leg=3.4, shirt=FRANKA, shoes=FRANKA, clothes="overalls", hair="ponytail"),
    # Tilda: shorter; two side ponytails, purple shirt, green skirt, purple sneakers.
    "tilda": dict(head=(24, 20.5, 9.5), face=(1.0, 0.95, 0.0), lift=-4.0, cap=(24, 19, 11, 10.5), shoulder=30.5, torso=(33, 7.2, 4.8), hip=39,
                  foot=45, leg=2.2, shirt=TILDA, shoes=TILDA, clothes="skirt", hair="bunches"),
}

# Per frame: body bob (pixels, + is down), which foot is lifted (+1 right/near, -1
# left/far, 0 none), the stride (+1: right/near leg forward, the other arm too), and
# optionally: lean (side view: the upper body this far forward), arms ("push",
# "reach", "low"), and feet (side view: where the far and near foot are, overriding
# the stride). The columns of the player sheet, in order.
POSES = [
    dict(bob=0.0, lift=0, stride=0),    # 0: standing
    dict(bob=0.6, lift=0, stride=1),    # 1: walk, contact
    dict(bob=-1.0, lift=-1, stride=0),  # 2: walk, passing, the other foot up
    dict(bob=0.6, lift=0, stride=-1),   # 3: walk, contact, the other way
    dict(bob=-1.0, lift=1, stride=0),   # 4: walk, passing
    # 5, 6: pushing (side view only): leaning into it, arms out, the back leg bracing.
    dict(bob=1.2, lift=0, stride=0, lean=3.5, arms="push", feet=(-4.5, 2.5)),
    dict(bob=0.4, lift=1, stride=0, lean=3.5, arms="push", feet=(-2, 4.5)),
    # 7: reaching out without stepping: forward (side), down (front), up (back).
    dict(bob=2.0, lift=0, stride=0, lean=1.5, arms="reach", feet=(-2.5, 2.5)),
    # 8: crouching down, e.g. to put down dynamite.
    dict(bob=4.0, lift=0, stride=0, arms="low", feet=(-3, 3)),
    # 9: straining against a boulder that won't budge (side view only): leaning in
    # hard, legs braced wide, a bead of sweat flying off.
    dict(bob=2.0, lift=0, stride=0, lean=5.5, arms="push", feet=(-8, 0), sweat=True),
    # 10..13: idle (front view only), different for each buddy; see IDLE.
    None, None, None, None,
    # 14: struck (front view only): jumping in shock, arms flung up.
    dict(bob=-2.0, lift=0, stride=0, arms="fling", expression="shock", sway=-4),
    # 15: back again (front view only): ta-da, both arms up, a big grin.
    dict(bob=-1.0, lift=0, stride=0, arms="cheer", expression="cheer", sway=-2),
]
FRONT_ONLY = {14, 15}  # in the back and side rows, these columns just show standing
WALK = POSES[:5]
SIDE_ONLY = {5, 6, 9}  # in the front and back rows, these columns just show standing
IDLE_COLUMN = 10
# The idle poses, played in an order set in src/game/playeranim.cpp.
IDLE = {
    # Franka, impatient: fists on hips, tapping her foot, a blink, a flick of the
    # ponytail.
    "franka": [
        dict(bob=0.0, lift=0, stride=0, arms="hips"),
        dict(bob=0.0, lift=1, stride=0, arms="hips"),
        dict(bob=-0.5, lift=0, stride=0, arms="toss", sway=-5),
        dict(bob=0.0, lift=0, stride=0, arms="hips", shut=True),
    ],
    # Tilda, restless: bouncing on her toes, a big stretch and yawn, a sleepy blink.
    "tilda": [
        dict(bob=-2.2, lift=0, stride=0, arms="out"),
        dict(bob=1.2, lift=0, stride=0),
        dict(bob=-1.0, lift=0, stride=0, arms="stretch", shut=True, yawn=True),
        dict(bob=0.0, lift=0, stride=0, shut=True),
    ],
}
SKIRT = ramp((64, 168, 84), 0.2)


def smooth_path(points, steps=6):
    """A smooth curve through points (x, y, r), Catmull-Rom, r eased along with it."""
    pts = [points[0]] + list(points) + [points[-1]]
    out = []
    for i in range(1, len(pts) - 2):
        p0, p1, p2, p3 = (np.array(p, float) for p in pts[i - 1:i + 3])
        for k in range(steps):
            t = k / steps
            out.append(0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t +
                              (3 * p1 - p0 - 3 * p2 + p3) * t ** 3))
    out.append(np.array(points[-1], float))
    return out


def smooth_poly(points, steps=6):
    """A polygon with its corners rounded off: a closed smooth curve through its points."""
    n = len(points)
    out = []
    for i in range(n):
        p0, p1, p2, p3 = (np.array(points[(i + k) % n], float) for k in (-1, 0, 1, 2))
        for k in range(steps):
            t = k / steps
            out.append(tuple(0.5 * (2 * p1 + (p2 - p0) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t +
                                    (3 * p1 - p0 - 3 * p2 + p3) * t ** 3)))
    return poly(out)


def hair(s, outline, strands, tones, light=(0, 0), size=(7, 10), edge=None):
    """A lock of hair (a ponytail, a bunch, a fringe): the outline's corners rounded,
    shaded round about light, with strands along the curves in strands (lists of
    (x, y)): each strand darker, with a lit one beside it. Outlined all round, or
    with edge (a mask) only there."""
    shape = smooth_poly(outline)
    if edge is None:
        s.fill(shape, cel(tones, light[0], light[1], *size, soft=True), dark(tones[0]), 1.2)
    else:
        s.paint((shape > 0) & (shape <= 1.0) & edge, mix(dark(tones[0]), SKIN[1], 0.45))
        s.paint(shape <= 0, cel(tones, light[0], light[1], *size, soft=True))
    for k, line in enumerate(strands):
        path = smooth_path([(x, y, 0) for x, y in line])
        for a, b in zip(path, path[1:]):
            s.paint((shape <= -0.7) & (segment(a[0], a[1], b[0], b[1], 0.55) <= 0), tones[1])
            s.paint((shape <= -0.7) & (segment(a[0] - 0.8, a[1] - 0.5, b[0] - 0.8, b[1] - 0.5, 0.5) <= 0),
                    tones[4] if k == 0 else tones[3])
    return shape


def bunch(s, tx, ty, d, sway, tie):
    """One of Tilda's side ponytails, tied at (tx, ty), sticking out towards d (+1 right)."""
    outline = [(tx, ty), (tx + d * 8, ty - 1 + sway * 0.5), (tx + d * 10, ty + 5 + sway),
               (tx + d * 8, ty + 13 + sway * 1.5), (tx + d * 5, ty + 8 + sway), (tx + d * 1, ty + 5)]
    strands = [[(tx + d * 3, ty + 1), (tx + d * 7, ty + 2 + sway * 0.6), (tx + d * 8.2, ty + 8 + sway * 1.2)],
               [(tx + d * 2.5, ty + 3), (tx + d * 5.5, ty + 4 + sway * 0.7), (tx + d * 6.6, ty + 8 + sway)]]
    hair(s, outline, strands, BLONDE, (tx + d * 5, ty + 3), (6, 8))
    s.fill(circle(tx + d * 1.5, ty + 1.5, 2.1), tie, INK, 0.8)


def kid_hair_back(s, k, view, b, sway, lean=0.0):
    """Hair that sits behind the head: Franka's ponytail, Tilda's bunches."""
    hair = BLONDE
    cx, cy, r = k["head"]
    cx += lean
    cy += b
    tie = ramp(k["shirt"], 0.2)[3]
    if k["hair"] == "ponytail":
        if view == "front":
            outline = [(31, 5 + b), (40, 3 + b + sway), (46, 9 + b + sway), (46, 19 + b + sway * 1.5),
                       (42, 25 + b + sway * 2), (41, 17 + b + sway), (37, 11 + b)]
            strands = [[(38, 5 + b + sway * 0.6), (43, 9 + b + sway), (44, 18 + b + sway * 1.5)],
                       [(37, 8 + b + sway * 0.5), (40.5, 12 + b + sway), (42.2, 20 + b + sway * 1.8)]]
            globals()["hair"](s, outline, strands, hair, (42, 12 + b), (7, 11))
        elif view == "side":
            # Tied high at the back of the head, swinging out behind.
            outline = [(cx - 4, cy - 9), (cx - 12, cy - 9 + sway), (cx - 17, cy - 3 + sway * 1.5),
                       (cx - 16, cy + 7 + sway * 2), (cx - 12, cy + 2 + sway), (cx - 8, cy - 4)]
            strands = [[(cx - 7, cy - 8), (cx - 13, cy - 6 + sway), (cx - 15, cy + 2 + sway * 1.8)],
                       [(cx - 8, cy - 6), (cx - 12, cy - 3 + sway), (cx - 13.5, cy + 1 + sway * 1.5)]]
            globals()["hair"](s, outline, strands, hair, (cx - 13, cy - 3), (7, 10))
    elif view == "side":
        bunch(s, cx - 1, cy - 10, -1, sway, mix(tie, INK, 0.25))  # the far one, peeking out behind
    else:
        for flip in (-1, 1):
            bunch(s, cx + flip * (r + 1), cy - 7, flip, sway, tie)


def kid_legs(s, k, view, pose, b):
    """Legs and sneakers. Feet stay on the ground; the hips bob with the body."""
    shoes = ramp(k["shoes"], 0.2)
    leg_tone = DENIM if k["clothes"] == "overalls" else SKIN
    hip = k["hip"] + b
    if view == "side":
        hx = 24 + pose.get("lean", 0) * 0.5  # the hips, under the waist
        # Far leg first (darker), then the near one.
        for side in (-1, 1):
            lifted = pose["lift"] == side
            if "feet" in pose:
                fx = 24 + pose["feet"][0 if side < 0 else 1]
            else:
                fx = 24 + pose["stride"] * side * 6
            fx += 2.5 if lifted else 0
            fy = k["foot"] - (2.6 if lifted else 0)
            tone = leg_tone[1] if side < 0 else leg_tone[2]
            s.fill(segment(hx + side * 1.2, hip - 1, fx, fy - 1.5, k["leg"] * 2 + 0.8), tone, INK, 1.1)
            st = [mix(t, INK, 0.25) for t in shoes] if side < 0 else shoes
            s.fill(ellipse(fx + 1.8, fy, 4.8, 2.5), st[2], INK, 1.1)
            s.paint(ellipse(fx + 1.2, fy - 0.6, 2.4, 0.8) <= 0, st[4])
            s.paint(box(fx + 1.8, fy + 2, 4.6, 0.6) <= 0, WHITE)
        return
    spread = 5 if k["clothes"] == "overalls" else 4.5
    for flip in (-1, 1):
        x = 24 + flip * spread
        lifted = pose["lift"] == flip
        fy = k["foot"] - (2.2 if lifted else 0) + pose["stride"] * flip * 0.6  # the leg coming forward sits lower
        top = hip if k["clothes"] == "overalls" else k["hip"] + 1.5 + b
        half = max(1.0, (fy - 2 - top) / 2 + 0.5)
        s.fill(box(x, (top + fy - 2) / 2, k["leg"], half, 1.0), leg_tone[2], INK, 1.1)
        if view == "back":
            s.fill(ellipse(x, fy, 4.2, 2.6), shoes[2], INK, 1.1)
            s.paint(box(x, fy + 1.8, 3.8, 0.8) <= 0, WHITE)  # heel
        else:
            sneaker(s, x, fy, shoes, flip)


def kid_body(s, k, view, pose, b):
    """Arms and clothes."""
    shirt = ramp(k["shirt"], 0.2)
    ty, tw, th = k["torso"]
    ty += b
    sy = k["shoulder"] + b
    swing = -pose["stride"]  # arms swing against the legs
    arms = pose.get("arms")
    if view == "side":
        lean = pose.get("lean", 0)
        bx = 24 + lean  # the shoulders
        wx = 24 + lean * 0.5  # the waist
        # Where the hands go: swinging, pushed out flat at the boulder, or one arm
        # reaching forward.
        if arms == "push":
            far, near = (bx + 14, sy + 1.5), (bx + 15, sy + 3.5)
        elif arms == "reach":
            far, near = (bx - 2, sy + 7.5), (bx + 15.5, sy + 1.5)
        elif arms == "low":
            far, near = (bx + 3, sy + 8.5), (bx + 5, sy + 9)
        else:
            far, near = (bx - swing * 4.5, sy + 7.5), (bx + swing * 5, sy + 7.5)
        far_skin = mix(SKIN[2], INK, 0.2)
        s.fill(segment(bx, sy + 0.5, *far, 3.6), far_skin, INK, 1.0)
        s.fill(circle(far[0], far[1] + 0.8, 2.3), far_skin, INK, 1.0)
        body = poly([(bx - 4.5, sy - 1.5), (bx + 4.5, sy - 1.5), (wx + 5, ty + th), (wx - 5, ty + th)]) - 1.5
        s.fill(body, cel(shirt, bx, ty - 1, 8, 7, soft=True), INK, 1.2)
        if k["clothes"] == "overalls":
            s.fill(box(wx + 0.5, ty + 4.1, tw * 0.9, 2.7, 1.5), DENIM[2], INK, 1.0)
            s.paint(poly([(wx + 3, ty + 1.5), (bx + 4.5, ty - 2), (bx + 6, ty - 2), (wx + 5.5, ty + 2)]) - 0.6 <= 0,
                    DENIM[2])  # the bib, seen from the side
            s.paint(segment(bx + 3.5, sy - 1.5, bx + 5, ty - 1.5, 1.6) <= 0, DENIM[2])
            s.paint(circle(bx + 4.8, ty - 1.5, 0.9) <= 0, GOLD[3])
        else:
            s.fill(poly([(wx - 5.5, ty + 3), (wx + 6.5, ty + 3), (wx + 9.5, ty + 9), (wx - 8.5, ty + 9)]),
                   cel(SKIRT, wx, ty + 5, 9, 5, soft=True), INK, 1.2)
        s.fill(segment(bx, sy + 0.5, *near, 4.2), SKIN[2], INK, 1.0)
        s.fill(circle(near[0], near[1] + 0.8, 2.7), SKIN[2], INK, 1.0)
        sleeve = (bx + (near[0] - bx) * 0.3, sy + 0.5 + (near[1] - sy) * 0.3)
        s.fill(segment(bx, sy + 0.5, *sleeve, 5.2), shirt[2], INK, 1.0)
        return

    for flip in (-1, 1):
        dy = swing * flip * 1.2  # the arm swinging forward reads a little lower
        if arms in ("reach", "low") or (arms == "up" and flip < 0):
            # Reaching down in front (or crouching): both hands low and close together.
            hx, hy = (24 + flip * 4, sy + 12.5) if arms == "reach" else (24 + flip * 8.5, sy + 9)
            s.fill(segment(24 + flip * 7.5, sy + 0.5, hx, hy, 3.8), SKIN[2], INK, 1.1)
            s.fill(circle(hx, hy + 0.8, 2.5), SKIN[2], INK, 1.0)
            s.fill(circle(24 + flip * 7.8, sy + 0.5, 3.0), shirt[2], INK, 1.0)
        elif arms in ("up", "stretch", "fling", "cheer") or (arms == "toss" and flip > 0):
            continue  # drawn after the head, see kid()
        elif arms in ("hips", "toss"):
            # Fists on hips: elbows out, hands back in at the waist.
            ex, ey = 24 + flip * 13, sy + 4.5
            hx, hy = 24 + flip * 8.5, k["hip"] + b - 2
            s.fill(union(segment(24 + flip * 8, sy + 0.5, ex, ey, 3.8), segment(ex, ey, hx, hy, 3.6)), SKIN[2], INK,
                   1.1)
            s.fill(circle(hx, hy, 2.6), SKIN[2], INK, 1.0)
            s.fill(segment(24 + flip * 8, sy, 24 + flip * 11, sy + 2.5, 5.0), shirt[2], INK, 1.0)
        elif arms == "out":
            # Bouncing: arms out to the sides for balance.
            hx, hy = 24 + flip * 15, sy + 2
            s.fill(segment(24 + flip * 7, sy + 0.5, hx, hy, 3.6), SKIN[2], INK, 1.1)
            s.fill(circle(hx, hy, 2.4), SKIN[2], INK, 1.0)
            s.fill(circle(24 + flip * 7.5, sy, 2.8), shirt[2], INK, 1.0)
        elif k["clothes"] == "overalls":
            s.fill(segment(24 + flip * 10.5, sy + 3.5, 24 + flip * 12.5, sy + 6.5 + dy, 4.0), SKIN[2], INK, 1.1)
            s.fill(circle(24 + flip * 12.8, sy + 7.5 + dy, 2.7), SKIN[2], INK, 1.1)
            s.fill(segment(24 + flip * 8, sy, 24 + flip * 10.8, sy + 4, 5.0), shirt[2], INK, 1.0)
            s.paint(segment(24 + flip * 8, sy - 0.7, 24 + flip * 10, sy + 2.5, 1.4) <= 0, shirt[3])
        else:
            s.fill(segment(24 + flip * 7, sy + 0.5, 24 + flip * 10.5, sy + 5 + dy, 3.8), SKIN[2], INK, 1.1)
            s.fill(circle(24 + flip * 10.8, sy + 6.5 + dy, 2.4), SKIN[2], INK, 1.0)
            s.fill(circle(24 + flip * 7.5, sy, 2.8), shirt[2], INK, 1.0)
    s.fill(box(24, ty, tw, th, 3 if k["clothes"] == "overalls" else 2.5), cel(shirt, 24, ty - 1.5, 9, 7, soft=True),
           INK, 1.2)
    if k["clothes"] == "overalls":
        s.fill(box(24, ty + 4.2, 8.2, 2.6, 1.5), DENIM[2], INK, 1.0)
        if view == "front":
            s.paint(poly([(21, ty - 5.5), (24, ty - 2.5), (27, ty - 5.5)]) <= 0, WHITE)  # collar
            s.paint(box(24, ty + 1.7, 4.2, 2.6, 1) <= 0, DENIM[2])
            s.paint(box(24, ty + 2.1, 2.2, 1.2, 0.5) <= 0, DENIM[3])  # pocket
            for x in (20.5, 27.5):
                s.paint(segment(x, ty - 4.5, x, ty, 1.4) <= 0, DENIM[2])
                s.paint(circle(x, ty, 0.9) <= 0, GOLD[3])
        else:  # straps crossing on the back
            s.paint(segment(20, ty - 4.8, 27, ty + 2.5, 1.5) <= 0, DENIM[2])
            s.paint(segment(28, ty - 4.8, 21, ty + 2.5, 1.5) <= 0, DENIM[2])
    else:
        if view == "front":
            s.paint(circle(24, ty - 0.5, 1.6) <= 0, shirt[4])  # badge
        s.fill(poly([(17, ty + 3), (31, ty + 3), (34.5, ty + 9), (13.5, ty + 9)]),
               cel(SKIRT, 24, ty + 5, 10, 5, soft=True), INK, 1.2)
        for x in (19, 24, 29):
            s.paint(segment(x, ty + 4, x + (x - 24) * 0.25, ty + 8.5, 0.7) <= 0, SKIRT[1])


def side_face(s, cx, cy, r, shape=(1.0, 0.95, 0.0)):
    """The face in profile, looking right, for a head centred at (cx, cy) of radius
    r: only the front and lower part of the head (the rest is hair), its front
    nearly straight with a small nose, a small round chin, a big eye near the front,
    a rosy cheek and a small smile. Franka's (shape: as for face) is a little longer."""
    wide, tall, taper = shape
    long_ = (tall - 0.95) * r  # how much longer than Tilda's
    fx, fy = cx + r * 0.3, cy + r * 0.28 + long_ * 0.5  # the face's middle
    rx, ry = r * 0.76, r * 0.72 + long_ * 0.5
    # Narrowing towards a small, soft chin under the mouth: no jaw line.
    face = union(egg(fx, fy, rx, ry, -0.3),
                 ellipse(fx + rx * 0.52, fy + ry * 0.66, rx * 0.26, ry * 0.24),  # the chin
                 ellipse(fx + rx * 0.98, fy - ry * 0.1, 1.1, 1.0))  # the nose
    # Round off the back of the jaw: the underside slopes up from the chin to the ear.
    face = np.maximum(face, ellipse(fx + rx * 0.45, fy - ry * 0.15, rx * 1.2, ry * 1.08))
    # Behind the lock of hair in front of the ear (see kid), it's all hair.
    face = np.maximum(face, (cx - 2.2) - X)
    s.fill(face, cel(SKIN, fx, fy - 1, rx + 1, ry + 1, soft=True), INK, 1.2)
    ex, ey = fx + rx * 0.5, fy - ry * 0.2  # a big eye, near the front
    s.paint(ellipse(ex, ey, r * 0.13, r * 0.24) <= 0, INK)
    s.paint(circle(ex - r * 0.02, ey - r * 0.1, r * 0.07) <= 0, WHITE)
    s.paint(ellipse(fx - rx * 0.12, fy + ry * 0.28, r * 0.17, r * 0.1) <= 0, (246, 150, 140))  # cheek
    mx, my = fx + rx * 0.78, fy + ry * 0.42  # a small smile
    s.line(mx - r * 0.14, my - r * 0.02, mx, my + r * 0.06, 1.0, (130, 40, 52))
    s.line(mx, my + r * 0.06, mx + r * 0.1, my - r * 0.04, 1.0, (130, 40, 52))
    return face


def kid(name, view="front", frame=0):
    """One buddy in one view and pose (a column of the player sheet, see POSES)."""
    k = KIDS[name]
    if IDLE_COLUMN <= frame < IDLE_COLUMN + len(IDLE[name]):
        pose = IDLE[name][frame - IDLE_COLUMN] if view == "front" else POSES[0]
    else:
        pose = POSES[0 if (view != "side" and frame in SIDE_ONLY) or (view != "front" and frame in FRONT_ONLY)
                     else frame]
    if view == "back" and pose.get("arms") == "reach":
        pose = dict(pose, arms="up", bob=0)  # from behind, reaching up
    lean = pose.get("lean", 0) if view == "side" else 0
    b = pose["bob"]
    sway = pose.get("sway", -b * 0.8 + lean * 0.4)  # hair lags behind the bob
    b += k["lift"]  # the upper body sits this much higher than drawn in KIDS; the feet stay
    hair = BLONDE
    tie = ramp(k["shirt"], 0.2)
    cx, cy, r = k["head"]
    hx, hy, hrx, hry = k["cap"]
    s = Sprite()
    kid_hair_back(s, k, view, b, sway, lean)
    kid_legs(s, k, view, pose, b)
    kid_body(s, k, view, pose, b)
    cx += lean
    hx += lean
    cy += b
    hy += b
    if view == "side":
        # The head is mostly hair: the face shows only at the front and below; the
        # fringe comes down over the forehead to the eye, and a lock hangs in front
        # of the ear down to the jaw.
        cap = ellipse(hx - 1, hy, hrx - 0.5, hry)
        s.fill(cap, cel(hair, hx - 3, hy - 3, 12, 11, soft=True), dark(hair[0]), 1.2)
        for line in ([(cx + 3, cy - 10), (cx - 2, cy - 10.5), (cx - 6, cy - 9)],
                     [(cx - 7.5, cy + 1), (cx - 8.5, cy - 4), (cx - 6.5, cy - 8)]):
            path = smooth_path([(x, y, 0) for x, y in line])
            for a_, b_ in zip(path, path[1:]):
                s.paint((cap <= -0.8) & (segment(a_[0], a_[1], b_[0], b_[1], 0.5) <= 0), mix(hair[1], hair[2], 0.5))
        face_ = side_face(s, cx, cy, r, k["face"])
        on_face = face_ <= -1
        long_ = (k["face"][1] - 0.95) * r
        # A narrow lock in front of the ear, down to the jaw, and the fringe down to
        # the eye: edged only where they lie on the face.
        globals()["hair"](s, [(cx - 3.5, cy - 3), (cx - 0.2, cy - 2.5), (cx + 0.2, cy + 4 + long_ * 0.5),
                              (cx - 0.6, cy + 7.5 + long_), (cx - 2, cy + 8 + long_), (cx - 3, cy + 4)],
                          [[(cx - 1.6, cy - 1), (cx - 1.4, cy + 6 + long_)]], hair, (cx - 2, cy), (3, 8), edge=on_face)
        globals()["hair"](s, [(cx - 3, cy - 9.5), (cx + 7, cy - 9), (cx + 10.6, cy - 5), (cx + 10.4, cy - 1.4),
                              (cx + 9, cy - 3), (cx + 7.6, cy - 0.8), (cx + 6, cy - 3.2), (cx + 4.2, cy - 0.6),
                              (cx + 2.5, cy - 3), (cx - 1, cy - 3)],
                          [[(cx + 1, cy - 7.5), (cx + 4.5, cy - 5), (cx + 4.4, cy - 1.6)],
                           [(cx + 4, cy - 8), (cx + 7.5, cy - 5.5), (cx + 7.6, cy - 1.8)]],
                          hair, (cx + 3, cy - 6), (9, 6), edge=on_face)
        s.paint(segment(cx - 6, cy - 7.5, cx + 3, cy - 9.2, 1.2) <= 0, hair[4])
        if pose.get("sweat"):
            dx, dy = cx + 8.5, cy - 11.5  # off the brow, where it shows against the cave
            drop = union(circle(dx, dy, 2.0), poly([(dx - 2.4, dy - 4), (dx + 1.9, dy - 0.6), (dx - 1.4, dy + 1.4)]))
            s.fill(drop, (170, 220, 255), INK, 0.8)
            s.paint(circle(dx + 0.5, dy + 0.3, 0.7) <= 0, WHITE)
        if k["hair"] == "bunches":
            bunch(s, cx - 3, cy - 8, -1, sway, tie[3])  # the near one
        else:
            s.fill(ellipse(cx - 6, cy - 8.5, 2.2, 2.0), tie[2], INK, 0.8)  # hair tie
    elif view == "back":
        for flip in (-1, 1):  # ears
            s.fill(ellipse(cx + flip * r * 1.02, cy + 2, 1.6, 2.4), SKIN[2], INK, 0.8)
        cap = ellipse(hx, hy, hrx, hry)
        s.fill(cap, hair[2], dark(hair[0]), 1.2)
        s.paint((cap <= 0) & (Y > hy + hry * 0.5), hair[1])
        s.paint((cap <= -1) & (ellipse(hx - 3, hy - 5, hrx * 0.55, hry * 0.35) <= 0), hair[3])
        s.paint(ellipse(hx - 4, hy - 6.5, 3, 1.4) <= 0, hair[4])
        for x in (-6.5, -3, 0.5, 4, 7):  # strands, combed down round the head
            path = smooth_path([(cx + x * 0.5, cy - r * 0.9, 0), (cx + x * 0.95, cy - r * 0.2, 0),
                                (cx + x * 1.1, cy + r * 0.75, 0)])
            for a_, b_ in zip(path, path[1:]):
                s.paint((cap <= -1) & (segment(a_[0], a_[1], b_[0], b_[1], 0.6) <= 0), mix(hair[1], hair[2], 0.4))
        if k["hair"] == "ponytail":
            # From behind, the ponytail hangs down the back of the head.
            outline = [(cx - 3, cy - 7), (cx + 3, cy - 7), (cx + 4.5 + sway, cy + 6), (cx + sway * 2, cy + 13),
                       (cx - 4.5 + sway, cy + 6)]
            strands = [[(cx - 1, cy - 5), (cx - 1.5 + sway, cy + 3), (cx - 0.5 + sway * 1.8, cy + 10)],
                       [(cx + 1.5, cy - 5), (cx + 1.8 + sway, cy + 3), (cx + 1 + sway * 1.8, cy + 9)]]
            globals()["hair"](s, outline, strands, hair, (cx - 1, cy + 1), (5, 9))
            s.fill(ellipse(cx, cy - 6.5, 3, 2), tie[2], INK, 0.8)
        if pose.get("arms") == "up":
            # One arm stretched up past the head.
            sy = k["shoulder"] + b
            shirt = ramp(k["shirt"], 0.2)
            s.fill(segment(32, sy, 34.5, sy - 13, 3.8), SKIN[2], INK, 1.1)
            s.fill(circle(34.8, sy - 14.5, 2.6), SKIN[2], INK, 1.0)
            s.fill(segment(31.5, sy + 0.5, 33, sy - 4, 5.0), shirt[2], INK, 1.0)
    else:
        cap = ellipse(hx, hy, hrx, hry)
        s.fill(cap, cel(hair, hx - 2, hy - 3.5, 12, 11, soft=True), dark(hair[0]), 1.2)
        # Strands combed out from the crown, round the sides of the head.
        for x in (-1, 1):
            for spread in (0.55, 0.85):
                path = smooth_path([(hx + x * hrx * 0.15, hy - hry * 0.85, 0), (hx + x * hrx * spread, hy - hry * 0.3, 0),
                                    (hx + x * hrx * (spread + 0.12), hy + hry * 0.4, 0)])
                for a_, b_ in zip(path, path[1:]):
                    s.paint((cap <= -1) & (segment(a_[0], a_[1], b_[0], b_[1], 0.55) <= 0), hair[1])
        face(s, cx, cy, r, pose.get("shut", False), pose.get("yawn", False), pose.get("expression"), k["face"])
        # The fringe, its corners rounded, with strands; and a soft shadow on the
        # forehead just under it.
        if k["hair"] == "ponytail":
            outline = [(13.5, 12), (17, 5.5), (25, 3.8), (33, 6.5), (35, 12), (31, 9.5), (26, 11.5), (22, 9),
                       (17.5, 12.5)]
            strands = [[(19, 6), (17.5, 9), (16, 11)], [(24, 5), (23.5, 8), (22.5, 9.5)], [(29, 6), (29.5, 9), (31, 9.8)]]
        else:
            outline = [(14, 17.5), (17, 11), (24, 9.2), (31, 11), (34, 17.5), (30, 14.5), (27, 16.5), (24, 14),
                       (21, 16.5), (18, 14.5)]
            strands = [[(19, 11), (18, 13.5), (17.6, 15)], [(24, 10.5), (24, 12.5)], [(29, 11), (30, 13.5), (30.4, 15)]]
        outline = [(x, y + b) for x, y in outline]
        strands = [[(x, y + b) for x, y in line] for line in strands]
        shade = smooth_poly([(x, y + 1.3) for x, y in outline])
        s.paint((shade <= 0) & (ellipse(cx, cy, r - 1.2, r - 1.2) <= 0), SKIN[1])
        wide, tall, taper = k["face"]
        skin = egg(cx, cy + (tall - 0.95) * r * 0.5, r * wide, r * tall, taper) <= -1
        globals()["hair"](s, outline, strands, hair, (hx - 2, hy - 3.5), (12, 11), edge=skin)
        s.paint(segment(cx - 6, cy - 8.5, cx, cy - 10.5, 1.2) <= 0, hair[4])
        shirt = ramp(k["shirt"], 0.2)
        sy = k["shoulder"] + b
        arms = pose.get("arms")
        both = ("stretch", "fling", "cheer")
        for flip in ((-1, 1) if arms in both else (1,) if arms == "toss" else ()):
            # Stretching both arms up over the head, flinging them up in shock, a
            # ta-da, or one hand flicking the ponytail.
            if arms == "stretch":
                hx, hy = 24 + flip * 9.5, sy - 22
            elif arms == "fling":
                hx, hy = 24 + flip * 16.5, sy - 11
            elif arms == "cheer":
                hx, hy = 24 + flip * 14, sy - 19
            else:
                hx, hy = 40, sy - 13.5  # on the ponytail
            s.fill(segment(24 + flip * 7.5, sy, hx, hy, 3.6), SKIN[2], INK, 1.1)
            s.fill(circle(hx, hy - 1, 2.5), SKIN[2], INK, 1.0)
            s.fill(segment(24 + flip * 7.5, sy + 0.5, 24 + flip * 8.5, sy - 3.5, 5.0), shirt[2], INK, 1.0)
    return s.outline(INK, 1.0)


def franka():
    return kid("franka")


def tilda():
    return kid("tilda")


PLAYER_VIEWS = ("front", "back", "side")
PLAYER_FRAMES = len(POSES)


def player_sprites():
    """The player sheet, assets/graphics/players.png: one row per character and view
    (Franka front, back, side, then Tilda's), one column per pose (see POSES). Same
    order as the constants in src/game/playeranim.h."""
    return [kid(name, view, frame) for name in ("franka", "tilda") for view in PLAYER_VIEWS
            for frame in range(PLAYER_FRAMES)]


# Where the dwarf's sprites are in the tile sheet, and the king's.
FIRST_DWARF = 141
DWARF_SPRITES = 64
FIRST_KING = 206


# Same order as enum class Sprite in src/game/tileset.h.
def all_sprites():
    return [
        empty(), dirt(), bedrock(), brick_wall(), crumble_wall(), ghost_wall(), quicksand(), glowmoss(),
        prism_wall(), goo_pool(), lift(False), lift(True),
        door(KEY_COLORS[0]), door(KEY_COLORS[1]), door(KEY_COLORS[2]), door(KEY_COLORS[3]),
        boulder(), emerald(), diamond(), nut(), bomb(), dynamite(),
        key(KEY_COLORS[0]), key(KEY_COLORS[1]), key(KEY_COLORS[2]), key(KEY_COLORS[3]),
        checkpoint(),
        termite(), flutter(), glimmerbug(), nibbler(),
        franka(), tilda(),
        explosion(True), explosion(False),
        checkpoint(lit=True), dynamite(lit=True), prism_wall(active=True),
        # Terrain variants, picked by cell position so large areas don't look stamped.
        empty(1), empty(2), dirt(1), dirt(2), bedrock(1), bedrock(2),
        drop(),
        dirt(3), dirt(4), dirt(5),
        *[dirt_edge(side, variant) for variant in range(DIRT_EDGE_VARIANTS) for side in range(4)],
        *[moss_edge(side, variant) for variant in range(DIRT_EDGE_VARIANTS) for side in range(4)],
        *[moss_rim(side, variant) for variant in range(DIRT_EDGE_VARIANTS) for side in range(4)],
        *[moss_dirt_edge(side, variant) for variant in range(DIRT_EDGE_VARIANTS) for side in range(4)],
        door_open(KEY_COLORS[0]), door_open(KEY_COLORS[1]), door_open(KEY_COLORS[2]), door_open(KEY_COLORS[3]),
        *corner_pieces(),
        *[door_open(color, front=True) for color in KEY_COLORS],
        star_opal(), hard_nut(), hard_nut(cracked=True), chest(), chest(full=True),
        dwarf("walk", 0), dwarf("walk", 1), dwarf("dig", 0), dwarf("dig", 1), dwarf("angry", 0), dwarf("angry", 1),
        dwarf_sack(), dwarf("beer", 0), dwarf("beer", 1), dwarf("beer", 2),
        dwarf("fury-run", 0), dwarf("fury-run", 1),
        dwarf("fury-dig", 0), dwarf("fury-dig", 1), dwarf("fury-stamp", 0), dwarf("fury-stamp", 1),
        dwarf(), dwarf("walk", 0), dwarf("walk", 1), dwarf("dig", 1), dwarf("dig", 0),
        # From the front and from behind: only drawn as the side view here (see tools/art).
        *[sprite for _ in range(2) for sprite in (dwarf(), dwarf("walk", 0), dwarf("walk", 1), dwarf("dig", 0),
                                                  dwarf("dig", 1), dwarf("dig", 1), dwarf("dig", 0))],
        dwarf_sack(), dwarf_sack(),
        dwarf("fury-run", 0), dwarf("fury-run", 1), dwarf("fury-dig", 1), dwarf("fury-dig", 0),
        *[sprite for _ in range(2) for sprite in (dwarf("fury-run", 0), dwarf("fury-run", 1), dwarf("fury-dig", 0),
                                                  dwarf("fury-dig", 1), dwarf("fury-dig", 1), dwarf("fury-dig", 0))],
        dwarf("angry", 0), dwarf("angry", 1), dwarf("beer", 2),
        dwarf(), dwarf(), dwarf(), dwarf(),  # napping, and admiring a gem
        dwarf(), dwarf(), empty(), empty(), empty(),  # patting a monster: he, his arm, and a heart
        # The king: all of the dwarf's again (see crown_dwarfs()).
        *[empty() for _ in range(DWARF_SPRITES)],
    ]


def read_png(path):
    """An 8-bit RGB or RGBA PNG (not interlaced) as an RGBA array: enough for the
    files in tools/art, without needing an image library."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        raise ValueError(f"{path}: not a PNG")
    pos, idat = 8, b""
    while pos < len(data):
        length, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + length]
        if kind == b"IHDR":
            width, height, depth, colour, _, _, interlace = struct.unpack(">IIBBBBB", body)
            if depth != 8 or colour not in (2, 6) or interlace:
                raise ValueError(f"{path}: only 8-bit RGB or RGBA, not interlaced")
        elif kind == b"IDAT":
            idat += body
        pos += 12 + length
    channels = 4 if colour == 6 else 3
    stride = width * channels
    raw = zlib.decompress(idat)
    rows = np.zeros((height, stride), np.uint8)
    previous = np.zeros(stride, np.int32)
    for y in range(height):
        kind = raw[y * (stride + 1)]
        line = np.frombuffer(raw, np.uint8, stride, y * (stride + 1) + 1).astype(np.int32)
        if kind == 0:
            out = line
        elif kind == 2:
            out = (line + previous) & 255
        else:  # sub, average, paeth: each pixel depends on the one before it
            out = np.zeros(stride, np.int32)
            for i in range(stride):
                left = out[i - channels] if i >= channels else 0
                up, up_left = previous[i], previous[i - channels] if i >= channels else 0
                if kind == 1:
                    predicted = left
                elif kind == 3:
                    predicted = (left + up) // 2
                else:
                    p = left + up - up_left
                    pa, pb, pc = abs(p - left), abs(p - up), abs(p - up_left)
                    predicted = left if pa <= pb and pa <= pc else up if pb <= pc else up_left
                out[i] = (line[i] + predicted) & 255
        rows[y] = out
        previous = out
    image = rows.reshape(height, width, channels)
    if channels == 3:
        image = np.dstack([image, np.full((height, width), 255, np.uint8)])
    return image


# --- Art that replaces the drawn sprites ---------------------------------------
#
# tools/art holds art made elsewhere (e.g. with an image generator) that takes the
# place of what this script draws:
#   tools/art/<sheet>/<index>-<name>.png  a whole cell of tiles.png, animations.png,
#                                         players.png or enemies.png (index counted
#                                         left to right, top to bottom, from 0),
#                                         pasted over the drawn one
#   tools/art/textures/<name>.png         a terrain texture, N x N (the sprite at 4x),
#                                         wrapping at its edges, used instead of the
#                                         drawn one; edges and corners are made from
#                                         it too (see texture())

ART = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tools", "art")


def texture(name, variant=None):
    """The texture tools/art/textures/<name>.png as N x N x 3 floats, or None. For
    a variant, <name>-<variant>.png if there is one (variants of a terrain must
    share their edges, so they join each other), else <name>.png."""
    path = os.path.join(ART, "textures", name + ".png")
    if variant is not None and os.path.exists(os.path.join(ART, "textures", f"{name}-{variant}.png")):
        path = os.path.join(ART, "textures", f"{name}-{variant}.png")
    if not os.path.exists(path):
        return None
    image = read_png(path)
    if image.shape[:2] != (N, N):
        raise ValueError(f"{path}: must be {N} x {N}")
    return image[..., :3].astype(float)


def paste_art(sheet, name, columns):
    """Pastes the cells in tools/art/<name> over the drawn sheet."""
    folder = os.path.join(ART, name)
    if not os.path.isdir(folder):
        return 0
    count = 0
    for file in sorted(os.listdir(folder)):
        index = file.split("-")[0].split(".")[0]
        if not file.endswith(".png") or not index.isdigit():
            continue
        cell = read_png(os.path.join(folder, file))
        ox, oy = int(index) % columns * SIZE, int(index) // columns * SIZE
        if cell.shape[:2] != (SIZE, SIZE) or oy + SIZE > sheet.shape[0]:
            raise ValueError(f"{folder}/{file}: must be {SIZE} x {SIZE} and inside the sheet")
        sheet[oy:oy + SIZE, ox:ox + SIZE] = cell
        count += 1
    return count


def crowned(cell):
    """A dwarf's picture as the king's: purple instead of green, and a golden crown instead of the
    dome of his helmet. Works on any pose, as it goes by the colours."""
    out = cell.copy()
    rgb = cell[..., :3].astype(float) / 255
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    solid = cell[..., 3] > 127
    value = rgb.max(-1)
    rows = np.arange(cell.shape[0])[:, None]
    gem = (solid & (g > 0.72) & (g > r + 0.2) & (g > b + 0.1)).sum() > 20  # he's admiring one: leave it green
    cloth = solid & (g > r + 0.05) & (g > b + 0.02) & (value < 0.72) & ((rows < 25) | (not gem) | (abs(np.arange(cell.shape[1]) - 24) > 9))
    out[..., :3][cloth] = np.clip(np.array([150, 62, 205]) * np.clip(value / 0.6, 0, 1.25)[..., None], 0, 255)[cloth]
    # Where the steel dome meets the brow band, in each column.
    steel = solid & (b > r + 0.06) & (b >= g) & (value > 0.42)
    if steel[:22].sum() < 60:
        return out  # just his arm
    feet = np.nonzero(solid[40:46])[1]
    middle = int(round((feet.min() + feet.max()) / 2))
    ends = {}
    for x in range(max(0, middle - 13), min(cell.shape[1], middle + 13)):
        best, start = (0, 0), None
        for y in range(23):
            if steel[y, x] and y < 22:
                start = y if start is None else start
            elif start is not None:
                if y - start > best[0] and start < 12:
                    best = (y - start, y - 1)
                start = None
        if best[0] >= 3:
            ends[x] = best[1]
    xs = np.array(sorted(ends))
    ys = np.array([ends[x] for x in xs], float)
    base = np.median(ys)
    xs, ys = xs[np.abs(ys - base) < 4], ys[np.abs(ys - base) < 4]
    fit = np.polyfit(xs, ys, 2 if len(xs) > 12 else 1)
    left, right = xs.min(), xs.max()
    gold, bright, dark, ink = (244, 178, 30), (255, 238, 128), (196, 116, 20), (62, 28, 36)
    points = 3
    width = (right - left + 1) / points
    tops = {}
    for x in [*range(max(0, left - 6), left), *range(right + 1, min(cell.shape[1], right + 4))]:
        edge = int(round(np.polyval(fit, left if x < left else right)))
        out[:edge, x][steel[:edge, x] | (solid[:edge, x] & (value[:edge, x] < 0.42))] = 0  # what sticks out of the dome
    for x in range(left, right + 1):
        bottom = int(round(np.polyval(fit, x)))
        t = ((x - left + 0.5) / width) % 1.0
        top = bottom - 2 - int(round(9 * (1 - abs(2 * t - 1))))
        y = bottom
        while y >= 0 and solid[y, x]:  # the dome goes, up to its outline
            out[y, x] = 0
            y -= 1
        if y >= 0:
            out[y, x] = 0  # its soft edge
        for y in range(max(0, top), bottom + 1):
            out[y, x] = (*(bright if t < 0.42 else gold if t < 0.75 else dark), 255)
        tops[x] = max(0, top)
    # An ink line round the points, and a ruby in the band under each.
    crown = np.zeros_like(solid)
    for x in range(left, right + 1):
        crown[tops[x]:int(round(np.polyval(fit, x))) + 1, x] = True
    for y in range(24):
        for x in range(max(1, left - 1), min(cell.shape[1] - 1, right + 2)):
            near = crown[max(0, y - 1):y + 2, x].any() or crown[y, x - 1:x + 2].any()
            if near and not crown[y, x] and out[y, x, 3] < 128:
                out[y, x] = (*ink, 255)
    for i in range(points):
        x = int(left + (i + 0.5) * width)
        y = int(round(np.polyval(fit, x))) - 2
        out[y - 1:y + 1, x:x + 2] = (222, 24, 60, 255)
        out[y - 1, x] = (255, 130, 150, 255)
    return out


def crown_dwarfs(sheet):
    """Fills in the king's sprites: the dwarf's, with a crown (his satchel stays as it is)."""
    for i in range(DWARF_SPRITES):
        (ox, oy), (kx, ky) = [(n % COLUMNS * SIZE, n // COLUMNS * SIZE) for n in (FIRST_DWARF + i, FIRST_KING + i)]
        sheet[ky:ky + SIZE, kx:kx + SIZE] = crowned(sheet[oy:oy + SIZE, ox:ox + SIZE])


def write_png(path, image):
    height, width = image.shape[:2]
    raw = b"".join(b"\x00" + image[y].tobytes() for y in range(height))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)  # 8-bit RGBA
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def build_sheet(sprites, columns=COLUMNS):
    rows = math.ceil(len(sprites) / columns)
    sheet = np.zeros((rows * SIZE, columns * SIZE, 4), np.uint8)
    for i, sprite in enumerate(sprites):
        ox, oy = (i % columns) * SIZE, (i // columns) * SIZE
        sheet[oy:oy + SIZE, ox:ox + SIZE] = sprite.pixels()
    return sheet


# --- Tile animations ---------------------------------------------------------------
#
# The sheet assets/graphics/animations.png: one row per animation, up to eight frames,
# in the order of the constants in src/game/tileanim.h. Overlays (twinkle, sprinkle)
# are drawn over the normal sprite; the rest replace it.

def twinkle(frame):
    """A glint, drawn over gems and keys: grows, flashes, shrinks (centred in the cell;
    the game moves it to where the sprite catches the light)."""
    s = Sprite()
    size = [5.0, 11.0, 8.0, 3.5][frame]
    if frame in (1, 2):  # a soft halo and thin diagonal rays at the brightest
        s.paint(circle(24, 24, size * 0.45) <= 0, (255, 255, 220))
        ray = size * 0.8
        s.line(24 - ray, 24 - ray, 24 + ray, 24 + ray, 0.6, (255, 255, 230))
        s.line(24 - ray, 24 + ray, 24 + ray, 24 - ray, 0.6, (255, 255, 230))
    s.sparkle(24, 24, size)
    s.paint(circle(24, 24, 1.4) <= 0, WHITE)
    return s


SPRINKLE_FRAMES = 8
# Stars round a door that can be entered: x, starting y, size, phase (in frames).
SPRINKLE_STARS = [(7, 40, 5.5, 0), (41, 34, 5.0, 2), (13, 22, 4.5, 4), (36, 16, 5.5, 6), (24, 32, 4.0, 3),
                  (29, 45, 3.8, 5), (19, 10, 4.2, 1), (43, 24, 3.5, 7)]


def sprinkle(frame):
    """Stars rising and twinkling round a door, looping over SPRINKLE_FRAMES frames."""
    s = Sprite()
    for x, y, size, phase in SPRINKLE_STARS:
        t = ((frame + phase) % SPRINKLE_FRAMES) / SPRINKLE_FRAMES
        r = math.sin(math.pi * t) * size
        if r < 0.6:
            continue
        color = (255, 244, 170) if phase % 2 else (255, 255, 236)
        s.sparkle(x, y - t * 10, r, color)
    return s.outline(dark((150, 120, 40)), 0.8)


def lift_frame(frame):
    """The open exit, its light pulsing and its glitter rising."""
    return lift(True, frame)


def bomb_frame(frame):
    """The bomb, its fuse spark flickering."""
    return bomb(frame)


def checkpoint_frame(frame):
    """The lit lantern, its flame flickering."""
    return checkpoint(lit=True, flicker=frame)


ANIM_COLUMNS = 8


def rubble(frame, tones, dust, seed, frames=6, fade_to=CAVE[2]):
    """Something breaking up: clods fly apart and drop, shrinking, and a puff of dust
    swells and fades. tones: the clods' ramp; dust: the puff's colour."""
    s = Sprite()
    t = frame / (frames - 1)
    if frame >= 1:  # the dust, swelling, then thinning out to a few wisps
        for i, (x, y, r) in enumerate([(16, 30, 7), (31, 28, 8), (24, 20, 6), (24, 36, 7)]):
            radius = r * (0.6 + t * 0.7) * (1.0 if t < 0.7 else (1 - t) / 0.3 * 0.9 + 0.1)
            if radius > 1.2:
                s.paint(circle(x + (x - 24) * t * 0.6, y - t * 4, radius) <= 0, mix(dust, fade_to, t * 0.6))
    rng = np.random.default_rng(seed)
    for _ in range(11):
        x0, y0 = rng.uniform(10, 38), rng.uniform(10, 38)
        vx, vy = (x0 - 24) * 0.9 + rng.uniform(-3, 3), rng.uniform(-14, -4)
        size = rng.uniform(2.4, 4.4) * (1 - t * 0.65)
        x, y = x0 + vx * t, y0 + vy * t + 34 * t * t  # thrown out, then falling
        if size > 0.8 and -4 < y < 52:
            clod = poly([(x - size, y), (x - size * 0.2, y - size), (x + size, y - size * 0.3), (x + size * 0.5,
                                                                                                  y + size * 0.8)])
            s.fill(clod, tones[2], dark(tones[0]), 0.9)
            s.paint(circle(x - size * 0.25, y - size * 0.3, size * 0.35) <= 0, tones[3])
    return s


CRUMBLE_FRAMES = 8  # kCrumbleFrames in src/game/playscreen.cpp


def dirt_burst(frame, frames=CRUMBLE_FRAMES):
    """Dirt dug out by a buddy reaching into it (without stepping in), drawn over the
    cell's own dirt tile like dirt_crumble: a ragged hole bursts open in the middle
    and widens until the dirt is all gone. By frame f it has got BURST_REACH * (f + 1)
    / frames from the middle (the game opens the neighbours' ragged edges in step,
    see PlayScreen::edgeShown). The game puts a puff of dirt over it."""
    s = Sprite()
    cave = empty(0).rgb
    rng = np.random.default_rng(77)
    speckle = np.repeat(np.repeat(rng.random((SIZE, SIZE)), SUPER, 0), SUPER, 1)
    lumps = 6 * (0.8 * noise(78, 6, 2) + 0.2 * speckle - 0.5)
    reach = BURST_REACH * (frame + 1) / frames
    if frame == frames - 1:
        reach += 8  # all gone
    eaten = np.hypot(X - SIZE / 2, Y - SIZE / 2) + lumps < reach
    s.rgb[eaten] = cave[eaten]
    s.alpha |= eaten
    # A dark rim of earth round the hole, so it reads as crumbly lumps.
    left = ~eaten
    inner = (np.roll(left, SUPER, 0) & np.roll(left, -SUPER, 0) & np.roll(left, SUPER, 1) &
             np.roll(left, -SUPER, 1))
    rim = left & ~inner
    rim[:SUPER, :] = rim[-SUPER:, :] = False  # not along the tile's own border
    rim[:, :SUPER] = rim[:, -SUPER:] = False
    s.paint(rim, mix(DIRT[0], DIRT[1], 0.4))
    return s


BURST_REACH = 36  # kBurstReach in src/game/playscreen.cpp: past the corners by the last frame


def dirt_crumble(frame, direction, frames=CRUMBLE_FRAMES):
    """Dug dirt crumbling away in front of the buddy digging it, drawn over the cell's
    own dirt tile. direction 0..3: dug up, right, down, left (enum Direction), so the
    buddy is on the opposite side. A ragged front moves through the cell away from
    the buddy: by frame f it has reached SIZE * (f + 1) / frames from the buddy's
    side (the game reveals the neighbours' ragged edges in step, see
    PlayScreen::render). Behind it is the dark cave, with a dark rim of earth along
    it; crumbs break off it and drop. Only what's gone is
    drawn (the rest is transparent, so the game's own dirt shows through, whichever
    look the cell has). Frame 0 eats about as deep as the ragged edge the cell
    already had on the buddy's side, so it takes over from it seamlessly."""
    s = Sprite()
    side = (direction + 2) % 4  # the side the buddy digs in from (dirt_edge's sides)
    cave = empty(0).rgb
    # Coordinates along the buddy's side (u) and away from it (v).
    u, v = [(X, Y), (Y, SIZE - X), (SIZE - X, SIZE - Y), (SIZE - Y, X)][side]

    def place(cu, cv):  # back from (u, v) to (x, y)
        return [(cu, cv), (SIZE - cv, cu), (SIZE - cu, SIZE - cv), (cv, SIZE - cu)][side]

    # The front's ragged profile: a slow wave and pixel-sized bumps along it, like
    # dirt_edge, plus lumpy noise, so it leaves pockets and lumps as it goes.
    rng = np.random.default_rng(71)
    i = np.arange(SIZE)
    wave_ = 1.6 * np.sin(i / SIZE * 2 * np.pi * 2.2 + 1.3)
    bumps = np.repeat(rng.choice([-2, -1, 0, 0, 1, 1, 2], SIZE // 2 + 1), 2)[:SIZE]
    profile = (wave_ + bumps)[np.floor(u).astype(int).clip(0, SIZE - 1)]
    speckle = np.repeat(np.repeat(rng.random((SIZE, SIZE)), SUPER, 0), SUPER, 1)
    lumps = 6 * (0.8 * noise(72, 6, 2) + 0.2 * speckle - 0.5)
    front = SIZE * (frame + 1) / frames + 1
    if frame == frames - 1:
        front += 8  # all gone; the neighbour beyond shows its own ragged edge
    eaten = v + profile + lumps < front
    s.rgb[eaten] = cave[eaten]
    s.alpha |= eaten
    # A dark rim on what's left, along the front, so it reads as crumbly lumps.
    left = ~eaten
    inner = (np.roll(left, SUPER, 0) & np.roll(left, -SUPER, 0) & np.roll(left, SUPER, 1) &
             np.roll(left, -SUPER, 1))
    rim = left & ~inner
    rim[:SUPER, :] = rim[-SUPER:, :] = False  # not along the tile's own border
    rim[:, :SUPER] = rim[:, -SUPER:] = False
    s.paint(rim, mix(DIRT[0], DIRT[1], 0.4))
    # Crumbs breaking off the front and dropping (always down, whichever way it's
    # dug); gone once they've fallen a little way.
    t = (frame + 1) / frames
    crumbs = np.random.default_rng(73)
    for _ in range(10):
        cu = crumbs.uniform(6, SIZE - 6)
        start = crumbs.uniform(0.05, 0.75)
        r0 = crumbs.uniform(0.9, 1.5)
        dt = t - start
        if dt < 0 or dt > 0.3:
            continue
        x0, y0 = place(cu, SIZE * start - 2)
        y = y0 + 140 * dt * dt + 6 * dt
        if 1 < y < SIZE - 1:
            s.fill(circle(x0, y, r0 * (1 - dt)), DIRT[2], dark(DIRT[0]), 0.6)
    return s


def burst(frame, frames=5):
    """A little burst of sparkles where something was picked up."""
    s = Sprite()
    t = frame / (frames - 1)
    if frame <= 1:
        s.paint(circle(24, 24, 9 - frame * 4) <= 0, (255, 255, 220))
    for i in range(8):
        a = i * math.pi / 4 + t * 0.6
        dist = 5 + t * 17
        size = (6.5 if i % 2 == 0 else 4.5) * (1 - t * 0.7)
        s.sparkle(24 + math.cos(a) * dist, 24 + math.sin(a) * dist, size,
                  (255, 246, 170) if i % 2 == 0 else (255, 255, 255))
    return s


SPLASH_FRAMES = 8


def spray(frame, frames, tones, seed, count, height, width):
    """Tiny droplets, one or two pixels each, thrown up from the bottom of the cell,
    every one on an arc of its own, and falling back. tones: from fresh to spent."""
    rng = np.random.default_rng(seed)
    rgb, alpha = np.zeros((SIZE, SIZE, 3)), np.zeros((SIZE, SIZE))
    t = (frame + 0.5) / frames
    for _ in range(count):
        power, out, late, big = rng.random() ** 1.6, rng.normal(0, 0.45), rng.uniform(0, 0.22), rng.random() < 0.25
        life = 0.42 + 0.36 * power  # the higher, the longer
        at = (t - late) / life
        if not 0 < at < 1:
            continue
        x = int(SIZE / 2 + out * width * (0.25 + 0.75 * at))
        y = int(SIZE - 1 - 4 * height * (0.2 + 0.8 * power) * at * (1 - at))
        size = 2 if big and at < 0.7 else 1
        cell = np.s_[max(y, 0):y + size, max(x, 0):max(x + size, 0)]
        rgb[cell] = tones[min(int(at * len(tones)), len(tones) - 1)]
        alpha[cell] = 1
    return PixelSprite(rgb, alpha)


def lava_splash(frame):
    """Something falling into the lava, in the cell above it."""
    return spray(frame, SPLASH_FRAMES, [LAVA_YELLOW, LAVA_LIGHT, LAVA_BASE, LAVA_DARK], 5, 60, 40, 20)


def moss_splash(frame):
    """A moss drop landing and turning to moss."""
    return spray(frame, SPLASH_FRAMES, [MOSS_GLOW, (206, 240, 116), MOSS[3], MOSS[2]], 8, 50, 32, 22)


def drop_frame(frame, falling):
    """A moss drop, wobbling: hanging under the moss, it swells and settles; falling,
    it's stretched long and its sides ripple."""
    if falling:
        wx, wy = [(0.86, 1.12), (0.82, 1.18), (0.86, 1.12), (0.9, 1.06)][frame]
    else:
        wx, wy = [(1.0, 1.0), (1.08, 0.92), (1.0, 1.0), (0.94, 1.06)][frame]
    s = Sprite()
    cy = 30 - (wy - 1) * 6
    body = ellipse(24, cy, 12 * wx, 12 * wy)
    tip = poly([(24, cy - 25 * wy), (24 + 11 * wx, cy - 5 * wy), (24 - 11 * wx, cy - 5 * wy)])
    shape = union(body, tip)
    s.paint(shape <= 0, cel(MOSS, 24, cy - 2, 13 * wx, 17 * wy))
    s.paint(ellipse(24 - 5.5 * wx, cy - 3 * wy, 2.4 * wx, 4.4 * wy) <= 0, MOSS_GLOW)
    s.paint(circle(24 - 4 * wx, cy - 10 * wy, 1.2) <= 0, WHITE)
    return s.outline(dark(MOSS[0]), 2.0)


CREEP_FRAMES = 8  # kCreepFrames in src/game/playscreen.cpp


MOSS_BUD = 12        # kMossBud in src/game/playscreen.cpp: the bud's size before the moss takes the cell
MOSS_GROW_TO = 38    # kMossGrowTo: past the corners by the last frame of moss_grow
MOSS_GROW_FRAMES = 6  # kMossGrowFrames


def moss_blob(radius, rim=True):
    """A lumpy round blob of moss, radius pixels from the middle of the cell, with a
    dark rim. Its texture is the moss's own (it wraps), so where it covers the cell
    it looks just like moss there."""
    s = Sprite()
    lumps = 4 * (noise(82, 6, 2) - 0.5)
    dist = np.hypot(X - SIZE / 2, Y - SIZE / 2) + lumps
    covered = dist < radius
    s.rgb[covered] = glowmoss().rgb[covered]
    s.alpha |= covered
    if rim:
        s.paint((dist >= radius) & (dist < radius + 1.2), MOSS[0])
    return s


def moss_creep(frame, frames=CREEP_FRAMES):
    """Glowmoss about to take a cell, drawn over whatever is there (cave or dirt): a
    bud of moss swelling in the middle, up to MOSS_BUD pixels out, well clear of
    the cell's edges. When the moss takes the cell, moss_grow bursts on from it."""
    return moss_blob(3 + (MOSS_BUD - 3) * frame / (frames - 1))


def moss_grow(frame, frames=MOSS_GROW_FRAMES):
    """Glowmoss taking a cell: the bud bursts out to fill it, by frame f reaching
    MOSS_BUD + (MOSS_GROW_TO - MOSS_BUD) * (f + 1) / frames from the middle, drawn
    over what the cell was (the game adds the moss's ragged edges along the
    stretches it has reached, see PlayScreen::render). Full on the last frame."""
    if frame == frames - 1:
        return moss_blob(SIZE, rim=False)
    return moss_blob(MOSS_BUD + (MOSS_GROW_TO - MOSS_BUD) * (frame + 1) / frames)


def harden(frame, frames=5):
    """Glowmoss hardening: the cell's moss glow shrinks into a white flash and a few
    sparkles, uncovering what it became."""
    s = Sprite()
    t = frame / (frames - 1)
    if frame <= 2:
        r = [24, 15, 7][frame]
        glow = [MOSS[2], MOSS[4], MOSS_GLOW][frame]
        s.paint(box(24, 24, r, r, r * 0.5) <= 0, glow)
        s.paint(circle(24, 24, r * 0.45) <= 0, mix(glow, WHITE, 0.6))
    if frame >= 2:
        for i in range(4):
            a = i * math.pi / 2 + math.pi / 4
            dist = 4 + t * 14
            s.sparkle(24 + math.cos(a) * dist, 24 + math.sin(a) * dist, 7.5 * (1.2 - t), (255, 255, 224))
    return s


def sand_ripple(frame, frames=4):
    """Rings spreading in quicksand round something sinking, looping. Drawn at the
    bottom of the cell, where the sinking thing meets the sand."""
    s = Sprite()
    for k in range(2):
        t = ((frame + k * frames / 2) % frames) / frames
        rx, ry = 12 + t * 11, 1.6 + t * 2.4
        ring = cut(ellipse(24, 44, rx, ry), ellipse(24, 43.6, rx - 1.8, ry - 0.9))
        s.paint(ring <= 0, mix(DIRT[4], SAND[2], 0.4 * (1 - t)) if t < 0.75 else DIRT[3])
    return s


EXPLOSION_FRAMES = 8
SMOKE = ramp((132, 112, 130), 0.18)
# Fire, coolest first: deep red through orange and yellow to white-hot.
FLAME = [(150, 36, 40), (196, 52, 38), (230, 82, 36), (248, 126, 40), (253, 170, 58), (255, 210, 96),
         (255, 238, 160), (255, 252, 230)]


def blob(cx, cy, r, seed, wobble=1.4):
    """A circle whose edge wobbles a little, so clouds and flames aren't perfectly
    round."""
    return circle(cx, cy, r) + (noise(seed, 4, 3) - 0.5) * 2.6 * wobble


def explosion_frame(frame):
    """An explosion cloud, filling its cell so the cells of a blast join up: a white
    flash, a jagged fireball that swells, breaks up into billows of fire, and cools
    to smoke that rises and thins out. Shaded in many tones: the fire glows from a
    white-hot heart out to deep red, and each billow of smoke is lit from the top
    left, with a shadow underneath and the fire's glow on it while it burns."""
    s = Sprite()
    rng = np.random.default_rng(93)
    if frame == 0:  # the flash
        for r, tone in zip((22, 19.5, 17, 14, 11, 7), FLAME[2:]):
            s.paint(blob(24, 24, r, 400 + int(r)) <= 0, tone)
        return s
    if frame <= 3:  # the fireball
        heat = (frame - 1) / 2  # 0: hottest
        for layer, (outer, inner, tone) in enumerate([((23, 26), (15, 18), FLAME[0]), ((21, 23.5), (13, 16), FLAME[1])]):
            spikes = []
            for i in range(22):
                angle = i * math.pi / 11 + frame * 0.35 + layer * 0.14
                r = rng.uniform(*outer) if i % 2 == 0 else rng.uniform(*inner) - heat * 2
                spikes.append((24 + r * math.cos(angle), 24 + r * math.sin(angle)))
            s.paint(poly(spikes) <= 0, mix(tone, FLAME[0], heat * 0.5))
        if frame == 3:  # smoke creeping in at the rim
            for i in range(8):
                a = i * math.pi / 4 + 0.4
                x, y = 24 + 19 * math.cos(a), 24 + 19 * math.sin(a)
                s.paint(blob(x + 0.8, y + 0.8, 6.5, 410 + i) <= 0, SMOKE[0])
                s.paint(blob(x, y, 6.2, 410 + i) <= 0, mix(SMOKE[1], FLAME[1], 0.3))
                s.paint(blob(x - 1.6, y - 1.8, 3.4, 420 + i) <= 0, mix(SMOKE[2], FLAME[3], 0.2))
        # The glowing body, hottest towards its heart (up and left of the middle).
        for k, tone in enumerate(FLAME[2:]):
            r = (17.5 - k * 2.6) - heat * (2 + k * 0.4)
            if r > 1.2:
                c = 24 - k * 0.4
                s.paint(blob(c, c, r, 430 + k, 1.0 + 0.2 * k) <= 0, mix(tone, FLAME[1 + k], heat * 0.45))
        for _ in range(7):  # embers
            a, r = rng.uniform(0, 2 * math.pi), rng.uniform(9, 18)
            x, y = 24 + r * math.cos(a), 24 + r * math.sin(a)
            size = rng.uniform(1, 2)
            s.paint(circle(x, y, size) <= 0, FLAME[5])
            s.paint(circle(x - 0.3, y - 0.3, size * 0.5) <= 0, FLAME[7])
        return s
    # Smoke: billows that rise, shrink and thin out, the fire dying in the middle.
    t = (frame - 4) / 3
    puffs = [(24, 12, 7.5), (14, 16, 8), (34, 16, 8), (12, 31, 8.5), (36, 31, 8.5), (24, 37, 8), (17, 24, 7),
             (31, 24, 7), (24, 24, 10)]
    shapes = []
    for i, (x, y, r) in enumerate(puffs):
        x, y, r = x + (x - 24) * t * 0.25, y - t * 8, r * (1 - t * 0.55)
        if r >= 1.5:
            shapes.append((i, x, y, r))
    # The fire still glowing in the middle warms the smoke nearest it.
    warmth = [0.35, 0.18, 0.06, 0.0][frame - 4]

    def warm(tone, x, y):
        near = max(0.0, 1 - math.hypot(x - 24, y - 27) / 16)
        return mix(tone, FLAME[2], warmth * near)

    for i, x, y, r in shapes:  # shadows underneath first, so the billows overlap softly
        s.paint(blob(x + r * 0.12, y + r * 0.16, r, 440 + i, 0.9) <= 0, warm(SMOKE[0], x, y))
    for i, x, y, r in shapes:
        s.paint(blob(x, y, r * 0.94, 440 + i, 0.9) <= 0, warm(SMOKE[1], x, y))
    for i, x, y, r in shapes:
        s.paint(blob(x - r * 0.18, y - r * 0.22, r * 0.68, 450 + i, 0.7) <= 0, warm(SMOKE[2], x, y))
        s.paint(blob(x - r * 0.36, y - r * 0.42, r * 0.36, 460 + i, 0.4) <= 0, warm(SMOKE[3], x, y))
        if r > 4:
            s.paint(circle(x - r * 0.45, y - r * 0.5, r * 0.14) <= 0, SMOKE[4])
    if frame <= 5:
        r = 7 - (frame - 4) * 3
        for k, tone in enumerate((FLAME[1], FLAME[3], FLAME[5], FLAME[6])):
            rr = r * (1 - k * 0.24)
            if rr > 0.6:
                s.paint(blob(24, 27, rr, 470 + k, 0.5) <= 0, tone)
    return s


def explosion(big):
    """A cloud of fire: a jagged burst while it's fresh, a smoky puff as it fades."""
    s = Sprite()
    rng = np.random.default_rng(90 if big else 91)
    if big:
        spikes = []
        for i in range(22):
            angle = i * math.pi / 11 + 0.1
            r = rng.uniform(21, 24) if i % 2 == 0 else rng.uniform(12, 15)
            spikes.append((24 + r * math.cos(angle), 24 + r * math.sin(angle)))
        s.paint(poly(spikes) <= 0, (222, 62, 36))
        s.paint(circle(24, 24, 15) <= 0, (250, 128, 36))
        s.paint(circle(23, 23, 10.5) <= 0, (255, 196, 70))
        s.paint(circle(22, 22, 6) <= 0, (255, 246, 200))
        for _ in range(6):
            a, r = rng.uniform(0, 2 * math.pi), rng.uniform(8, 17)
            s.paint(circle(24 + r * math.cos(a), 24 + r * math.sin(a), rng.uniform(1, 2)) <= 0, (255, 236, 150))
    else:
        smoke = ramp((132, 112, 130), 0.18)
        puffs = [(rng.uniform(12, 36), rng.uniform(12, 36), rng.uniform(7, 11)) for _ in range(7)]
        for x, y, r in puffs:
            s.paint(circle(x, y, r) <= 0, smoke[1])
        for x, y, r in puffs:
            s.paint(circle(x - r * 0.2, y - r * 0.25, r * 0.72) <= 0, smoke[2])
            s.paint(circle(x - r * 0.4, y - r * 0.45, r * 0.32) <= 0, smoke[3])
        s.paint(circle(24, 27, 6) <= 0, (212, 116, 62))
        s.paint(circle(24, 27, 3.2) <= 0, (250, 186, 96))
    return s


DIRT_PUFF_FRAMES = 6
DUST = mix(DIRT[3], DIRT[4], 0.4)


def dirt_puff(frame, frames=DIRT_PUFF_FRAMES):
    """Dirt dug out by a buddy reaching in: a small puff of dust in the middle,
    swelling, drifting up and shrinking away, and clods flung out of it, tumbling as
    they fly and drop, with a few grains. Drawn over the cell as the hole opens (see
    dirt_burst)."""
    s = Sprite()
    t = (frame + 1) / frames
    # The dust: a few round lumps, lit from the top left, in solid shapes.
    dust = [mix(DUST, CAVE[2], 0.45), DUST, mix(DUST, WHITE, 0.15)]
    lumps = [(24, 25, 6.0), (18.5, 27, 4.5), (29.5, 27, 4.5), (21, 21, 4.2), (27.5, 21.5, 4.0)]
    grow = [0.55, 0.85, 1.0, 0.95, 0.75, 0.45][frame]
    spread = 0.7 + 0.5 * t
    for x, y, r in lumps:
        x, y = 24 + (x - 24) * spread, 25 + (y - 25) * spread - 4 * t
        r *= grow
        if r < 1.0:
            continue
        shade = mix(dust[0], CAVE[2], 0.3 * t)
        s.paint(circle(x, y, r) <= 0, shade)
        s.paint(circle(x - r * 0.2, y - r * 0.25, r * 0.7) <= 0, mix(dust[1], CAVE[2], 0.3 * t))
        s.paint(circle(x - r * 0.4, y - r * 0.45, r * 0.3) <= 0, mix(dust[2], CAVE[2], 0.3 * t))
    # Clods: chunky, lit from the top left, flung out and falling.
    rng = np.random.default_rng(314)
    for i in range(9):
        a = rng.uniform(-math.pi * 0.95, -math.pi * 0.05) if i < 6 else rng.uniform(0, 2 * math.pi)
        speed = rng.uniform(16, 30)
        x = 24 + math.cos(a) * speed * t
        y = 25 + math.sin(a) * speed * t + 30 * t * t
        size = rng.uniform(2.2, 3.8) * (1 - 0.3 * t)
        spin = rng.uniform(0, 2 * math.pi) + t * rng.uniform(-5, 5)
        if not (-3 < x < 51 and -3 < y < 51):
            continue
        pts = [(x + math.cos(spin + k * 1.7 + 0.3 * (k % 2)) * size * (1.15 if k % 2 else 0.85),
                y + math.sin(spin + k * 1.7 + 0.3 * (k % 2)) * size * (1.15 if k % 2 else 0.85)) for k in range(4)]
        s.fill(poly(pts), DIRT[2], dark(DIRT[0]), 0.8)
        s.paint(circle(x - size * 0.3, y - size * 0.3, size * 0.35) <= 0, DIRT[4])
    # Grit: a few single grains sprayed further.
    for i in range(4):
        a = rng.uniform(-math.pi, 0)
        speed = rng.uniform(22, 40)
        x = 24 + math.cos(a) * speed * t
        y = 25 + math.sin(a) * speed * t + 36 * t * t
        if 0 < x < 48 and 0 < y < 48 and frame < frames - 1:
            s.paint((np.floor(X) == math.floor(x)) & (np.floor(Y) == math.floor(y)), DIRT[0 if i % 2 else 3])
    return s


def poof(frame, frames=6):
    """A puff of cloud where a buddy was struck: it bursts out round a flash, little
    stars spin away, and it thins out to wisps."""
    s = Sprite()
    t = frame / (frames - 1)
    cloud = ramp((226, 222, 240), 0.12)
    puffs = [(24, 22, 9), (14, 27, 7), (34, 27, 7), (18, 34, 7), (30, 34, 7), (17, 17, 6), (31, 17, 6)]
    grow = 0.45 + 0.75 * min(1.0, t * 2.5)
    shrink = 1.0 if t < 0.5 else 1 - (t - 0.5) * 1.6
    for x, y, r in puffs:
        x, y = 24 + (x - 24) * (0.6 + t * 0.7), 26 + (y - 26) * (0.6 + t * 0.7) - t * 5
        r *= grow * shrink
        if r < 1.2:
            continue
        s.paint(circle(x, y, r) <= 0, mix(cloud[1], SMOKE[1], t * 0.7))
        s.paint(circle(x - r * 0.2, y - r * 0.25, r * 0.72) <= 0, mix(cloud[3], SMOKE[2], t * 0.7))
        s.paint(circle(x - r * 0.4, y - r * 0.45, r * 0.3) <= 0, mix(WHITE, SMOKE[3], t * 0.7))
    if frame <= 1:
        s.paint(circle(24, 26, 7 - frame * 3) <= 0, (255, 255, 236))
    if 1 <= frame <= 4:
        for i in range(5):
            a = i * 2 * math.pi / 5 + t * 2.0 - math.pi / 2
            dist = 10 + t * 13
            s.sparkle(24 + math.cos(a) * dist, 26 + math.sin(a) * dist, 4.5 * (1.15 - t * 0.6),
                      (255, 240, 140) if i % 2 == 0 else WHITE)
    return s.outline(dark(SMOKE[0]), 1.0) if frame < frames - 1 else s


def shatter(frame, frames=6):
    """A diamond smashed by a boulder: a flash, sharp shards flying out and falling,
    spinning, and glittering dust."""
    s = Sprite()
    t = frame / (frames - 1)
    tones = ramp((150, 214, 252), 0.22, 0.03)
    if frame <= 1:
        s.paint(circle(24, 28, 12 - frame * 6) <= 0, (236, 250, 255))
    rng = np.random.default_rng(83)
    for i in range(12):
        a = i * 2 * math.pi / 12 + rng.uniform(-0.2, 0.2)
        speed = rng.uniform(16, 26)
        x = 24 + math.cos(a) * (5 + speed * t)
        y = 26 + math.sin(a) * (5 + speed * t) - 10 * t + 30 * t * t  # thrown out, then falling
        size = rng.uniform(4.2, 6.4) * (1 - t * 0.5)
        spin = rng.uniform(0, 2 * math.pi) + t * rng.uniform(-6, 6)
        if size < 0.8 or not -4 < y < 52:
            continue
        pts = [(x + math.cos(spin + k * 2.2) * size * (1.4 if k == 0 else 0.8),
                y + math.sin(spin + k * 2.2) * size * (1.4 if k == 0 else 0.8)) for k in range(3)]
        s.fill(poly(pts), tones[3 if i % 3 else 4], dark(tones[0]), 0.7)
    for i in range(5):
        if frame >= 1:
            a = i * 2 * math.pi / 5 + 0.6
            d = 6 + t * 14
            s.sparkle(24 + math.cos(a) * d, 26 + math.sin(a) * d, 3.6 * (1.1 - t), WHITE)
    return s




OPAL_FRAMES = 32  # over four rows
# The colours that run through a star opal, in a ring: the last leads back to the first.
OPAL_FIRE = [(58, 96, 250), (40, 214, 236), (70, 240, 170), (120, 120, 255), (255, 96, 190), (255, 178, 110), (170, 70, 240)]


def opal_frame(frame):
    """The star opal with its colours on the move, the way a real one shimmers when it's
    turned: bands of colour drift through the stone and change into one another. Its
    shape, its star, its shine and its outline stay as they are.

    Everything here depends on the frame only through a full turn of a circle (or of the
    ring of colours), so the last frame leads into the first without a jump."""
    path = os.path.join(ART, "tiles", "136-star-opal.png")
    still = read_png(path) if os.path.exists(path) else star_opal().pixels()
    rgb = still[..., :3].astype(float)
    turn = frame / OPAL_FRAMES
    y, x = np.mgrid[0:SIZE, 0:SIZE] + 0.5
    u, v = (x - 24) / 20, (y - 25) / 18
    # Where in the ring each spot is: slanting bands, bent into patches that sway.
    a = 2 * math.pi * turn
    ring = 0.42 * u + 0.30 * v + 0.13 * np.sin(4.1 * u - 2.3 * v + 1.0 + np.sin(a)) \
        + 0.13 * np.sin(2.7 * u + 4.7 * v + 2.0 + np.cos(a)) + turn
    at = (ring % 1.0) * len(OPAL_FIRE)
    low = at.astype(int) % len(OPAL_FIRE)
    part = (at - np.floor(at))[..., None]
    part = part * part * (3 - 2 * part)
    fire = np.array(OPAL_FIRE, float)
    color = fire[low] * (1 - part) + fire[(low + 1) % len(OPAL_FIRE)] * part
    # As light and dark as the stone is there, so it stays round.
    top, bottom = rgb.max(axis=2), rgb.min(axis=2)
    color = color * np.clip(top / 235, 0, 1)[..., None]
    # White (the star, the shine) and the dark outline keep their own colour.
    strength = 0.72 * np.clip((205 - bottom) / 70, 0, 1) * np.clip((top - 105) / 70, 0, 1)
    rgb = rgb * (1 - strength[..., None]) + color * strength[..., None]
    return PixelSprite(rgb, still[..., 3] / 255)


def animation_sprites():
    """The rows of animations.png, padded to ANIM_COLUMNS."""
    rows = [[twinkle(f) for f in range(4)],
            [sprinkle(f) for f in range(SPRINKLE_FRAMES)],
            [lava_frame(f) for f in range(LAVA_FRAMES)],                         # 2: lava, cell 0 of 4 x 4
            [prism_wall(True, f) for f in range(PRISM_FRAMES)],
            [lift_frame(f) for f in range(4)],
            [bomb_frame(f) for f in range(4)],
            [checkpoint_frame(f) for f in range(4)],
            *[[dirt_crumble(f, d) for f in range(CRUMBLE_FRAMES)]                   # 7..10: dug dirt,
              for d in range(4)],                                                  # up, right, down, left
            [burst(f) for f in range(5)],                                          # 11: picked up
            # 12: drop landing, 13: goo swallowing; lighter than what they land in, so they show
            [moss_splash(f) for f in range(SPLASH_FRAMES)],
            [lava_splash(f) for f in range(SPLASH_FRAMES)],
            [drop_frame(f, True) for f in range(4)] + [drop_frame(f, False) for f in range(4)],  # 14: drops
            [rubble(f, STONE, mix(STONE[3], WHITE, 0.2), 67) for f in range(6)],  # 15: rubble
            [harden(f) for f in range(5)],                                         # 16: moss hardening
            [rubble(f, DIRT, mix(DIRT[4], SAND[2], 0.4), 71, fade_to=DIRT[2]) for f in range(6)],  # 17: sand thrown up
            [sand_ripple(f) for f in range(4)],                                   # 18: sand rippling
            [explosion_frame(f) for f in range(EXPLOSION_FRAMES)],                # 19: explosion
            [poof(f) for f in range(6)],                                          # 20: a buddy struck
            [shatter(f) for f in range(6)],                                       # 21: a diamond smashed
            [moss_creep(f) for f in range(CREEP_FRAMES)],                         # 22: moss about to take a cell
            [dirt_burst(f) for f in range(CRUMBLE_FRAMES)],                       # 23: dirt dug out reaching in
            [dirt_puff(f) for f in range(DIRT_PUFF_FRAMES)],                      # 24: a puff of dirt
            [moss_grow(f) for f in range(MOSS_GROW_FRAMES)],                      # 25: moss taking a cell
            *[[lava_frame(f, c) for f in range(LAVA_FRAMES)] for c in range(1, 4)],                    # 26..28: cells 1..3
            *[[lava_surface(f, c) for f in range(LAVA_FRAMES)] for c in range(2)],                      # 29, 30
            *[[lava_bubble(f, k) for f in range(LAVA_FRAMES)] for k in range(2)],                       # 31, 32
            *[[lava_frame(f, c) for f in range(LAVA_FRAMES)] for c in range(4, LAVA_CELLS ** 2)],        # 33..44: cells 4..15
            *[[opal_frame(r * ANIM_COLUMNS + f) for f in range(ANIM_COLUMNS)] for r in range(OPAL_FRAMES // ANIM_COLUMNS)]]  # 45..48
    return [sprite for row in rows for sprite in row + [Sprite()] * (ANIM_COLUMNS - len(row))]


ENEMY_FRAMES = 4
ENEMY_COLUMNS = 8


def enemy_sprites():
    """The enemy sheet, assets/graphics/enemies.png: one row per enemy, in the order of
    the enemy tile types (Termite, Flutter, Glimmerbug, Nibbler). Same layout as the
    constants in src/game/enemyanim.h:
      Termite:    0..3 standing, antennae wiggling; 4..7 walking
      Flutter:    0..3 wings beating
      Glimmerbug: 0..3 standing, twinkling; 4..7 walking, twinkling
      Nibbler:    0..3 chomping"""
    rows = [[termite(f) for f in range(ENEMY_FRAMES)] + [termite(f, True) for f in range(ENEMY_FRAMES)],
            [flutter(f) for f in range(ENEMY_FRAMES)],
            [glimmerbug(f) for f in range(ENEMY_FRAMES)] + [glimmerbug(f, True) for f in range(ENEMY_FRAMES)],
            [nibbler(f) for f in range(ENEMY_FRAMES)]]
    return [sprite for row in rows for sprite in row + [Sprite()] * (ENEMY_COLUMNS - len(row))]


def main():
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    folder = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "assets", "graphics")
    os.makedirs(folder, exist_ok=True)
    for name, sprites, columns in (("tiles.png", all_sprites(), COLUMNS),
                                   ("players.png", player_sprites(), PLAYER_FRAMES),
                                   ("enemies.png", enemy_sprites(), ENEMY_COLUMNS),
                                   ("animations.png", animation_sprites(), ANIM_COLUMNS)):
        sheet = build_sheet(sprites, columns)
        pasted = paste_art(sheet, name[:-4], columns)
        if name == "tiles.png":
            crown_dwarfs(sheet)
        out = os.path.join(folder, name)
        write_png(out, sheet)
        print(f"wrote {out} ({sheet.shape[1]}x{sheet.shape[0]}" + (f", {pasted} cells from tools/art)" if pasted else ")"))


if __name__ == "__main__":
    main()
