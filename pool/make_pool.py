"""Generates wolf.iop and src/ObjectIDs.hpp.

Usage: python pool/make_pool.py
       python pool/make_pool.py --preview out.iop --show 1025,1206
The preview starts with the given containers visible, so vt-render can draw a scene.
"""
import argparse
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NULL = 0xFFFF
MASK, VIEW_W, VIEW_H, KEY = 480, 480, 320, 60
CX, CY = VIEW_W / 2, VIEW_H / 2

WORKING_SET, DATA_MASK, KEY_MASK, SCENE = 0, 100, 200, 300
VAR_HEALTH, VAR_AMMO, VAR_ENEMIES = 400, 401, 402
KEYS = [("KEY_FORWARD", "Fwd"), ("KEY_BACK", "Back"), ("KEY_LEFT", "Left"),
        ("KEY_RIGHT", "Right"), ("KEY_FIRE", "FIRE"), ("KEY_NEW_GAME", "New")]
AUX = [("AUX_MOVE", "Move", 3), ("AUX_TURN", "Turn", 3), ("AUX_FIRE", "FIRE", 2)]
MACRO_INIT, MACRO_FIRE_ON, MACRO_FIRE_OFF = 1, 2, 3
FLASH, GAME_OVER, VICTORY = 500, 501, 502
FRONT, SIDE, ENEMY, DEAD = 1000, 1200, 1400, 1420
MAX_DEPTH = 4
MAX_ENEMY_DEPTH = 3
CAMERA = 0.7  # Distance of the eye behind plane 1, in cells


def cube(r, g, b):
    """Index of the 6x6x6 colour cube in the standard VT palette."""
    return 16 + 36 * r + 6 * g + b


class Pool:
    def __init__(self):
        self.objects = {}
        self.next_id = 2000
        self.styles = {}

    def add(self, object_id, object_type, body):
        assert object_id not in self.objects, object_id
        self.objects[object_id] = struct.pack("<HB", object_id, object_type) + body
        return object_id

    def new_id(self):
        self.next_id += 1
        return self.next_id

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
        return (self.add(self.new_id(), 14, struct.pack("<HHHBHB", line, w, h, 0, fill, 0)), x, y)

    def polygon(self, points, colour):
        """Returns a child entry, or None if nothing of it is in the view."""
        points = [(round(x), round(y)) for x, y in clip_to_view(points)]
        points = [p for i, p in enumerate(points) if p != points[i - 1]]
        if len(points) < 3:
            return None
        left, top = min(p[0] for p in points), min(p[1] for p in points)
        w, h = max(p[0] for p in points) - left, max(p[1] for p in points) - top
        if w == 0 or h == 0:
            return None
        line, fill = self.style(colour)
        body = struct.pack("<HHHHBBB", w + 1, h + 1, line, fill, 1, len(points), 0)
        for x, y in points:
            body += struct.pack("<HH", x - left, y - top)
        return (self.add(self.new_id(), 16, body), left, top)

    def text(self, x, y, w, h, value, font, justification=0):
        data = value.encode("latin-1")
        body = struct.pack("<HHBHBHBH", w, h, 0, font, 1, NULL, justification, len(data)) + data + b"\0"
        return (self.add(self.new_id(), 11, body), x, y)

    def number(self, x, y, w, h, variable, font):
        body = struct.pack("<HHBHBHIifBBBB", w, h, 0, font, 1, variable, 0, 0, 1.0, 0, 0, 0, 0)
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


def half_width(plane):
    """Half the width of a cell on the screen. Plane d is the near face of the cells d steps ahead."""
    return 180 * CAMERA / (plane - 1 + CAMERA)


def project(x, y, plane):
    """x and y in half cells from the view axis, y grows downwards."""
    w = half_width(plane)
    return (CX + x * w, CY + y * w * 0.7)


def mortar_quads(point, joints):
    """The mortar of one wall face as thin quads. point(u, v) maps the face to the screen."""
    rows, t = 5, 0.014
    for row in range(1, rows):
        v = row / rows
        yield [point(0, v - t), point(1, v - t), point(1, v + t), point(0, v + t)]
    for row in range(rows if joints else 0):
        for u in ((0.25, 0.75) if row % 2 else (0.5,)):
            yield [point(u - t, row / rows), point(u + t, row / rows),
                   point(u + t, (row + 1) / rows), point(u - t, (row + 1) / rows)]


def front_point(depth, lateral):
    return lambda u, v: project(2 * lateral - 1 + 2 * u, 2 * v - 1, depth)


def side_point(depth, lateral):
    x = 2 * lateral - 1 if lateral > 0 else 2 * lateral + 1
    near = 0.5 if depth == 0 else depth  # The own cell starts beside the player
    return lambda u, v: project(x, 2 * v - 1, near + u * (depth + 1 - near))


def add_wall(pool, object_id, point, depth, colour, mortar, hidden):
    """Returns the screen columns the wall covers, or None if it is out of the view."""
    face = [point(0, 0), point(1, 0), point(1, 1), point(0, 1)]
    children = [pool.polygon(face, colour)]
    if children[0] is None:
        return None
    if depth <= 2:
        children += [pool.polygon(quad, mortar) for quad in mortar_quads(point, depth <= 1)]
    pool.container(object_id, VIEW_W, VIEW_H, hidden, [c for c in children if c])
    columns = [p[0] for p in clip_to_view(face)]
    return (round(min(columns)), round(max(columns)))


def box(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]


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


def build_scene(pool, hidden):
    """The 3D view, drawn from far to near. Returns the wall slots."""
    slots = []
    fog = round(half_width(MAX_DEPTH) * 0.7)
    scene = [pool.rectangle(0, 0, VIEW_W, 160, cube(1, 1, 1)), pool.rectangle(0, 160, VIEW_W, 160, cube(2, 2, 2)),
             pool.rectangle(0, 160 - fog, VIEW_W, 2 * fog, 0)]
    laterals = sorted(range(-4, 5), key=lambda lateral: -abs(lateral))

    for depth in range(MAX_DEPTH, -1, -1):
        for lateral in laterals if depth < MAX_DEPTH else ():
            object_id = SIDE + 20 * depth + lateral + 5
            shade = max(1, 4 - depth)
            span = lateral and add_wall(pool, object_id, side_point(depth, lateral), depth, cube(0, 0, shade),
                                        cube(0, 0, shade - 2) if shade > 2 else 0, hidden(object_id))
            if span:
                scene.append((object_id, 0, 0))
                slots.append((False, depth, lateral, *span, object_id))

        # An enemy stands in the middle of its cell, behind the near face
        if 1 <= depth <= MAX_ENEMY_DEPTH:
            for object_id, dead in ((DEAD + depth, True), (ENEMY + depth, False)):
                children = [pool.polygon([project(x, y, depth + 0.5) for x, y in quad], colour)
                            for quad, colour in scarecrow(dead)]
                pool.container(object_id, VIEW_W, VIEW_H, hidden(object_id), [c for c in children if c])
                scene.append((object_id, 0, 0))

        for lateral in laterals if depth > 0 else ():
            object_id = FRONT + 20 * depth + lateral + 5
            shade = 6 - depth
            grey = 1 if depth < 3 else 0
            span = add_wall(pool, object_id, front_point(depth, lateral), depth, cube(grey, grey, shade),
                            cube(0, 0, shade - 2), hidden(object_id))
            if span:
                scene.append((object_id, 0, 0))
                slots.append((True, depth, lateral, *span, object_id))

    flash = [pool.polygon([(240, 165), (258, 200), (290, 195), (268, 225), (240, 250), (212, 225), (190, 195), (222, 200)],
                          cube(5, 5, 0)),
             pool.polygon([(240, 190), (254, 215), (240, 240), (226, 215)], 1)]
    pool.container(FLASH, VIEW_W, VIEW_H, hidden(FLASH), flash)
    scene += [(FLASH, 0, 0), pool.polygon([(226, 230), (254, 230), (270, 319), (210, 319)], cube(1, 1, 1)),
              pool.polygon([(234, 230), (246, 230), (250, 319), (230, 319)], cube(3, 3, 3))]
    for object_id, message, colour in ((GAME_OVER, "GAME OVER", 12), (VICTORY, "FIELD CLEARED", 10)):
        pool.container(object_id, VIEW_W, VIEW_H, hidden(object_id),
                       [pool.rectangle(80, 100, 320, 70, 0), pool.text(80, 118, 320, 32, message, pool.font(colour, 7), 1)])
        scene.append((object_id, 0, 0))
    pool.container(SCENE, VIEW_W, VIEW_H, 0, scene)
    return slots[::-1]


def build(shown):
    pool = Pool()
    slots = build_scene(pool, lambda object_id: int(object_id not in shown))

    hud = [(SCENE, 0, 0), pool.rectangle(0, 320, 480, 160, cube(0, 0, 2)), pool.rectangle(0, 320, 480, 4, cube(3, 3, 3))]
    for i, (label, variable, value) in enumerate((("HEALTH", VAR_HEALTH, 100), ("AMMO", VAR_AMMO, 20),
                                                  ("ENEMIES", VAR_ENEMIES, 0))):
        pool.add(variable, 21, struct.pack("<I", value))
        hud += [pool.text(20 + 155 * i, 345, 140, 24, label, pool.font(cube(3, 3, 3), 4)),
                pool.number(20 + 155 * i, 385, 140, 48, variable, pool.font(1, 8))]

    keys = []
    for code, (_, label) in enumerate(KEYS, 1):
        child = pool.text(0, 18, KEY, 24, label, pool.font(0, 3), 1)
        keys.append(pool.add(KEY_MASK + code, 5, struct.pack("<BBBB", 7, code, 1, 0) + children_bytes([child])))
    pool.add(KEY_MASK, 4, struct.pack(f"<BBB{len(keys)}H", 7, len(keys), 0, *keys))
    for i, (_, label, function_type) in enumerate(AUX):
        child = pool.text(0, 18, KEY, 24, label, pool.font(0, 3), 1)
        pool.add(600 + i, 31, struct.pack("<BBB", 7, function_type, 1) + children_bytes([child]))

    toggled = [slot[5] for slot in slots] + [base + d for base in (ENEMY, DEAD) for d in range(1, MAX_ENEMY_DEPTH + 1)]
    pool.macro(MACRO_INIT, [hide_show(i, 0) for i in toggled + [FLASH, GAME_OVER, VICTORY]])
    pool.macro(MACRO_FIRE_ON, [hide_show(FLASH, 1), struct.pack("<BBHHH", 0xA3, 1, 220, 80, 0)])
    pool.macro(MACRO_FIRE_OFF, [hide_show(FLASH, 0)])

    pool.add(DATA_MASK, 1, struct.pack("<BHBB", 0, KEY_MASK, len(hud), 0) + children_bytes(hud))
    icon = [pool.text(0, 18, KEY, 24, "WOLF", pool.font(12, 3), 1)]
    pool.add(WORKING_SET, 0, struct.pack("<BBHBBB", 0, 1, DATA_MASK, len(icon), 0, 1) + children_bytes(icon) + b"en")
    return pool, slots


def write_header(slots):
    ids = {"VAR_HEALTH": VAR_HEALTH, "VAR_AMMO": VAR_AMMO, "VAR_ENEMIES": VAR_ENEMIES,
           "MACRO_INIT": MACRO_INIT, "MACRO_FIRE_ON": MACRO_FIRE_ON, "MACRO_FIRE_OFF": MACRO_FIRE_OFF,
           "GAME_OVER": GAME_OVER, "VICTORY": VICTORY, "ENEMY_BASE": ENEMY, "DEAD_ENEMY_BASE": DEAD}
    ids.update({name: KEY_MASK + code for code, (name, _) in enumerate(KEYS, 1)})
    ids.update({name: 600 + i for i, (name, _, _) in enumerate(AUX)})
    lines = ["// Generated by pool/make_pool.py, do not edit", "#pragma once", "", "#include <cstdint>", "",
             "namespace ids", "{"]
    lines += [f"\tconstexpr std::uint16_t {name} = {value};" for name, value in ids.items()]
    lines += ["}", "", f"constexpr int VIEW_WIDTH = {VIEW_W};", f"constexpr int MAX_ENEMY_DEPTH = {MAX_ENEMY_DEPTH};",
              f"constexpr int DATA_MASK_SIZE = {MASK};", f"constexpr int SOFT_KEY_SIZE = {KEY};", "",
              "struct WallSlot", "{", "\tbool isFront;", "\tint depth;", "\tint lateral;", "\tint left;", "\tint right;",
              "\tstd::uint16_t objectID;", "};", "", "// Nearest first", "constexpr WallSlot WALL_SLOTS[] = {"]
    lines += [f"\t{{ {str(slot[0]).lower()}, {', '.join(map(str, slot[1:]))} }}," for slot in slots]
    lines += ["};", ""]
    (ROOT / "src/ObjectIDs.hpp").write_text("\n".join(lines), newline="\n")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--preview")
    parser.add_argument("--show", default="")
    args = parser.parse_args()
    pool, slots = build({int(i) for i in args.show.split(",") if i})
    data = b"".join(pool.objects.values())
    path = Path(args.preview) if args.preview else ROOT / "pool/wolf.iop"
    path.write_bytes(data)
    if not args.preview:
        write_header(slots)
    print(f"{path}: {len(pool.objects)} objects, {len(data)} bytes, {len(slots)} wall slots")


if __name__ == "__main__":
    main()
