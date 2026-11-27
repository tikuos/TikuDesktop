"""Emit Sound Recorder's HVIF icon on the kit's 64-unit canvas.

A silver microphone with a dark grille in a U-shaped holder on a stand,
and a red record button at the lower right, readable at 16 px.
SPDX-License-Identifier: Apache-2.0
"""
import math
from mkhvif import (icon, path_polygon, shape, style_solid, style_linear, circle,
                    rect, header)

layers = []


def add(style, points):
    layers.append((style, path_polygon(points)))


def solid(rgba, points):
    add(style_solid(rgba), points)


def capsule(cx, top, bottom, r, n=16):
    """An upright capsule: half circles of radius @p r centred at @p top and
    @p bottom on x = @p cx, joined by straight sides."""
    pts = []
    for i in range(n + 1):
        a = math.pi + math.pi * i / n
        pts.append((cx + r * math.cos(a), top + r * math.sin(a)))
    for i in range(n + 1):
        a = math.pi * i / n
        pts.append((cx + r * math.cos(a), bottom + r * math.sin(a)))
    return pts


def arc_band(cx, cy, ro, ri, a0, a1, n=16):
    """A band between radii @p ri and @p ro from angle @p a0 to @p a1."""
    outer = [(cx + ro * math.cos(a0 + (a1 - a0) * i / n),
              cy + ro * math.sin(a0 + (a1 - a0) * i / n)) for i in range(n + 1)]
    inner = [(cx + ri * math.cos(a1 - (a1 - a0) * i / n),
              cy + ri * math.sin(a1 - (a1 - a0) * i / n)) for i in range(n + 1)]
    return outer + inner


OUTLINE = (40, 45, 54, 255)
CX, TOP, BOTTOM = 26.0, 15.0, 25.0
# Shadows under the stand's foot and the record button.
solid((0, 0, 0, 45), [(13, 58), (43, 58), (45, 62), (11, 62)])
# The holder: a U around the head's lower half, its stem and its foot.
solid(OUTLINE, arc_band(CX, BOTTOM, 19.0, 14.5, 0.0, math.pi))
solid((176, 184, 196, 255), arc_band(CX, BOTTOM, 17.5, 16.0, 0.12, math.pi - 0.12))
solid(OUTLINE, rect(22.5, 43, 29.5, 53))
solid((150, 158, 170, 255), rect(24.5, 44, 27.5, 52))
solid(OUTLINE, [(11, 52), (41, 52), (43, 59), (9, 59)])
solid((150, 158, 170, 255), [(13, 54), (39, 54), (40, 57), (12, 57)])
# The head: outline, a silver face lit from the left, and the grille.
solid(OUTLINE, capsule(CX, TOP, BOTTOM, 14.0))
add(style_linear((13, 20), (39, 20), [(0.0, (240, 243, 247, 255)),
                                      (1.0, (140, 150, 164, 255))]),
    capsule(CX, TOP, BOTTOM, 12.0))
for y in (8.0, 12.5, 17.0, 21.5, 26.0, 30.5, 35.0):
    if y < TOP:
        half = math.sqrt(max(0.0, 9.0 ** 2 - (TOP - y) ** 2))
    elif y > BOTTOM:
        half = math.sqrt(max(0.0, 9.0 ** 2 - (y - BOTTOM) ** 2))
    else:
        half = 9.0
    if half > 2.0:
        solid((74, 82, 96, 255), rect(CX - half, y - 1.1, CX + half, y + 1.1))
# The record button: outline, red face darker at the bottom, a highlight.
solid((0, 0, 0, 50), circle(52, 50, 10.5, 24))
solid(OUTLINE, circle(50, 48, 10.5, 24))
add(style_linear((50, 40), (50, 56), [(0.0, (250, 96, 84, 255)),
                                      (1.0, (176, 30, 30, 255))]),
    circle(50, 48, 8.5, 24))
solid((255, 226, 222, 220), circle(47, 44.5, 2.4, 12))

blob = icon([s for s, _ in layers], [p for _, p in layers],
            [shape(i, i) for i in range(len(layers))])
print(header("tiku_icons_recorder.inl",
             "Sound Recorder's icon, a microphone and a record button, as HVIF "
             "bytes that tiku_icons_tiku.c includes.",
             "tools/icons/mkrecordericon.py",
             authored="TikuOS artwork"))
print("static const uint8_t tiku_icon_sound_recorder[] = {")
for at in range(0, len(blob), 12):
    print("    " + ", ".join(f"0x{b:02x}" for b in blob[at:at+12]) + ",")
print("};")
