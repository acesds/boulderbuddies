"""Checks a redrawn player sheet before it goes into the game, scales it to size and
puts it together from single rows.

The game cuts assets/graphics/players.png into a 16 x 6 grid of 48 x 48 cells (see
src/game/playeranim.h): rows Franka front, back, side, Tilda front, back, side;
columns stand, walk 1-4, push 1-2, reach, crouch, strain, idle 1-4, struck, ta-da.
A sheet drawn elsewhere (by hand, or by an image generator) easily breaks that:
the wrong size, a background, a pose spilling into the next cell, feet that
don't stand on the same line from frame to frame. This finds such things.

    python tools/check_player_sheet.py check NEW.png [--reference players.png] [--contact OUT.png]
    python tools/check_player_sheet.py fit NEW.png OUT.png
    python tools/check_player_sheet.py assemble OUT.png ROW0.png ROW1.png ... ROW5.png
    python tools/check_player_sheet.py extract OUT.png DRAWING.png [MORE.png ...] [--picks LIST.txt] [--boxes PICTURE.png]

check   reports the size and grid, background, cells that spill over their edges or
        are empty, and per row the ground line (lowest opaque pixel) and height of
        every cell, flagging the ones that stray. With --reference it does the same
        for the current sheet, to compare. With --contact it writes the current and
        the new sheet side by side, row by row, at 2x on a checkerboard.
fit     scales a sheet of any size that keeps the 16 x 6 grid (e.g. 2048 x 768) to
        768 x 288, averaging with premultiplied alpha so edges don't get dark fringes,
        and cleans up the alpha: a faint haze (a generator's soft glow) goes, and
        nearly opaque pixels become fully opaque.
assemble  puts six row strips (each 16 cells wide, any size) together into one
        768 x 288 sheet, top to bottom.
extract builds the sheet from loose drawings: separate figures on a transparent
        background, any size and spacing. A figure is a blob of opaque pixels (small
        loose bits join the nearest one); figures are numbered ROW.NUMBER, rows top
        to bottom, left to right within a row. --boxes draws them so numbered.
        --picks names a pick list saying which figure goes into which cell (see
        tools/player_picks_example.txt), from any of the drawings, mirrored if need
        be; without one, the first drawing must hold exactly the poses the game shows
        in EXTRACT_ORDER's order (13 front, 7 back, 10 side). Each row is scaled so
        its standing pose is STAND_HEIGHT tall (Franka taller than Tilda), every
        figure stands on the bottom row of its cell, centred, and cells left out
        repeat the standing pose.

Needs Pillow (pip install pillow) and numpy.
"""

import argparse
import sys

import numpy as np
from PIL import Image

COLUMNS, ROWS = 16, 6
CELL = 48
ROW_NAMES = ["Franka front", "Franka back", "Franka side", "Tilda front", "Tilda back", "Tilda side"]
COLUMN_NAMES = ["stand", "walk1", "walk2", "walk3", "walk4", "push1", "push2", "reach", "crouch", "strain",
                "idle1", "idle2", "idle3", "idle4", "struck", "ta-da"]

# The cells the game shows, per view (row % 3): the rest just repeat the standing pose.
SHOWN = {
    0: set(range(16)) - {5, 6, 9},           # front
    1: set(range(10)) - {5, 6, 9},           # back
    2: set(range(10)),                       # side
}

OPAQUE = 128      # alpha from which a pixel counts as part of the character
GROUND_SLACK = 1  # pixels the ground line may stray among the poses that stand
HEIGHT_SLACK = 3  # pixels a standing or walking pose's height may stray from standing

# Poses whose feet aren't on the usual ground line, or whose height differs on
# purpose: crouching, jumping in shock, bouncing on her toes.
OFF_GROUND = {8, 14}
OFF_HEIGHT = {7, 8, 9, 10, 11, 12, 13, 14, 15}


def load(path):
    image = Image.open(path)
    if image.mode != "RGBA":
        print(f"{path}: mode {image.mode}, not RGBA: no transparency"
              if "A" not in image.mode and "transparency" not in image.info else f"{path}: mode {image.mode}")
        image = image.convert("RGBA")
    return image


# fit's alpha clean-up: below HAZE it's see-through, from SOLID on it's opaque.
HAZE = 16
SOLID = 240


def clean(image):
    a = np.asarray(image).copy()
    alpha = a[..., 3]
    alpha[alpha < HAZE] = 0
    alpha[alpha >= SOLID] = 255
    a[alpha == 0] = 0
    return Image.fromarray(a, "RGBA")


def fit(image, width=COLUMNS * CELL, height=ROWS * CELL):
    if image.size == (width, height):
        return image
    # Premultiplied, so fully transparent pixels (whatever colour they hold) don't
    # bleed into the edges.
    return image.convert("RGBa").resize((width, height), Image.Resampling.BOX).convert("RGBA")


def cells(sheet):
    a = np.asarray(sheet)
    return [[a[r * CELL:(r + 1) * CELL, c * CELL:(c + 1) * CELL] for c in range(COLUMNS)] for r in range(ROWS)]


def measure(cell):
    """Bounding box of the opaque part: (top, bottom, left, right), or None if empty."""
    solid = cell[..., 3] >= OPAQUE
    if not solid.any():
        return None
    ys = np.where(solid.any(axis=1))[0]
    xs = np.where(solid.any(axis=0))[0]
    return int(ys[0]), int(ys[-1]), int(xs[0]), int(xs[-1])


def report(name, image):
    problems = 0
    w, h = image.size
    print(f"== {name}: {w} x {h}")
    if w * ROWS != h * COLUMNS or w % COLUMNS or h % ROWS:
        print(f"   PROBLEM: not a {COLUMNS} x {ROWS} grid of square cells")
        return 1
    if (w, h) != (COLUMNS * CELL, ROWS * CELL):
        scale = w / (COLUMNS * CELL)
        print(f"   cells are {w // COLUMNS} px: {scale:g}x the game's {CELL}; checked scaled to {CELL} px "
              f"(use 'fit' to make the file the game loads)")
    sheet = fit(image)
    a = np.asarray(sheet)

    # Background: the game draws the sheet over the cave, so all of it but the
    # characters must be see-through.
    alpha = a[..., 3]
    clear = (alpha == 0).mean()
    # Faint pixels more than 2 px from anything solid: not the soft edge of a
    # figure, but a glow or shadow round it.
    near = alpha >= 40
    for _ in range(2):
        grown = near.copy()
        grown[1:] |= near[:-1]
        grown[:-1] |= near[1:]
        grown[:, 1:] |= near[:, :-1]
        grown[:, :-1] |= near[:, 1:]
        near = grown
    haze = ((alpha > 0) & (alpha < 40) & ~near).mean()
    print(f"   transparent: {clear:.0%} of the sheet; faint haze away from the figures: {haze:.1%}")
    if clear < 0.3:
        print("   PROBLEM: hardly any transparency: a background was painted in?")
        problems += 1
    if haze > 0.02:
        print("   PROBLEM: a faint see-through haze over much of the sheet (a soft shadow or glow?)")
        problems += 1

    grid = cells(sheet)
    for r in range(ROWS):
        shown = SHOWN[r % 3]
        boxes = [measure(grid[r][c]) for c in range(COLUMNS)]
        line = []
        for c in range(COLUMNS):
            box = boxes[c]
            cell = grid[r][c]
            if box is None:
                line.append(f"{COLUMN_NAMES[c]}: EMPTY")
                if c in shown:
                    problems += 1
                continue
            top, bottom, left, right = box
            # Touching the cell's edge is fine (the feet stand on its bottom row, a
            # ponytail may reach its top); carrying on sideways into the next cell
            # isn't.
            spill = ""
            if c + 1 < COLUMNS and ((cell[:, -1, 3] >= OPAQUE) & (grid[r][c + 1][:, 0, 3] >= OPAQUE)).any():
                spill = " SPILLS RIGHT"
            if c > 0 and ((cell[:, 0, 3] >= OPAQUE) & (grid[r][c - 1][:, -1, 3] >= OPAQUE)).any():
                spill += " SPILLS LEFT"
            if spill and c in shown:
                problems += 1
            line.append(f"{COLUMN_NAMES[c]}: feet {bottom} h {bottom - top + 1}{spill}")
        print(f"   {ROW_NAMES[r]}:")
        for i in range(0, COLUMNS, 4):
            print("      " + " | ".join(line[i:i + 4]))

        stand = boxes[0]
        if stand is None:
            continue
        ground = stand[1]
        height = stand[1] - stand[0] + 1
        for c in sorted(shown - {0}):
            box = boxes[c]
            if box is None:
                continue
            if c not in OFF_GROUND and abs(box[1] - ground) > GROUND_SLACK:
                print(f"      PROBLEM: {COLUMN_NAMES[c]}'s feet are at {box[1]}, standing's at {ground}")
                problems += 1
            if c not in OFF_HEIGHT and abs((box[1] - box[0] + 1) - height) > HEIGHT_SLACK:
                print(f"      PROBLEM: {COLUMN_NAMES[c]} is {box[1] - box[0] + 1} px tall, standing {height}")
                problems += 1
    # Each buddy stands on the same line in all three views, or turning makes them hop.
    for first in (0, 3):
        feet = [measure(grid[r][0]) for r in range(first, first + 3)]
        if all(feet):
            lines = [b[1] for b in feet]
            if max(lines) - min(lines) > GROUND_SLACK:
                print(f"   PROBLEM: {ROW_NAMES[first].split()[0]} stands at {lines[0]} (front), {lines[1]} (back), "
                      f"{lines[2]} (side): she'd hop when turning")
                problems += 1
    # Franka is the taller one.
    heights = [measure(grid[r][0]) for r in (0, 3)]
    if all(heights):
        franka, tilda = (b[1] - b[0] + 1 for b in heights)
        print(f"   standing, front: Franka {franka} px, Tilda {tilda} px")
        if franka <= tilda:
            print("   PROBLEM: Franka should be taller than Tilda")
            problems += 1
    print(f"   {problems} problem(s)" if problems else "   no problems found")
    return problems


def contact(reference, new, path, zoom=2):
    """Current and new rows interleaved, on a checkerboard so transparency shows."""
    ref, nw = np.asarray(fit(reference)), np.asarray(fit(new))
    w, h = COLUMNS * CELL, ROWS * CELL
    gap = 4
    out_h = (2 * h + ROWS * gap)
    yy, xx = np.mgrid[0:out_h, 0:w]
    board = np.where(((yy // 8) + (xx // 8)) % 2, 70, 100).astype(float)
    out = np.dstack([board, board, board + 20])
    y = 0
    for r in range(ROWS):
        for src in (ref, nw):
            strip = src[r * CELL:(r + 1) * CELL].astype(float)
            a = strip[..., 3:4] / 255
            out[y:y + CELL] = out[y:y + CELL] * (1 - a) + strip[..., :3] * a
            y += CELL
        out[y:y + gap] = (255, 0, 255)
        y += gap
    # Cell edges, faintly.
    for c in range(1, COLUMNS):
        out[:, c * CELL] = out[:, c * CELL] * 0.6 + np.array([255, 0, 255]) * 0.4
    image = Image.fromarray(out.clip(0, 255).astype(np.uint8))
    image.resize((w * zoom, out_h * zoom), Image.Resampling.NEAREST).save(path)
    print(f"wrote {path}: current and new, row by row")


# extract: which of the game's columns each row of a loose drawing holds, in order.
FRONT_POSES = [0, 1, 2, 3, 4, 7, 8, 10, 11, 12, 13, 14, 15]
BACK_POSES = [0, 1, 2, 3, 4, 7, 8]
SIDE_POSES = list(range(10))
EXTRACT_ORDER = [FRONT_POSES, BACK_POSES, SIDE_POSES] * 2
# Standing, top of the hair to the soles, in the game's 48 px cells: Franka is
# clearly taller than Tilda.
STAND_HEIGHT = [46, 46, 46, 40, 40, 40]


def runs(filled, min_gap, min_size):
    """The (start, end) spans of True in filled, merging gaps shorter than min_gap
    and dropping spans shorter than min_size (specks)."""
    spans = []
    start = None
    for i, value in enumerate(filled):
        if value and start is None:
            start = i
        elif not value and start is not None:
            spans.append([start, i])
            start = None
    if start is not None:
        spans.append([start, len(filled)])
    merged = []
    for span in spans:
        if merged and span[0] - merged[-1][1] < min_gap:
            merged[-1][1] = span[1]
        else:
            merged.append(span)
    return [(a, b) for a, b in merged if b - a >= min_size]


class Figure:
    """One figure found in a loose drawing: its own pixels, cropped, and where it was."""

    def __init__(self, image, box):
        self.image = image
        self.box = box  # (left, top, right, bottom) in the drawing


def label(mask):
    """Connected areas of mask (4-neighbours): a label per pixel (0: none) and the count."""
    labels = np.zeros(mask.shape, np.int32)
    count = 0
    h, w = mask.shape
    for y0, x0 in zip(*np.nonzero(mask)):
        if labels[y0, x0]:
            continue
        count += 1
        labels[y0, x0] = count
        stack = [(y0, x0)]
        while stack:
            y, x = stack.pop()
            for ny, nx in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
                if 0 <= ny < h and 0 <= nx < w and mask[ny, nx] and not labels[ny, nx]:
                    labels[ny, nx] = count
                    stack.append((ny, nx))
    return labels, count


def figures(image):
    """The figures of a loose drawing, row by row (top to bottom), each row left to
    right. A figure is a blob of opaque pixels; small loose bits (a drop of sweat,
    a sparkle) join the nearest figure."""
    a = np.asarray(image)
    # Found on a smaller copy (quicker), grown a little so a figure's own edge
    # pixels and nearby bits belong to it.
    step = max(1, round(max(image.size) / 600))
    small = a[::step, ::step, 3] >= OPAQUE
    grown = small.copy()
    grown[1:] |= small[:-1]
    grown[:-1] |= small[1:]
    grown[:, 1:] |= small[:, :-1]
    grown[:, :-1] |= small[:, 1:]
    labels, count = label(grown)
    if count == 0:
        return []
    sizes = np.bincount(labels.ravel(), minlength=count + 1)
    big = [i for i in range(1, count + 1) if sizes[i] >= 0.05 * np.median(sizes[1:])]
    big = [i for i in big if sizes[i] >= 0.15 * max(sizes[j] for j in big)]
    boxes = {}
    for i in range(1, count + 1):
        ys, xs = np.nonzero(labels == i)
        boxes[i] = (xs.min(), ys.min(), xs.max() + 1, ys.max() + 1)
    owner = {i: i for i in big}
    for i in range(1, count + 1):
        if i in owner:
            continue
        l, t, r, b = boxes[i]
        cx, cy = (l + r) / 2, (t + b) / 2

        def distance(j):
            bl, bt, br, bb = boxes[j]
            return max(bl - cx, 0, cx - br) + max(bt - cy, 0, cy - bb)

        owner[i] = min(big, key=distance)
    merged = np.zeros_like(labels)
    for i, j in owner.items():
        merged[labels == i] = j
    full = np.repeat(np.repeat(merged, step, axis=0), step, axis=1)[:a.shape[0], :a.shape[1]]

    found = []
    for j in big:
        ys, xs = np.nonzero(full == j)
        mine = full == j
        piece = a.copy()
        piece[~mine] = 0
        l, t, r, b = xs.min(), ys.min(), xs.max() + 1, ys.max() + 1
        # Trim to what's really there (the grown edge holds no pixels).
        solid = piece[t:b, l:r, 3] > 0
        ys2, xs2 = np.nonzero(solid)
        l, t, r, b = l + xs2.min(), t + ys2.min(), l + xs2.max() + 1, t + ys2.max() + 1
        found.append(Figure(Image.fromarray(piece[t:b, l:r], "RGBA"), (l, t, r, b)))

    # Figures that touch (one row's feet on the next row's hair, a hand reaching into
    # the next pose) come out as one blob, far taller or wider than the rest: split
    # them where they're thinnest.
    found = split_merged(found)

    # Rows: figures whose vertical spans overlap belong together.
    found.sort(key=lambda f: (f.box[1] + f.box[3]) / 2)
    rows = []
    for figure in found:
        middle = (figure.box[1] + figure.box[3]) / 2
        if rows and middle < max(f.box[3] for f in rows[-1]):
            rows[-1].append(figure)
        else:
            rows.append([figure])
    for row in rows:
        row.sort(key=lambda f: (f.box[0] + f.box[2]) / 2)
    return rows


def split_merged(found):
    heights = sorted(f.box[3] - f.box[1] for f in found)
    widths = sorted(f.box[2] - f.box[0] for f in found)
    height, width = heights[len(heights) // 2], widths[len(widths) // 2]
    result = []
    work = list(found)
    while work:
        figure = work.pop()
        a = np.asarray(figure.image)
        h, w = a.shape[:2]
        solid = a[..., 3] >= OPAQUE
        if h > 1.6 * height:
            axis = 0  # two figures stacked: cut across
        elif w > 1.6 * width:
            axis = 1  # side by side: cut down
        else:
            result.append(figure)
            continue
        # The thinnest line in the middle part of the blob.
        counts = solid.sum(axis=1 - axis)
        size = counts.size
        lo, hi = int(size * 0.3), int(size * 0.7)
        cut = lo + int(np.argmin(counts[lo:hi]))
        l, t, r, b = figure.box
        for part, offset in ((a[:cut] if axis == 0 else a[:, :cut], 0), (a[cut:] if axis == 0 else a[:, cut:], cut)):
            ys, xs = np.nonzero(part[..., 3] > 0)
            if ys.size == 0:
                continue
            piece = part[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
            if axis == 0:
                box = (l + xs.min(), t + offset + ys.min(), l + xs.max() + 1, t + offset + ys.max() + 1)
            else:
                box = (l + offset + xs.min(), t + ys.min(), l + offset + xs.max() + 1, t + ys.max() + 1)
            work.append(Figure(Image.fromarray(np.ascontiguousarray(piece), "RGBA"), box))
    return result


def boxes_picture(image, rows, path):
    """The drawing with every figure boxed and numbered ROW.NUMBER, for a pick list."""
    from PIL import ImageDraw, ImageFont
    a = np.asarray(image).astype(float)
    yy, xx = np.mgrid[0:a.shape[0], 0:a.shape[1]]
    board = np.where(((yy // 16) + (xx // 16)) % 2, 70, 100)[..., None] * np.ones(3)
    alpha = a[..., 3:4] / 255
    picture = Image.fromarray((board * (1 - alpha) + a[..., :3] * alpha).astype(np.uint8))
    draw = ImageDraw.Draw(picture)
    try:
        font = ImageFont.load_default(size=max(14, image.height // 45))
    except TypeError:
        font = ImageFont.load_default()
    for r, row in enumerate(rows):
        for n, figure in enumerate(row):
            draw.rectangle(figure.box, outline=(255, 0, 255), width=3)
            draw.text((figure.box[0] + 4, figure.box[1] + 2), f"{r}.{n}", fill=(255, 255, 0), font=font,
                      stroke_width=3, stroke_fill=(0, 0, 0))
    picture.save(path)
    print(f"wrote {path}: the figures, numbered ROW.NUMBER")


def place(figure, scale):
    """figure scaled by scale (smaller if it wouldn't fit), standing on the bottom
    row of a 48 x 48 cell, centred."""
    w, h = figure.size
    scale = min(scale, CELL / h, CELL / w)
    size = (max(1, round(w * scale)), max(1, round(h * scale)))
    small = clean(figure.convert("RGBa").resize(size, Image.Resampling.BOX).convert("RGBA"))
    cell = Image.new("RGBA", (CELL, CELL))
    cell.paste(small, ((CELL - size[0]) // 2, CELL - size[1]), small)
    return cell


def parse_figure(text, where):
    """'0.1' or '2:0.1' as (drawing, figure row, figure number)."""
    drawing = 1
    if ":" in text:
        drawing, text = text.split(":", 1)
        drawing = int(drawing)
    try:
        figure_row, figure_number = (int(v) for v in text.split("."))
    except ValueError:
        raise ValueError(f"{where}: expected a figure like 0.1 or 2:0.1, not '{text}'") from None
    return drawing, figure_row, figure_number


def read_picks(path):
    """A pick list: for each row of the game's sheet, which figure goes into which
    cell, {(row, column): (drawing, figure row, figure number, flip)}, and how the
    other drawings' sizes match the first's, {drawing: (figure, figure in another
    drawing)}. See tools/player_picks_example.txt for the format."""
    picks = {}
    matches = {}
    row = None
    drawing_section = None
    for number, line in enumerate(open(path, encoding="utf-8"), 1):
        line = line.split("#")[0].strip()
        if not line:
            continue
        where = f"{path}({number})"
        if line.startswith("[") and line.endswith("]"):
            name = line[1:-1].strip().lower()
            if name.startswith("drawing "):
                drawing_section = int(name.split()[1])
                row = None
                continue
            drawing_section = None
            names = [n.lower() for n in ROW_NAMES]
            if name not in names:
                raise ValueError(f"{where}: unknown row '{name}': one of {', '.join(names)}")
            row = names.index(name)
            continue
        if drawing_section is not None:
            key, _, value = (part.strip() for part in line.partition("="))
            refs = value.split()
            if key != "match" or len(refs) != 2:
                raise ValueError(f"{where}: expected 'match = FIGURE OTHER', e.g. 'match = 3.1 1:2.0'")
            mine = parse_figure(refs[0], where)
            matches[drawing_section] = ((drawing_section,) + mine[1:], parse_figure(refs[1], where))
            continue
        if row is None:
            raise ValueError(f"{where}: a [row] line must come first")
        if "=" not in line:
            raise ValueError(f"{where}: expected 'pose = figure', e.g. 'walk1 = 0.1'")
        pose, figure = (part.strip() for part in line.split("=", 1))
        if pose not in COLUMN_NAMES:
            raise ValueError(f"{where}: unknown pose '{pose}': one of {', '.join(COLUMN_NAMES)}")
        words = figure.split()
        flip = len(words) == 2 and words[1] == "flip"
        if not words or len(words) > 2 or (len(words) == 2 and not flip):
            raise ValueError(f"{where}: expected a figure like 0.1, 2:0.1 or 0.1 flip")
        picks[(row, COLUMN_NAMES.index(pose))] = parse_figure(words[0], where) + (flip,)
    return picks, matches


def solid_height(image):
    rows = np.nonzero((np.asarray(image)[..., 3] >= OPAQUE).any(axis=1))[0]
    return rows[-1] - rows[0] + 1


def extract(drawings, picks, matches=None):
    """The sheet built from the figures of the drawings: by picks, or (without) the
    first drawing's figures in EXTRACT_ORDER. matches says how big each other
    drawing is drawn compared with the first."""
    found = [figures(image) for image in drawings]
    for d, rows in enumerate(found, 1):
        print(f"drawing {d}: {len(rows)} row(s) of figures: {', '.join(str(len(row)) for row in rows)}")
    if picks is None:
        rows = found[0]
        if len(rows) != ROWS:
            print(f"PROBLEM: expected {ROWS} rows; write a pick list (see --boxes)")
            return None
        bad = [r for r in range(ROWS) if len(rows[r]) != len(EXTRACT_ORDER[r])]
        for r in bad:
            print(f"PROBLEM: {ROW_NAMES[r]} has {len(rows[r])} figures, expected {len(EXTRACT_ORDER[r])}")
        if bad:
            print("write a pick list (see --boxes) to say which figure goes where")
            return None
        picks = {(r, column): (1, r, n, False) for r in range(ROWS) for n, column in enumerate(EXTRACT_ORDER[r])}

    def get(drawing, figure_row, figure_number):
        try:
            return found[drawing - 1][figure_row][figure_number].image
        except IndexError:
            raise ValueError(f"there's no figure {drawing}:{figure_row}.{figure_number}") from None

    # How much bigger each drawing is drawn than the first.
    size = {1: 1.0}
    for drawing, (mine, other) in (matches or {}).items():
        if other[0] not in size:
            raise ValueError(f"drawing {drawing} is matched to drawing {other[0]}, which isn't matched to drawing 1")
        size[drawing] = solid_height(get(*mine)) / solid_height(get(*other)) * size[other[0]]
        print(f"drawing {drawing} is drawn {size[drawing]:.2f}x the size of drawing 1")
    for drawing, _, _, _ in picks.values():
        if drawing not in size:
            raise ValueError(f"figures from drawing {drawing} are picked, but it has no [drawing {drawing}] match")

    sheet = Image.new("RGBA", (COLUMNS * CELL, ROWS * CELL))
    for r in range(ROWS):
        if (r, 0) not in picks:
            print(f"PROBLEM: no standing pose for {ROW_NAMES[r]}: every row needs one")
            return None
        # The row's scale comes from its standing pose.
        # The row's scale comes from its standing pose (in drawing 1's size).
        stand = picks[(r, 0)]
        scale = STAND_HEIGHT[r] / solid_height(get(*stand[:3])) * size[stand[0]]
        cells = {}
        for column in range(COLUMNS):
            if (r, column) not in picks:
                continue
            drawing, figure_row, figure_number, flip = picks[(r, column)]
            cell = place(get(drawing, figure_row, figure_number), scale / size[drawing])
            if flip:
                cell = cell.transpose(Image.Transpose.FLIP_LEFT_RIGHT)
            cells[column] = cell
        missing = [COLUMN_NAMES[c] for c in sorted(SHOWN[r % 3]) if c not in cells]
        if missing:
            print(f"   {ROW_NAMES[r]}: no {', '.join(missing)}: standing instead")
        for column in range(COLUMNS):
            sheet.paste(cells.get(column, cells[0]), (column * CELL, r * CELL))
    return sheet


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    sub = parser.add_subparsers(dest="command", required=True)
    p = sub.add_parser("check")
    p.add_argument("sheet")
    p.add_argument("--reference")
    p.add_argument("--contact")
    p = sub.add_parser("fit")
    p.add_argument("sheet")
    p.add_argument("out")
    p = sub.add_parser("assemble")
    p.add_argument("out")
    p.add_argument("rows", nargs=ROWS)
    p = sub.add_parser("extract")
    p.add_argument("out")
    p.add_argument("drawings", nargs="+")
    p.add_argument("--picks")
    p.add_argument("--boxes", metavar="PICTURE.png")
    args = parser.parse_args()

    if args.command == "extract":
        drawings = [load(path) for path in args.drawings]
        if args.boxes:
            for d, image in enumerate(drawings, 1):
                path = args.boxes if len(drawings) == 1 else args.boxes.replace(".png", f"-{d}.png")
                boxes_picture(image, figures(image), path)
        try:
            picks, matches = read_picks(args.picks) if args.picks else (None, None)
            sheet = extract(drawings, picks, matches)
        except ValueError as error:
            print(f"PROBLEM: {error}")
            return 1
        if sheet is None:
            return 1
        sheet.save(args.out)
        print(f"wrote {args.out}")
        return 0

    if args.command == "check":
        new = load(args.sheet)
        problems = report(args.sheet, new)
        if args.reference:
            report(args.reference, load(args.reference))
        if args.contact:
            if not args.reference:
                parser.error("--contact needs --reference")
            contact(load(args.reference), new, args.contact)
        return 1 if problems else 0
    if args.command == "fit":
        clean(fit(load(args.sheet))).save(args.out)
        print(f"wrote {args.out}")
        return 0
    if args.command == "assemble":
        sheet = Image.new("RGBA", (COLUMNS * CELL, ROWS * CELL))
        for r, path in enumerate(args.rows):
            row = load(path)
            if row.size[0] != row.size[1] * COLUMNS:
                print(f"{path}: {row.size[0]} x {row.size[1]} is not a strip of {COLUMNS} square cells")
                return 1
            sheet.paste(clean(fit(row, COLUMNS * CELL, CELL)), (0, r * CELL))
        sheet.save(args.out)
        print(f"wrote {args.out}")
        return 0
    return 0


if __name__ == "__main__":
    sys.exit(main())
