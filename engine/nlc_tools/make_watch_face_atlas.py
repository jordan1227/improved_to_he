"""Generate gamedata/textures/act/watch/nlc_face.dds for the redesigned watch face (docs/WATCH_DISPLAY_DESIGN.md 8).

1024x1024, uncompressed, full mip chain. Read by gamedata/shaders/r3/nlc_watch_face.h. Standard library only.
Upper half: 8 x 4 cells of 128 px; a shape is 108 px high, centred. R = lit shape, G = the unlit segments of a digit.
    0-9 digits, 10 the Cyrillic R of the roentgen (segments), 11 empty digit (all segments unlit), 12 heart, 13 moon,
    14 bolt, 15 bell, 16 trefoil, 17 drop, 18 double chevron, 20-27 letters of the weekdays (5x7 dots)
Lower half, x 0..319: the body figure, 2.4 px per face unit, face (-66, -103) at the corner (0, 512).
    R = distance to the nearest part's edge (0.5 = edge, 24 units over the range, inside below), G = part index * 32
    (1 head, 2 torso, 3 left arm, 4 right arm, 5 left leg, 6 right leg; the right side is on the viewer's left)

    python engine/nlc_tools/make_watch_face_atlas.py
"""
import math
import os
import re
import struct

N = 1024
CELL = 128
GLYPH = 108.0
SUB = 4  # sub-scanlines
LETTERS = "ВТСРЧПНБ"
FONT = {
    "В": "11110 10001 10001 11110 10001 10001 11110", "Т": "11111 00100 00100 00100 00100 00100 00100",
    "С": "01110 10001 10000 10000 10000 10001 01110", "Р": "11110 10001 10001 11110 10000 10000 10000",
    "Ч": "10001 10001 10001 01111 00001 00001 00001", "П": "11111 10001 10001 10001 10001 10001 10001",
    "Н": "10001 10001 10001 11111 10001 10001 10001", "Б": "11111 10000 10000 11110 10001 10001 11110",
}
SEG = {"0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "4": "fgbc", "5": "afgcd", "6": "afgedc", "7": "abc",
       "8": "abcdefg", "9": "abcdfg", "P": "abefg", " ": ""}
BODY = {
    1: "M0-95C10-95 14-89 14-80C14-70 8-61 0-61C-8-61-14-70-14-80C-14-89-10-95 0-95Z",
    2: "M-27-56L27-56L24-20L19 6L-19 6L-24-20Z",
    3: "M32-56L44-51L57 6L54 17L44 18L40 8L32-24Z",
    4: "M-32-56L-44-51L-57 6L-54 17L-44 18L-40 8L-32-24Z",
    5: "M20 11L2.5 11L5 56L9 101L30 101L28 92L25 56Z",
    6: "M-20 11L-2.5 11L-5 56L-9 101L-30 101L-28 92L-25 56Z",
}


def flatten(path):
    """SVG path (absolute M L Q C A Z, one letter per segment group) -> list of closed polygons"""
    tok = re.findall(r"[A-Za-z]|-?\d*\.?\d+", path)
    i, out, cur, pos, cmd = 0, [], [], (0.0, 0.0), ""

    def take(n):
        nonlocal i
        v = [float(t) for t in tok[i:i + n]]
        i += n
        return v

    while i < len(tok):
        if tok[i].isalpha():
            cmd = tok[i]
            i += 1
        if cmd == "Z":
            out.append(cur)
            cur = []
            continue
        if cmd == "M":
            pos = tuple(take(2))
            cur = [pos]
            cmd = "L"
        elif cmd == "L":
            pos = tuple(take(2))
            cur.append(pos)
        elif cmd in "QC":
            v = take(4 if cmd == "Q" else 6)
            pts = [pos] + [(v[k], v[k + 1]) for k in range(0, len(v), 2)]
            for s in range(1, 13):
                t = s / 12.0
                q = pts
                while len(q) > 1:
                    q = [(a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t) for a, b in zip(q, q[1:])]
                cur.append(q[0])
            pos = pts[-1]
        elif cmd == "A":  # circular arcs only
            r, _, _, large, sweep, x, y = take(7)
            dx, dy = (x - pos[0]) / 2, (y - pos[1]) / 2
            d = math.hypot(dx, dy)
            r = max(r, d)
            h = math.sqrt(max(0.0, r * r - d * d)) * (-1 if large == sweep else 1)
            cx, cy = pos[0] + dx - dy / d * h, pos[1] + dy + dx / d * h
            if True:
                a0, a1 = math.atan2(pos[1] - cy, pos[0] - cx), math.atan2(y - cy, x - cx)
                if sweep and a1 < a0:
                    a1 += 2 * math.pi
                if not sweep and a1 > a0:
                    a1 -= 2 * math.pi
            for s in range(1, 25):
                a = a0 + (a1 - a0) * s / 24.0
                cur.append((cx + r * math.cos(a), cy + r * math.sin(a)))
            pos = (x, y)
        else:
            raise ValueError(cmd)
    return out


def fill(img, polys, ox, oy, scale):
    """nonzero winding, exact horizontal coverage on SUB sub-scanlines; adds into img (0..1)"""
    pts = [[(ox + x * scale, oy + y * scale) for x, y in p] for p in polys]
    ys = [y for p in pts for _, y in p]
    for row in range(max(0, int(min(ys))), min(N, int(max(ys)) + 1)):
        for s in range(SUB):
            y = row + (s + 0.5) / SUB
            hits = []
            for p in pts:
                for a, b in zip(p, p[1:] + p[:1]):
                    if (a[1] <= y) != (b[1] <= y):
                        hits.append((a[0] + (y - a[1]) / (b[1] - a[1]) * (b[0] - a[0]), 1 if b[1] > a[1] else -1))
            hits.sort()
            w = 0
            for (xa, da), (xb, _) in zip(hits, hits[1:] + [(0, 0)]):
                w += da
                if w == 0 or xb <= xa:
                    continue
                for px in range(int(xa), int(xb) + 1):
                    c = min(xb, px + 1) - max(xa, px)
                    if c > 0:
                        img[row * N + px] = min(1.0, img[row * N + px] + c / SUB)


def seg_polys(segments):
    # digit box 0.54 x 1, centred
    w, t, g, m = 0.54, 0.135, 0.018, 0.5

    def hz(y):
        return [(t / 2 + g, y), (t + g, y - t / 2), (w - t - g, y - t / 2), (w - t / 2 - g, y), (w - t - g, y + t / 2), (t + g, y + t / 2)]

    def vt(x, a, b):
        return [(x, a + g), (x + t / 2, a + t / 2 + g), (x + t / 2, b - t / 2 - g), (x, b - g), (x - t / 2, b - t / 2 - g), (x - t / 2, a + t / 2 + g)]

    p = {"a": hz(t / 2), "g": hz(m), "d": hz(1 - t / 2), "f": vt(t / 2, t / 2, m), "b": vt(w - t / 2, t / 2, m),
         "e": vt(t / 2, m, 1 - t / 2), "c": vt(w - t / 2, m, 1 - t / 2)}
    return [[(x - w / 2, y - 0.5) for x, y in p[s]] for s in segments]


def polar(r, a):
    a = math.radians(a)
    return r * math.sin(a), -r * math.cos(a)


def trefoil():
    out = []
    for c in (0, 120, 240):
        blade = [polar(9.5, c - 30 + 5 * k) for k in range(13)] + [polar(3.2, c + 30 - 5 * k) for k in range(13)]
        out.append(blade)
    out.append([polar(1.9, 15 * k) for k in range(24)])
    return out


ICONS = {
    12: "M0 8.5L-7.6 1C-11.5 -3.5 -7 -9.6 -2.6 -7.2Q-0.8 -6.2 0 -4.2Q0.8 -6.2 2.6 -7.2C7 -9.6 11.5 -3.5 7.6 1Z",
    13: "M3 -8.6A8.8 8.8 0 1 0 8.6 3.4A7.2 7.2 0 0 1 3 -8.6Z",
    14: "M2.6 -9.6L-5.6 1.4L-0.9 1.4L-2.8 9.6L5.8 -2.2L1 -2.2Z",
    15: "M0 -9A5.6 5.6 0 0 1 5.6 -3.4L5.6 2L8 5.4L-8 5.4L-5.6 2L-5.6 -3.4A5.6 5.6 0 0 1 0 -9ZM-2.4 7L2.4 7A2.4 2.4 0 0 1 -2.4 7Z",
    17: "M0 -9.4C4 -3.6 6.4 -0.4 6.4 3.2A6.4 6.4 0 0 1 -6.4 3.2C-6.4 -0.4 -4 -3.6 0 -9.4Z",
    18: "M0 -9L8 -1.5L8 3L0 -4.5L-8 3L-8 -1.5ZM0 0L8 7.5L8 12L0 4.5L-8 12L-8 7.5Z",
}


def centre(i):
    return (i % 8 + 0.5) * CELL, (i // 8 + 0.5) * CELL


def body(r, g):
    parts = {}
    for i, d in BODY.items():
        poly = flatten(re.sub(r"(?<=\d)-", " -", d))[0]
        xs, ys = [p[0] for p in poly], [p[1] for p in poly]
        parts[i] = (poly, min(xs), max(xs), min(ys), max(ys))
    for py in range(512):
        y = (py + 0.5) / 2.4 - 103
        for px in range(320):
            x = (px + 0.5) / 2.4 - 66
            best, who = 12.0, 0
            for i, (poly, x0, x1, y0, y1) in parts.items():
                if max(x0 - x, x - x1, y0 - y, y - y1) > min(best, 12.0):
                    continue
                d, inside = 1e9, False
                for (ax, ay), (bx, by) in zip(poly, poly[1:] + poly[:1]):
                    vx, vy = bx - ax, by - ay
                    q = vx * vx + vy * vy
                    if q < 1e-9:
                        continue
                    h = max(0.0, min(1.0, ((x - ax) * vx + (y - ay) * vy) / q))
                    d = min(d, (x - ax - vx * h) ** 2 + (y - ay - vy * h) ** 2)
                    if (ay <= y) != (by <= y) and x < ax + (y - ay) / vy * vx:
                        inside = not inside
                d = -math.sqrt(d) if inside else math.sqrt(d)
                if d < best:
                    best, who = d, i
            o = (512 + py) * N + px
            r[o] = max(0.0, min(1.0, 0.5 + best / 24.0))
            g[o] = who * 32 / 255.0


def main():
    r, g = [0.0] * (N * N), [0.0] * (N * N)
    for i, ch in enumerate("0123456789P "):
        cx, cy = centre(i)
        lit = SEG[ch]
        if lit:
            fill(r, seg_polys(lit), cx, cy, GLYPH)
        off = [s for s in "abcdefg" if s not in lit]
        if off:
            fill(g, seg_polys(off), cx, cy, GLYPH)
    for i, d in ICONS.items():
        fill(r, flatten(d), *centre(i), GLYPH / 20)
    fill(r, trefoil(), *centre(16), GLYPH / 20)
    for i, ch in enumerate(LETTERS):
        cx, cy = centre(20 + i)
        p = GLYPH / 7
        for y, row in enumerate(FONT[ch].split()):
            for x, bit in enumerate(row):
                if bit == "1":
                    a, b = (x - 2.5) + 0.06, (y - 3.5) + 0.06
                    fill(r, [[(a, b), (a + 0.88, b), (a + 0.88, b + 0.88), (a, b + 0.88)]], cx, cy, p)
    body(r, g)

    level = bytearray(N * N * 4)
    level[3::4] = b"\xff" * (N * N)
    level[2::4] = bytes(int(v * 255 + 0.5) for v in r)
    level[1::4] = bytes(int(v * 255 + 0.5) for v in g)
    levels, w = [level], N
    while w > 1:
        s, h = levels[-1], w // 2
        o = bytearray(h * h * 4)
        for y in range(h):
            a, b = 2 * y * w * 4, (2 * y + 1) * w * 4
            for c in range(4):
                t = [sum(q) for q in zip(s[a + c:a + w * 4:8], s[a + 4 + c:a + w * 4:8], s[b + c:b + w * 4:8], s[b + 4 + c:b + w * 4:8])]
                o[y * h * 4 + c:(y + 1) * h * 4:4] = bytes((v + 2) // 4 for v in t)
        levels.append(o)
        w = h
    head = struct.pack("<4sIIIIIII", b"DDS ", 124, 0x2100F, N, N, N * 4, 0, len(levels)) + b"\0" * 44
    head += struct.pack("<IIIIIIII", 32, 0x41, 0, 32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000) + struct.pack("<IIIII", 0x401008, 0, 0, 0, 0)
    root = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
    out = os.path.join(root, "gamedata", "textures", "act", "watch", "nlc_face.dds")
    with open(out, "wb") as fh:
        fh.write(head + b"".join(levels))
    print("wrote", out, len(levels), "mips")


if __name__ == "__main__":
    main()
