"""Regenerate gui/assets/icon.png and icon.ico (stdlib only, no Pillow).

    python gui/assets/make_icon.py

The icon is a radar scope in the GUI's dark palette (see gui/src/theme.rs): a
cyan sweep over range rings, with blips in the duplicate/dead/ok colours. It is
drawn with signed-distance shapes, anti-aliased analytically, and rendered
natively at every size. Sizes of 24 px and below use a simplified, bolder
variant (one ring, one red blip) so they stay legible.
"""

import math
import struct
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
ICO_SIZES = [16, 20, 24, 32, 40, 48, 64, 128, 256]

TILE_TOP = (0x12, 0x16, 0x1B)
TILE_BOTTOM = (0x06, 0x08, 0x0A)
BORDER = (0x2A, 0x2F, 0x38)
MUTED = (0x8B, 0x93, 0xA1)
ACCENT = (0x22, 0xD3, 0xEE)
OK = (0x34, 0xD3, 0x99)
DUP = (0xFB, 0xBF, 0x24)
DEAD = (0xF8, 0x71, 0x71)

SWEEP = -math.pi / 4  # sweep arm points up-right
TRAIL = math.pi / 2  # angular length of the fading trail behind it


def clamp(v):
    return max(0.0, min(1.0, v))


def sd_round_box(x, y, half, radius):
    qx = abs(x - 0.5) - half + radius
    qy = abs(y - 0.5) - half + radius
    return math.hypot(max(qx, 0.0), max(qy, 0.0)) + min(max(qx, qy), 0.0) - radius


def sd_capsule(x, y, ax, ay, bx, by, r):
    px, py, dx, dy = x - ax, y - ay, bx - ax, by - ay
    h = clamp((px * dx + py * dy) / (dx * dx + dy * dy))
    return math.hypot(px - dx * h, py - dy * h) - r


class Pixel:
    """Premultiplied-alpha accumulator; shapes are painted back to front."""

    def __init__(self, px):
        self.px = px  # one pixel, in unit coordinates
        self.r = self.g = self.b = self.a = 0.0

    def cover(self, d):
        return clamp(0.5 - d / self.px)

    def over(self, c, alpha):
        if alpha <= 0.0:
            return
        self.r = c[0] * alpha + self.r * (1 - alpha)
        self.g = c[1] * alpha + self.g * (1 - alpha)
        self.b = c[2] * alpha + self.b * (1 - alpha)
        self.a = alpha + self.a * (1 - alpha)

    def fill(self, c, d, alpha=1.0):
        self.over(c, alpha * self.cover(d))

    def glow(self, c, d, width, alpha):
        if d > 0:
            self.over(c, alpha * clamp(1 - d / width) ** 2)

    def rgba(self):
        if self.a <= 0:
            return b"\0\0\0\0"
        return bytes((round(self.r / self.a), round(self.g / self.a), round(self.b / self.a), round(self.a * 255)))


def paint(p, x, y, small):
    tile = sd_round_box(x, y, 0.48 if small else 0.47, 0.2)
    p.fill(tuple(TILE_TOP[k] * (1 - y) + TILE_BOTTOM[k] * y for k in range(3)), tile)
    if not small:
        p.over(BORDER, p.cover(abs(tile + 0.006) - 0.006) * p.cover(tile))

    dx, dy = x - 0.5, y - 0.5
    dist = math.hypot(dx, dy)
    radius = 0.39 if small else 0.38

    # Range rings and crosshair.
    if small:
        p.fill(ACCENT, abs(dist - radius) - 0.035, 0.45)
    else:
        for rr in (0.13, 0.255, radius):
            p.fill(MUTED, abs(dist - rr) - 0.007, 0.35)
        p.fill(MUTED, sd_capsule(x, y, 0.5 - radius, 0.5, 0.5 + radius, 0.5, 0.004), 0.18)
        p.fill(MUTED, sd_capsule(x, y, 0.5, 0.5 - radius, 0.5, 0.5 + radius, 0.004), 0.18)

    # Sweep: a trail fading counter-clockwise behind the arm.
    behind = (SWEEP - math.atan2(dy, dx)) % (2 * math.pi)
    if behind < TRAIL:
        strength = 0.6 if small else 0.45
        p.over(ACCENT, strength * (1 - behind / TRAIL) ** 1.5 * p.cover(dist - radius))
    ex, ey = 0.5 + radius * math.cos(SWEEP), 0.5 + radius * math.sin(SWEEP)
    p.fill(ACCENT, sd_capsule(x, y, 0.5, 0.5, ex, ey, 0.055 if small else 0.016))

    # Blips: dead (red) just caught by the sweep, plus duplicate and ok.
    blips = [(0.62, 0.31, DEAD, 0.095)] if small else [
        (0.63, 0.33, DEAD, 0.04),
        (0.34, 0.63, DUP, 0.032),
        (0.66, 0.66, OK, 0.028),
    ]
    for bx, by, color, br in blips:
        d = math.hypot(x - bx, y - by) - br
        if not small:
            p.glow(color, d, 0.06, 0.5)
        p.fill(color, d)


def render(size):
    small = size <= 24
    rows = []
    for j in range(size):
        row = bytearray()
        y = (j + 0.5) / size
        for i in range(size):
            p = Pixel(1.0 / size)
            paint(p, (i + 0.5) / size, y, small)
            row += p.rgba()
        rows.append(bytes(row))
    return rows


def png(size, rows):
    def chunk(kind, data):
        body = kind + data
        return struct.pack(">I", len(data)) + body + struct.pack(">I", zlib.crc32(body))

    raw = b"".join(b"\0" + row for row in rows)
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 6, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(raw, 9))
        + chunk(b"IEND", b"")
    )


def ico(images):
    # PNG-compressed entries are valid in .ico files since Windows Vista.
    header = struct.pack("<HHH", 0, 1, len(images))
    offset = len(header) + 16 * len(images)
    entries, blobs = b"", b""
    for size, data in images:
        dim = 0 if size >= 256 else size
        entries += struct.pack("<BBBBHHII", dim, dim, 0, 0, 1, 32, len(data), offset)
        blobs += data
        offset += len(data)
    return header + entries + blobs


def main():
    pngs = {size: png(size, render(size)) for size in ICO_SIZES}
    (HERE / "icon.png").write_bytes(pngs[256])
    (HERE / "icon.ico").write_bytes(ico(sorted(pngs.items())))
    print("wrote icon.png and icon.ico")


if __name__ == "__main__":
    main()
