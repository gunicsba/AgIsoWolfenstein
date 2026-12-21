"""Generates wolf.iop and src/ObjectIDs.hpp.

Usage: python pool/make_pool.py
       python pool/make_pool.py --preview out.iop --show 1005,1002
The preview starts with the given drawings in the view, nearest first, so vt-render can draw a scene.
"""
import argparse
import math
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NULL = 0xFFFF
MASK, VIEW_W, VIEW_H, KEY = 480, 480, 320, 60
CX, CY = VIEW_W / 2, VIEW_H / 2

WORKING_SET, DATA_MASK, KEY_MASK, KEY_MASK_ROWS, SCENE = 0, 100, 200, 220, 300
VAR_HEALTH, VAR_AMMO, VAR_ENEMIES, VAR_MINUTES, VAR_SECONDS, DATE = 400, 401, 402, 403, 404, 405
KEYS = [("KEY_FORWARD", "Fwd"), ("KEY_BACK", "Back"), ("KEY_LEFT", "Left"), ("KEY_RIGHT", "Right"),
        ("KEY_FIRE", "FIRE"), ("KEY_NEW_GAME", "New"), ("KEY_THEME", "Mode"), ("KEY_FIRE_2", "FIRE")] + [(None, "")] * 8
# The rows on a VT with two columns of soft keys. Blank rows go above the last one.
KEY_ROWS = [("KEY_LEFT", "KEY_RIGHT"), ("KEY_FORWARD", "KEY_BACK"), ("KEY_FIRE", "KEY_FIRE_2"), ("KEY_THEME", "KEY_NEW_GAME")]
MOST_KEY_ROWS = 8
AUX = [("AUX_MOVE", "Move", 3), ("AUX_TURN", "Turn", 3), ("AUX_FIRE", "FIRE", 2)]
# Execute Macro has one byte for the ID
MACRO_INIT, MACRO_FIRE, MACRO_THROW, MACRO_PICK_UP, MACRO_THROW_WRENCH, MACRO_HIT, MACRO_HIT_OFF = 1, 2, 3, 4, 5, 10, 14
FLASH, GAME_OVER, VICTORY, SNOWBALL, HIT = 500, 501, 502, 505, 510
WRENCH = 540
# Themes: 0 = Halloween, shooting at scarecrows, 1 = Christmas, throwing snowballs at a green grump,
# 2 = workshop, throwing wrenches at the service technician
SHOT_POINTER, WEAPON_POINTER, WEAPON, BACKGROUND_POINTER, BACKGROUND = 520, 521, 530, 524, 535
START_AMMO, MAX_AMMO = 60, 99
START_ENEMIES = 9  # On the default map
DATE_LENGTH = 16  # 2026-12-21 14:05

# The view is one of two frames, so that the other can be prepared unseen. A frame is a list of object pointers,
# the farthest first, and each points to a drawing: one wall or one enemy as seen from one place.
FRAME_POINTER, FRAME, POINTER_BASE, POINTER_STEP, POINTERS = 310, 311, 320, 40, 40
DRAWING_BASE = 1000
# Where the eye is: the step in cells to the right and ahead, how much of it is done, and degrees turned right.
# Each quarter turn has three directions, and the two slanted ones step like a knight in chess. The phases of a
# direction are: at rest, the views on the way of a step, and halfway to the next direction.
STEPS = ((0, 1), (1, 2), (2, 1))
DIRECTION_DEGREES = 30
PHASES = [phase for i, step in enumerate(STEPS) for phase in
          [(step, done, i * DIRECTION_DEGREES) for done in ((0, 1 / 3, 2 / 3) if i == 0 else (0, 1 / 4, 1 / 2, 3 / 4))] + [(step, 0, (i + 0.5) * DIRECTION_DEGREES)]]
SPRITE_SCALE = 1.07  # From one size of a sprite to the next
FAR = 6.8  # Walls that start farther away are not drawn
PICTURE_FAR = 5
NEAR = 0.15
EYE_BACK = 0.2  # The eye is this far behind the middle of the cell
FOCAL_X, FOCAL_Y = 252, 176  # The size of a cell at distance 1, in pixels


def cube(r, g, b):
    """Index of the 6x6x6 colour cube in the standard VT palette."""
    return 16 + 36 * r + 6 * g + b


class Pool:
    def __init__(self, theme):
        self.objects = {}
        self.next_id = 25000
        self.styles = {}
        self.shared = {}
        self.drawings = 0
        self.sprites = {}
        self.theme = theme

    def add(self, object_id, object_type, body):
        assert object_id not in self.objects, object_id
        self.objects[object_id] = struct.pack("<HB", object_id, object_type) + body
        return object_id

    def new_id(self):
        self.next_id += 1
        return self.next_id

    def share(self, object_type, body):
        """Adds an object, or returns the one that is the same."""
        key = (object_type, body)
        if key not in self.shared:
            self.shared[key] = self.add(self.new_id(), object_type, body)
        return self.shared[key]

    def style(self, colour):
        """Line and fill attributes that both use one colour."""
        if colour not in self.styles:
            line = self.add(self.new_id(), 24, struct.pack("<BBHB", colour, 1, 0xFFFF, 0))
            fill = self.add(self.new_id(), 25, struct.pack("<BBHB", 2, colour, NULL, 0))
            self.styles[colour] = (line, fill)
        return self.styles[colour]

    def font(self, colour, size):
        key = ("font", colour, size)
        if key not in self.styles:
            self.styles[key] = self.add(self.new_id(), 23, struct.pack("<BBBBB", colour, size, 0, 0, 0))
        return self.styles[key]

    def rectangle(self, x, y, w, h, colour):
        line, fill = self.style(colour)
        return (self.share(14, struct.pack("<HHHBHB", line, w, h, 0, fill, 0)), x, y)

    def polygon(self, points, colour, clip=True):
        """Returns a child entry, or None if nothing of it is in the view."""
        points = [(round(x), round(y)) for x, y in (clip_to_view(points) if clip else points)]
        points = [p for i, p in enumerate(points) if i == 0 or p != points[i - 1]]
        if not points:
            return None
        left, top = min(p[0] for p in points), min(p[1] for p in points)
        w, h = max(p[0] for p in points) - left, max(p[1] for p in points) - top
        if w == 0 or h == 0:
            return self.rectangle(left, top, w + 1, h + 1, colour)
        if len(points) == 4 and all(x in (left, left + w) and y in (top, top + h) for x, y in points):
            return self.rectangle(left, top, w + 1, h + 1, colour)
        line, fill = self.style(colour)
        body = struct.pack("<HHHHBBB", w + 1, h + 1, line, fill, 1, len(points), 0)
        for x, y in points:
            body += struct.pack("<HH", x - left, y - top)
        return (self.share(16, body), left, top)

    def text(self, x, y, w, h, value, font, justification=0):
        data = value.encode("latin-1")
        body = struct.pack("<HHBHBHBH", w, h, 0, font, 1, NULL, justification, len(data)) + data + b"\0"
        return (self.share(11, body), x, y)

    def linear_bar(self, x, y, w, h, variable, most, colour, horizontal):
        options = 0x01 | 0x20 | (0x10 if horizontal else 0)  # Border, grows to the right or up
        body = struct.pack("<HHBBBBHHHHHHB", w, h, colour, 1, options, 0, 0, most, variable, 0, NULL, 0, 0)
        return (self.share(18, body), x, y)

    def arched_bar(self, x, y, w, h, variable, most, colour, thickness):
        """A half circle that fills clockwise from the left."""
        body = struct.pack("<HHBBBBBHHHHHHHB", w, h, colour, 1, 0x11, 0, 90, thickness, 0, most, variable, 0, NULL, 0, 0)
        return (self.share(19, body), x, y)

    def number(self, x, y, w, h, variable, font, options=1):
        body = struct.pack("<HHBHBHIifBBBB", w, h, 0, font, options, variable, 0, 0, 1.0, 0, 0, 0, 0)
        return (self.add(self.new_id(), 12, body), x, y)

    def container(self, object_id, w, h, hidden, children):
        self.add(object_id, 3, struct.pack("<HHBBB", w, h, hidden, len(children), 0) + children_bytes(children))

    def macro(self, object_id, commands):
        data = b"".join(commands)
        self.add(object_id, 28, struct.pack("<H", len(data)) + data)


def children_bytes(children):
    return b"".join(struct.pack("<Hhh", *child) for child in children)


def hide_show(object_id, show):
    return struct.pack("<BHB4s", 0xA0, object_id, show, b"\xff" * 4)


def set_value(object_id, value):
    return struct.pack("<BHBI", 0xA8, object_id, 0xFF, value)


def clip_edge(points, axis, limit, keep_less):
    out = []
    for i, current in enumerate(points):
        previous = points[i - 1]
        inside = [(p[axis] <= limit) if keep_less else (p[axis] >= limit) for p in (previous, current)]
        if inside[0] != inside[1]:
            t = (limit - previous[axis]) / (current[axis] - previous[axis])
            out.append(tuple(previous[a] + t * (current[a] - previous[a]) for a in (0, 1)))
        if inside[1]:
            out.append(current)
    return out


def clip_to_view(points):
    for axis, limit, keep_less in ((0, 0, False), (0, VIEW_W - 1, True), (1, 0, False), (1, VIEW_H - 1, True)):
        points = clip_edge(points, axis, limit, keep_less)
    return points


def grump(dead):
    fur, dark, belly = cube(1, 4, 0), cube(0, 2, 0), cube(3, 5, 1)
    red, white = cube(4, 0, 0), 1
    if dead:
        return [(box(-0.6, 0.86, 0.55, 0.99), white), (box(-0.45, 0.76, 0.2, 0.92), fur), (box(0.15, 0.72, 0.45, 0.93), fur),
                ([(0.45, 0.72), (0.7, 0.9), (0.45, 0.93)], red)]
    return [(box(-0.24, 0.6, -0.04, 1.0), dark), (box(0.04, 0.6, 0.24, 1.0), dark),
            ([(-0.2, -0.12), (0.2, -0.12), (0.36, 0.45), (0.25, 0.75), (-0.25, 0.75), (-0.36, 0.45)], fur),
            ([(-0.12, 0.1), (0.12, 0.1), (0.2, 0.45), (0.12, 0.65), (-0.12, 0.65), (-0.2, 0.45)], belly),
            ([(-0.2, -0.1), (-0.1, 0.05), (-0.45, 0.4), (-0.58, 0.3)], fur),
            ([(0.2, -0.1), (0.1, 0.05), (0.45, 0.4), (0.58, 0.3)], fur),
            ([(-0.16, -0.55), (0.16, -0.55), (0.26, -0.3), (0.16, -0.08), (-0.16, -0.08), (-0.26, -0.3)], fur),
            ([(-0.18, -0.45), (-0.02, -0.33), (-0.16, -0.31)], cube(5, 5, 0)),
            ([(0.18, -0.45), (0.16, -0.31), (0.02, -0.33)], cube(5, 5, 0)),
            ([(-0.12, -0.14), (0, -0.22), (0.12, -0.14), (0, -0.17)], 0),
            ([(-0.2, -0.56), (0.2, -0.56), (0.34, -0.8), (0.05, -0.92)], red),
            (box(-0.23, -0.62, 0.23, -0.53), white), (box(0.28, -0.84, 0.42, -0.72), white)]


class Camera:
    """x is to the right and z ahead of the player, in cells from the middle of the player's cell."""

    def __init__(self, step, done, degrees):
        self.sin, self.cos = math.sin(math.radians(degrees)), math.cos(math.radians(degrees))
        self.x, self.z = step[0] * done - EYE_BACK * self.sin, step[1] * done - EYE_BACK * self.cos

    def turn(self, x, z):
        """Returns the position across the view and the distance."""
        x, z = x - self.x, z - self.z
        return (x * self.cos - z * self.sin, x * self.sin + z * self.cos)

    def draw_face(self, quad, left, right):
        """quad is in u, v of a wall face: 0 to 1 from left to right and from top to bottom."""
        (x0, far0), (x1, far1) = self.turn(*left), self.turn(*right)
        if max(far0, far1) <= NEAR:
            return []
        if min(far0, far1) < NEAR:
            quad = clip_edge(quad, 0, (NEAR - far0) / (far1 - far0), far0 > far1)
        points = []
        for u, v in quad:
            far = far0 + u * (far1 - far0)
            points.append((CX + (x0 + u * (x1 - x0)) * FOCAL_X / far, CY + (v - 0.5) * FOCAL_Y / far))
        return clip_to_view(points)


def box(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


def bricks(colour, mortar):
    """One wall face as (polygon, colour), the same at every distance."""
    rows, t = 3, 0.016
    yield box(0, 0, 1, 1), colour
    for row in range(1, rows):
        yield box(0, row / rows - t, 1, row / rows + t), mortar
    for row in range(rows):
        for u in ((0.25, 0.75) if row % 2 else (0.5,)):
            yield box(u - t, row / rows, u + t, (row + 1) / rows), mortar


def disc(cx, cy, r):
    return [(cx + r * x, cy + r * y) for x, y in ((-1, -.4), (-.4, -1), (.4, -1), (1, -.4), (1, .4), (.4, 1), (-.4, 1), (-1, .4))]


def pictures():
    """What hangs on the side walls, as (polygon, colour) lists in u, v of the wall face."""
    wood, paper, sky, green, gold = cube(3, 2, 0), cube(5, 5, 4), cube(2, 4, 5), cube(0, 3, 0), cube(5, 4, 0)
    tractor = [(box(.15, .22, .85, .68), wood), (box(.2, .26, .8, .64), sky), (box(.2, .56, .8, .64), cube(1, 2, 0)),
               (box(.3, .42, .68, .52), green), (box(.32, .31, .5, .43), green), (box(.36, .34, .47, .42), paper),
               (disc(.38, .53, .08), 0), (disc(.65, .55, .05), 0)]
    wheat = [(box(.25, .15, .75, .75), gold), (box(.3, .2, .7, .7), cube(3, 0, 0)), (box(.48, .3, .52, .66), gold)]
    wheat += [([(.5, y), (.5 + side, y - .08), (.5 + side, y - .02), (.5, y + .05)], gold)
              for y in (.34, .43, .52) for side in (-.13, .13)]
    sign = [(disc(.5, .42, .24), 1), (disc(.5, .42, .21), cube(5, 0, 0)), (box(.36, .37, .64, .47), 1)]
    return [tractor, wheat, sign]


def wrench(x, y, length, degrees):
    """An open-end wrench around x, y."""
    end = [(.045, .2), (.14, .28), (.18, .39), (.13, .5), (.07, .48), (.07, .36), (0, .32), (-.07, .36), (-.07, .48),
           (-.13, .5), (-.18, .39), (-.14, .28), (-.045, .2)]
    c, s = math.cos(math.radians(degrees)), math.sin(math.radians(degrees))
    return [([(x + length * (u * c - v * s), y + length * (u * s + v * c)) for u, v in points], colour)
            for points, colour in ((end + [(-u, -v) for u, v in end], cube(4, 4, 4)), (box(-.012, -.24, .012, .24), cube(2, 2, 2)))]


# The overalls of the technicians and the stripes on them: green, blue, red, yellow, black, white
OVERALLS = ((cube(0, 3, 0), cube(5, 5, 0)), (cube(0, 3, 5), cube(5, 5, 0)), (cube(4, 0, 0), cube(5, 5, 0)),
            (cube(5, 5, 0), cube(2, 2, 2)), (0, cube(5, 5, 0)), (1, cube(5, 2, 0)))


def technician(dead, overall, stripe):
    """In overalls, with a laptop that shows an error. Returns what has the colour of the overalls, and the rest."""
    skin, black, case, screen, warning = cube(5, 4, 3), 0, cube(1, 1, 1), cube(3, 5, 5), cube(5, 2, 0)
    if dead:
        return ([(box(-.5, .84, -.1, .96), overall), (box(-.14, .78, .22, .97), overall), (box(.4, .76, .5, .97), overall),
                 (box(.02, .78, .08, .97), stripe)],
                [(box(-.6, .84, -.48, .98), black), (disc(.32, .87, .1), skin),
                 ([(-.36, .84), (-.3, .6), (.02, .6), (-.04, .84)], case), ([(-.31, .81), (-.27, .63), (-.03, .63), (-.07, .81)], screen)])
    return ([(box(-.22, .3, -.03, .91), overall), (box(.03, .3, .22, .91), overall), (box(-.26, -.24, .26, .36), overall),
             (box(-.4, -.22, -.26, .12), overall), (box(.26, -.22, .4, .12), overall), (box(-.2, -.68, .2, -.52), overall),
             (box(-.22, .7, -.03, .76), stripe), (box(.03, .7, .22, .76), stripe), (box(-.26, .27, .26, .33), stripe)],
            [(box(-.25, .9, -.03, 1), black), (box(.03, .9, .25, 1), black),
             (box(-.28, -.14, .28, .22), case), (box(-.24, -.1, .24, .18), screen), ([(0, -.07), (.13, .15), (-.13, .15)], warning),
             (box(-.015, 0, .015, .08), 1), (box(-.015, .1, .015, .13), 1),
             (box(-.38, .04, -.26, .16), skin), (box(.26, .04, .38, .16), skin),
             ([(-.19, -.52), (.19, -.52), (.19, -.34), (.08, -.23), (-.08, -.23), (-.19, -.34)], skin),
             (box(-.26, -.54, .26, -.49), case), (box(-.1, -.46, -.05, -.4), black), (box(.05, -.46, .1, -.4), black),
             (box(-.11, -.34, .11, -.3), cube(2, 1, 0))])


def technicians(dead):
    return [technician(dead, *colours) for colours in OVERALLS]


def scarecrow(dead):
    straw, coat, pole = cube(5, 4, 1), cube(3, 1, 0), cube(2, 1, 0)
    pumpkin, hat = cube(5, 2, 0), cube(1, 1, 0)
    if dead:
        return [(box(-0.55, 0.88, 0.35, 0.98), straw), (box(-0.35, 0.80, 0.2, 0.93), coat),
                (box(0.35, 0.78, 0.6, 0.97), pumpkin)]
    return [(box(-0.04, 0.3, 0.04, 1.0), pole), (box(-0.6, -0.17, 0.6, -0.05), straw),
            (box(-0.42, -0.22, 0.42, 0.0), coat),
            ([(-0.2, -0.22), (0.2, -0.22), (0.3, 0.55), (-0.3, 0.55)], coat),
            ([(-0.3, 0.55), (0.3, 0.55), (0.2, 0.68), (-0.2, 0.68)], straw),
            ([(-0.12, -0.62), (0.12, -0.62), (0.2, -0.42), (0.12, -0.22), (-0.12, -0.22), (-0.2, -0.42)], pumpkin),
            (box(-0.3, -0.66, 0.3, -0.6), hat), (box(-0.15, -0.85, 0.15, -0.64), hat),
            ([(-0.12, -0.5), (-0.03, -0.42), (-0.12, -0.42)], 0), ([(0.12, -0.5), (0.12, -0.42), (0.03, -0.42)], 0),
            (box(-0.1, -0.34, 0.1, -0.29), 0)]


def faces(depth, lateral, eye):
    """The faces of a wall cell the player can see: (kind, left end, right end)."""
    x0, x1, z0, z1 = lateral - 0.5, lateral + 0.5, depth - 0.5, depth + 0.5
    if z0 > eye.z:
        yield "Front", (x0, z0), (x1, z0)
    if z1 < eye.z:
        yield "Back", (x1, z1), (x0, z1)
    if x0 > eye.x:
        yield "Side", (x0, z1), (x0, z0)
    if x1 < eye.x:
        yield "Side", (x1, z0), (x1, z1)


def add_drawing(pool, polygons):
    """Returns the ID and the columns it covers, or None if it is out of the view."""
    columns = [round(x) for points, _ in polygons for x, _ in points]
    if not columns or max(columns) == min(columns):
        return None
    object_id = DRAWING_BASE + pool.drawings
    pool.drawings += 1
    pool.container(object_id, VIEW_W, VIEW_H, 0, [pool.polygon(points, colour) for points, colour in polygons if points])
    return object_id, min(columns), max(columns)


def sprites():
    """What stands in the cells, one shape for each theme. The last one has an enemy for each colour."""
    glass, foam, brown, wrapper = cube(3, 4, 5), 1, cube(2, 1, 0), cube(4, 0, 1)
    chocolate = [(box(-.34, .62, .34, .98), wrapper), (box(-.34, .56, .34, .8), brown)]
    chocolate += [(box(x, .6, x + .13, .76), cube(3, 1, 0)) for x in (-.3, -.13, .04, .2)]
    beer = [(box(.14, .6, .34, .88), glass), (box(.16, .66, .26, .82), brown), (box(-.22, .5, .18, .98), cube(5, 3, 0)),
            (box(-.26, .42, .22, .58), foam)]
    cookie = [(disc(0, .74, .27), brown), (disc(0, .73, .24), cube(4, 3, 1))]
    cookie += [(box(x, y, x + .08, y + .07), brown) for x, y in ((-.14, .6), (.05, .64), (-.1, .8), (.08, .8), (-.02, .71))]
    milk = [(box(-.2, .42, .2, .98), cube(1, 2, 4)), (box(-.16, .52, .16, .95), 1), (box(.04, .3, .1, .55), cube(5, 0, 0))]
    toolbox = [(box(-.16, .52, .16, .57), 0), (box(-.16, .52, -.11, .66), 0), (box(.11, .52, .16, .66), 0),
               (box(-.38, .64, .38, .98), cube(5, 1, 0)), (box(-.38, .74, .38, .78), cube(2, 0, 0)), (box(-.06, .7, .06, .84), cube(4, 4, 4))]
    coffee = [(box(.14, .62, .36, .88), cube(4, 4, 4)), (box(.16, .69, .28, .81), brown), (box(-.24, .54, .2, .98), 1),
              (box(-.2, .54, .16, .61), brown), (box(-.24, .74, .2, .82), cube(0, 3, 0))]
    return {"Enemy": (scarecrow(False), grump(False), *technicians(False)), "DeadEnemy": (scarecrow(True), grump(True), *technicians(True)),
            "Food": (chocolate, cookie, toolbox), "Drink": (beer, milk, coffee)}


def add_sprites(pool, kind, shapes, across, far):
    """Adds the drawing for each theme. They only place a shape of about the right size, which all places share."""
    size = round(math.log(far / 0.4) / math.log(SPRITE_SCALE))
    cell_w, cell_h = (focal / (0.4 * SPRITE_SCALE ** size) for focal in (FOCAL_X, FOCAL_Y))
    middle = CX + across * FOCAL_X / far
    left, right = max(0, round(middle - 0.3 * cell_w)), min(VIEW_W - 1, round(middle + 0.3 * cell_w))
    if left >= right:
        return None
    w, h = round(cell_w * 0.8), round(cell_h)
    first = DRAWING_BASE + pool.drawings

    def add_shape(shape, children):
        object_id = pool.new_id()
        pool.container(object_id, w, h, 0, [pool.polygon([(w / 2 + x * cell_w / 2, h / 2 + y * cell_h / 2) for x, y in quad], colour, False)
                                            for quad, colour in shape] + children)
        return object_id

    for i, shape in enumerate(shapes):
        if (kind, i, size) not in pool.sprites:
            common = []
            if isinstance(shape, tuple):  # The second part is the same for all the technicians
                shape, rest = shape
                if (kind, "common", size) not in pool.sprites:
                    pool.sprites[kind, "common", size] = add_shape(rest, [])
                common = [(pool.sprites[kind, "common", size], 0, 0)]
            pool.sprites[kind, i, size] = add_shape(shape, common)
        pool.container(first + i, VIEW_W, VIEW_H, 0,
                       [(pool.sprites[kind, i, size], round(middle - w / 2), round(CY - h / 2))])
    pool.drawings += len(shapes)
    return first, left, right


def build_phase(pool, phase):
    """Returns the slots that can be in the view, nearest first."""
    camera = Camera(*PHASES[phase])
    # A wall straight ahead never has a picture
    picture_kinds = ("Side",) if PHASES[phase][2] == 0 else ("Front", "Back", "Side")
    eye_cell = (round(camera.z), round(camera.x))
    cells = sorted(((d, l) for d in range(-6, 11) for l in range(-10, 11) if (d, l) != (0, 0)),
                   key=lambda c: abs(c[0] - eye_cell[0]) + abs(c[1] - eye_cell[1]))
    slots = []
    for depth, lateral in cells:
        middle = camera.turn(lateral, depth)[1]
        for kind, shapes in sprites().items() if 0.4 < middle < FAR else ():
            drawing = add_sprites(pool, kind, shapes, *camera.turn(lateral, depth))
            if drawing:
                slots.append((kind, depth, lateral, "false", *drawing))
        for kind, left, right in faces(depth, lateral, camera):
            ends = (camera.turn(*left)[1], camera.turn(*right)[1])
            if min(ends) > FAR:
                continue
            light = 5 if middle < 1.7 else 4 if middle < 3.2 else 3 if middle < 5 else 2
            # Lighter for walls that face the camera more
            slant = abs(ends[0] - ends[1])
            light -= int(slant > 0.6)
            grey = int(slant < 0.3 and light > 2)
            wall = [(camera.draw_face(quad, left, right), colour)
                    for quad, colour in bricks(cube(grey, grey, light), cube(0, 0, max(0, light - 2)))]
            drawing = add_drawing(pool, wall)
            if not drawing:
                continue
            has_pictures = kind in picture_kinds and middle < PICTURE_FAR
            slots.append((kind, depth, lateral, str(has_pictures).lower(), *drawing))
            for picture in pictures() if has_pictures else ():
                hanging = [pool.polygon(points, colour) for points, colour in
                           ((camera.draw_face(quad, left, right), colour) for quad, colour in picture) if points]
                pool.container(DRAWING_BASE + pool.drawings, VIEW_W, VIEW_H, 0, [(drawing[0], 0, 0)] + hanging)
                pool.drawings += 1
    return slots


def add_shots_and_weapons(pool):
    """What changes with the theme besides the enemies. Returns the children of the scene."""
    def ball(x, y, r):
        return [pool.polygon([(x + r * px, y + r * py) for px, py in disc(0, 0, 1)], colour) if scale == 1 else
                pool.polygon([(x - r * .2 + r * scale * px, y - r * .2 + r * scale * py) for px, py in disc(0, 0, 1)], colour)
                for scale, colour in ((1, cube(3, 4, 5)), (.7, 1))]

    flash = [pool.polygon([(240, 165), (258, 200), (290, 195), (268, 225), (240, 250), (212, 225), (190, 195), (222, 200)],
                          cube(5, 5, 0)),
             pool.polygon([(240, 190), (254, 215), (240, 240), (226, 215)], 1)]
    pool.container(FLASH, VIEW_W, VIEW_H, 0, flash)
    for i, (y, r) in enumerate(((225, 26), (185, 15), (162, 8))):
        pool.container(SNOWBALL + i, VIEW_W, VIEW_H, 0, ball(CX, y, r))

    for i, (y, length, degrees) in enumerate(((215, 130, 20), (180, 80, 110), (163, 45, 200))):
        pool.container(WRENCH + i, VIEW_W, VIEW_H, 0, [pool.polygon(points, colour) for points, colour in wrench(CX, y, length, degrees)])

    gun = [pool.polygon([(226, 230), (254, 230), (270, 319), (210, 319)], cube(1, 1, 1)),
           pool.polygon([(234, 230), (246, 230), (250, 319), (230, 319)], cube(3, 3, 3))]
    red = cube(3, 0, 0)
    mitten = [pool.polygon([(252, 285), (300, 285), (312, 319), (246, 319)], cube(5, 0, 0)),
              pool.polygon([(246, 272), (306, 272), (306, 290), (246, 290)], 1),
              pool.polygon([(254, 232), (296, 232), (304, 246), (302, 272), (250, 272), (246, 246)], red),
              pool.polygon([(250, 262), (234, 246), (240, 236), (254, 246)], red)] + ball(262, 226, 20)
    pool.container(WEAPON, VIEW_W, VIEW_H, 0, gun)
    pool.container(WEAPON + 1, VIEW_W, VIEW_H, 0, mitten)
    skin = cube(5, 4, 3)
    fist = [(((258, 288), (302, 288), (318, 319), (250, 319)), cube(0, 3, 0)), (box(252, 280, 308, 294), cube(0, 2, 0)),
            (((250, 246), (298, 240), (306, 256), (302, 281), (258, 281), (248, 266)), skin)]
    fist += [(box(250, y, 276, y + 1), cube(3, 2, 1)) for y in (254, 262, 270)]
    pool.container(WEAPON + 2, VIEW_W, VIEW_H, 0, [pool.polygon([(x + 70, y) for x, y in points], colour)  # Beside the target
                                                     for points, colour in wrench(264, 236, 150, -12) + fist])
    pool.add(SHOT_POINTER, 27, struct.pack("<H", NULL))
    pool.add(WEAPON_POINTER, 27, struct.pack("<H", WEAPON + pool.theme))
    return [(SHOT_POINTER, 0, 0), (WEAPON_POINTER, 0, 0)]


def build_scene(pool, hidden, shown):
    phases = [build_phase(pool, phase) for phase in range(len(PHASES))]

    fog = round(FOCAL_Y / 2 / FAR)
    for theme, (sky, ground) in enumerate(((cube(3, 2, 1), cube(2, 2, 2)), (cube(3, 4, 4), cube(4, 4, 5)), (cube(4, 4, 3), cube(2, 3, 2)))):
        pool.container(BACKGROUND + theme, VIEW_W, VIEW_H, 0,
                       [pool.rectangle(0, 0, VIEW_W, 160, sky), pool.rectangle(0, 160, VIEW_W, 160, ground),
                        pool.rectangle(0, 160 - fog, VIEW_W, 2 * fog, 0)])
    pool.add(BACKGROUND_POINTER, 27, struct.pack("<H", BACKGROUND + pool.theme))
    for frame in range(2):
        pointers = []
        for i in range(POINTERS):
            nearness = POINTERS - 1 - i
            value = shown[nearness] if frame == 0 and nearness < len(shown) else NULL
            pointers.append((pool.add(POINTER_BASE + POINTER_STEP * frame + i, 27, struct.pack("<H", value)), 0, 0))
        pool.container(FRAME + frame, VIEW_W, VIEW_H, 0, [(BACKGROUND_POINTER, 0, 0)] + pointers)
    pool.add(FRAME_POINTER, 27, struct.pack("<H", FRAME))
    scene = [(FRAME_POINTER, 0, 0)]

    scene += add_shots_and_weapons(pool)

    # A red bar on the side the shot came from: front, right, back, left
    for i, (x, y, w, h) in enumerate(((0, 0, VIEW_W, 28), (VIEW_W - 28, 0, 28, VIEW_H), (0, VIEW_H - 28, VIEW_W, 28), (0, 0, 28, VIEW_H))):
        pool.container(HIT + i, VIEW_W, VIEW_H, hidden(HIT + i), [pool.rectangle(x, y, w, h, 12)])
        scene.append((HIT + i, 0, 0))
    for object_id, message, colour in ((GAME_OVER, "GAME OVER", 12), (VICTORY, "FIELD CLEARED", 10)):
        pool.container(object_id, VIEW_W, VIEW_H, hidden(object_id),
                       [pool.rectangle(60, 90, 360, 90, 0), pool.text(60, 102, 360, 32, message, pool.font(colour, 6), 1)] + play_time(pool, 160, 144))
        scene.append((object_id, 0, 0))
    pool.container(SCENE, VIEW_W, VIEW_H, 0, scene)
    return phases


def add_keys(pool):
    keys = {}
    blanks = []
    for code, (name, label) in enumerate(KEYS, 1):
        children = key_designator(pool, label) if label else []
        object_id = pool.add(KEY_MASK + code, 5, struct.pack("<BBBB", 7, code, len(children), 0) + children_bytes(children))
        if name:
            keys[name] = object_id
        else:
            blanks.append(object_id)
    masks = {KEY_MASK: list(keys.values())[:7]}
    for rows in range(len(KEY_ROWS), MOST_KEY_ROWS + 1):
        blank_rows = [blanks[2 * i:2 * i + 2] for i in range(rows - len(KEY_ROWS))]
        grid = [[keys[name] for name in row] for row in KEY_ROWS]
        grid = grid[:-1] + blank_rows + grid[-1:]
        # The VT fills the right column first, from the top
        masks[KEY_MASK_ROWS + rows] = [right for _, right in grid] + [left for left, _ in grid]
    for object_id, order in masks.items():
        pool.add(object_id, 4, struct.pack(f"<BBB{len(order)}H", 7, len(order), 0, *order))


def add_macros(pool):
    hits = [HIT + i for i in range(4)]

    def tone(activations, frequency, on_ms, off_ms):
        return struct.pack("<BBHHH", 0xA3, activations, frequency, on_ms, off_ms)

    pool.macro(MACRO_INIT, [hide_show(i, 0) for i in hits + [GAME_OVER, VICTORY]] + [set_value(SHOT_POINTER, NULL)])
    pool.macro(MACRO_FIRE, [set_value(SHOT_POINTER, FLASH), tone(1, 220, 80, 0)])
    pool.macro(MACRO_THROW, [set_value(SHOT_POINTER, SNOWBALL), tone(1, 520, 60, 0)])
    pool.macro(MACRO_THROW_WRENCH, [set_value(SHOT_POINTER, WRENCH), tone(1, 880, 60, 0)])
    pool.macro(MACRO_PICK_UP, [tone(2, 1200, 50, 30)])
    for i, object_id in enumerate(hits):
        pool.macro(MACRO_HIT + i, [hide_show(object_id, 1), tone(2, 740, 90, 50)])
    pool.macro(MACRO_HIT_OFF, [hide_show(i, 0) for i in hits])


def play_time(pool, x, y):
    font = pool.font(1, 5)
    return [pool.text(x, y + 4, 64, 16, "TIME", pool.font(cube(3, 3, 3), 4)), pool.number(x + 76, y, 34, 24, VAR_MINUTES, font, 3),
            pool.text(x + 109, y, 16, 24, ":", font), pool.number(x + 125, y, 34, 24, VAR_SECONDS, font, 3)]


def add_hud(pool):
    """The data mask: the scene and the instruments below it."""
    for variable, value in ((VAR_HEALTH, 100), (VAR_AMMO, START_AMMO), (VAR_ENEMIES, START_ENEMIES), (VAR_MINUTES, 0), (VAR_SECONDS, 0)):
        pool.add(variable, 21, struct.pack("<I", value))
    label, digits = pool.font(cube(3, 3, 3), 4), pool.font(1, 7)
    date = " " * DATE_LENGTH
    pool.add(DATE, 11, struct.pack("<HHBHBHBH", 200, 16, 0, pool.font(cube(4, 4, 4), 3), 1, NULL, 0, len(date)) + date.encode() + b"\0")
    hud = [(SCENE, 0, 0), pool.rectangle(0, 320, 480, 160, cube(0, 0, 2)), pool.rectangle(0, 320, 480, 4, cube(3, 3, 3)),
           pool.text(12, 334, 100, 16, "HEALTH", label), pool.number(12, 374, 100, 32, VAR_HEALTH, digits),
           pool.linear_bar(118, 334, 22, 90, VAR_HEALTH, 100, cube(5, 1, 0), False),
           pool.arched_bar(160, 356, 140, 136, VAR_AMMO, MAX_AMMO, cube(5, 4, 0), 18),
           pool.text(160, 334, 140, 16, "AMMO", label, 1), pool.number(198, 390, 64, 32, VAR_AMMO, digits),
           pool.text(326, 334, 140, 16, "ENEMIES", label), pool.number(326, 362, 64, 32, VAR_ENEMIES, digits),
           pool.linear_bar(326, 404, 140, 20, VAR_ENEMIES, START_ENEMIES, cube(1, 4, 0), True),
           pool.rectangle(0, 434, 480, 46, cube(0, 0, 1)), (DATE, 12, 450)] + play_time(pool, 306, 446)
    pool.add(DATA_MASK, 1, struct.pack("<BHBB", 0, KEY_MASK_ROWS + 6, len(hud), 0) + children_bytes(hud))


def key_designator(pool, label):
    """A picture with its name below."""
    dark, red = cube(0, 0, 3), cube(4, 0, 0)
    up = [((30, 4), (48, 22), (12, 22)), ((23, 21), (37, 21), (37, 40), (23, 40))]
    left = [((6, 18), (24, 4), (24, 32)), ((23, 11), (50, 11), (50, 25), (23, 25)), ((37, 24), (50, 24), (50, 40), (37, 40))]
    shapes = {"Fwd": [(points, dark) for points in up], "Back": [([(x, 44 - y) for x, y in points], dark) for points in up],
              "Left": [(points, dark) for points in left], "Right": [([(60 - x, y) for x, y in points], dark) for points in left],
              "FIRE": [(disc(30, 22, 19), red), (disc(30, 22, 13), 1), (disc(30, 22, 7), red)],
              "Mode": [(disc(16, 15, 10), cube(5, 2, 0)), (box(14, 2, 18, 7), cube(1, 3, 0)), (disc(44, 14, 10), cube(1, 2, 4)), (disc(43, 13, 8), 1)]
              + [(points, cube(2, 2, 2)) for points, _ in wrench(30, 34, 48, 90)[:1]],
              "New": [(((18, 6), (46, 23), (18, 40)), cube(0, 3, 0))],
              "Move": [(((30, 2), (44, 16), (16, 16)), dark), (((16, 28), (44, 28), (30, 42)), dark)],
              "Turn": [(((4, 22), (20, 8), (20, 36)), dark), (((40, 8), (56, 22), (40, 36)), dark)]}
    return [pool.polygon(points, colour, False) for points, colour in shapes[label]] + [pool.text(0, 46, KEY, 12, label, pool.font(0, 2), 1)]


def build(shown, theme):
    pool = Pool(theme)
    phases = build_scene(pool, lambda object_id: int(object_id not in shown), shown)

    add_hud(pool)
    add_keys(pool)
    for i, (_, label, function_type) in enumerate(AUX):
        children = key_designator(pool, label)
        pool.add(600 + i, 31, struct.pack("<BBB", 7, function_type, len(children)) + children_bytes(children))
    add_macros(pool)

    icon = [pool.text(0, 18, KEY, 24, "WOLF", pool.font(12, 3), 1)]
    pool.add(WORKING_SET, 0, struct.pack("<BBHBBB", 0, 1, DATA_MASK, len(icon), 0, 1) + children_bytes(icon) + b"en")
    return pool, phases


def write_header(phases):
    ids = {"DATA_MASK": DATA_MASK, "KEY_MASK": KEY_MASK, "KEY_MASK_ROWS": KEY_MASK_ROWS,
           "VAR_HEALTH": VAR_HEALTH, "VAR_AMMO": VAR_AMMO, "VAR_ENEMIES": VAR_ENEMIES,
           "VAR_MINUTES": VAR_MINUTES, "VAR_SECONDS": VAR_SECONDS, "DATE": DATE,
           "MACRO_INIT": MACRO_INIT, "MACRO_FIRE": MACRO_FIRE, "MACRO_THROW": MACRO_THROW, "MACRO_THROW_WRENCH": MACRO_THROW_WRENCH,
           "MACRO_PICK_UP": MACRO_PICK_UP,
           "MACRO_HIT": MACRO_HIT, "MACRO_HIT_OFF": MACRO_HIT_OFF,
           "GAME_OVER": GAME_OVER, "VICTORY": VICTORY, "FRAME_POINTER": FRAME_POINTER,
           "FLASH": FLASH, "SNOWBALL": SNOWBALL, "WRENCH": WRENCH, "SHOT_POINTER": SHOT_POINTER, "WEAPON_POINTER": WEAPON_POINTER,
           "WEAPON": WEAPON, "BACKGROUND_POINTER": BACKGROUND_POINTER, "BACKGROUND": BACKGROUND,
           "FRAME": FRAME, "POINTER_BASE": POINTER_BASE}
    ids.update({name: KEY_MASK + code for code, (name, _) in enumerate(KEYS, 1) if name})
    ids.update({name: 600 + i for i, (name, _, _) in enumerate(AUX)})
    lines = ["// Generated by pool/make_pool.py, do not edit", "#pragma once", "", "#include <cstdint>", "#include <vector>", "",
             "namespace ids", "{"]
    lines += [f"\tconstexpr std::uint16_t {name} = {value};" for name, value in ids.items()]
    lines += ["}", "", f"constexpr int VIEW_WIDTH = {VIEW_W};", f"constexpr int POINTERS_PER_FRAME = {POINTERS};",
              f"constexpr int FIRST_PHASE[] = {{ {', '.join(str(PHASES.index((step, 0, i * DIRECTION_DEGREES))) for i, step in enumerate(STEPS))} }};",
              f"constexpr int STEP_VIEWS[] = {{ {', '.join(str(sum(p[0] == step and p[1] > 0 for p in PHASES)) for step in STEPS)} }};",
              f"constexpr int LEAST_KEY_ROWS = {len(KEY_ROWS)};", f"constexpr int MOST_KEY_ROWS = {MOST_KEY_ROWS};",
              f"constexpr int NUMBER_OF_OVERALLS = {len(OVERALLS)};",
              f"constexpr int START_ENEMIES = {START_ENEMIES};", f"constexpr int MAX_AMMO = {MAX_AMMO};",
              f"constexpr int NUMBER_OF_PICTURES = {len(pictures())};",
              f"constexpr int START_AMMO = {START_AMMO};", f"constexpr int DATA_MASK_SIZE = {MASK};",
              f"constexpr int SOFT_KEY_SIZE = {KEY};", "", "enum class SlotKind", "{", "\tFront,", "\tBack,", "\tSide,",
              "\tEnemy,", "\tDeadEnemy,", "\tFood,", "\tDrink", "};", "", "struct Slot", "{", "\tSlotKind kind;", "\tint depth;",
              "\tint lateral;", "\tbool hasPictures; ///< The next drawings are the same wall with each of the pictures", "\tstd::uint16_t objectID;", "\tint left;", "\tint right;", "};", "",
              "/// What can be in the view, nearest first, for each phase of the three directions in a quarter turn",
              "inline const std::vector<Slot> SLOTS[] = {"]
    for slots in phases:
        lines.append("\t{")
        lines += [f"\t\t{{ SlotKind::{slot[0]}, {', '.join(map(str, slot[1:]))} }}," for slot in slots]
        lines.append("\t},")
    lines += ["};", ""]
    (ROOT / "src/ObjectIDs.hpp").write_text("\n".join(lines), newline="\n")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--preview")
    parser.add_argument("--show", default="")
    parser.add_argument("--theme", type=int, default=0)
    args = parser.parse_args()
    pool, phases = build([int(i) for i in args.show.split(",") if i], args.theme)
    data = b"".join(pool.objects.values())
    path = Path(args.preview) if args.preview else ROOT / "pool/wolf.iop"
    path.write_bytes(data)
    if not args.preview:
        write_header(phases)
    print(f"{path}: {len(pool.objects)} objects, {len(data)} bytes, slots per phase: {[len(slots) for slots in phases]}")


if __name__ == "__main__":
    main()
