"""Emit Camera's HVIF icon on the kit's 64-unit canvas.

A slate camera body with a viewfinder hump, a red shutter button, a flash
window and a ringed lens of blue glass, readable at 16 px.
SPDX-License-Identifier: Apache-2.0
"""
from mkhvif import (icon, path_polygon, shape, style_solid, style_linear, circle,
                    ring, header)

layers = []


def add(style, points):
    layers.append((style, path_polygon(points)))


def solid(rgba, points):
    add(style_solid(rgba), points)


def rounded(x0, y0, x1, y1, r):
    """A rectangle with its corners cut by @p r."""
    return [(x0 + r, y0), (x1 - r, y0), (x1, y0 + r), (x1, y1 - r),
            (x1 - r, y1), (x0 + r, y1), (x0, y1 - r), (x0, y0 + r)]


OUTLINE = (40, 45, 54, 255)
# A soft shadow under the body.
solid((0, 0, 0, 50), rounded(8, 22, 63, 58, 4))
# The viewfinder hump and the shutter button above the body.
solid(OUTLINE, [(19, 18), (23, 10), (41, 10), (45, 18)])
solid((92, 102, 118, 255), [(23, 18), (25, 13), (39, 13), (41, 18)])
solid(OUTLINE, rounded(46, 12, 56, 19, 1))
solid((214, 74, 64, 255), rounded(48, 14, 54, 19, 1))
# The body: a dark outline, slate faces lighter at the top.
solid(OUTLINE, rounded(4, 17, 60, 55, 4))
add(style_linear((32, 20), (32, 52), [(0.0, (132, 142, 158, 255)),
                                      (1.0, (78, 87, 102, 255))]),
    rounded(7, 20, 57, 52, 3))
solid((160, 170, 184, 255), [(9, 21), (55, 21), (56, 23), (8, 23)])
# The flash window.
solid(OUTLINE, rounded(9, 25, 19, 31, 1))
solid((246, 232, 160, 255), rounded(11, 27, 17, 29, 0))
# The lens: outline, a silver ring, the dark barrel, the glass.
solid(OUTLINE, circle(33, 37, 15, 32))
solid((205, 210, 218, 255), ring(33, 37, 13, 10, 32))
solid((28, 32, 38, 255), circle(33, 37, 10, 32))
add(style_linear((27, 31), (39, 43), [(0.0, (124, 178, 228, 255)),
                                      (1.0, (36, 78, 140, 255))]),
    circle(33, 37, 7.5, 32))
solid((236, 244, 255, 230), circle(30, 34, 2.4, 12))

blob = icon([s for s, _ in layers], [p for _, p in layers],
            [shape(i, i) for i in range(len(layers))])
print(header("tiku_icons_camera.inl",
             "Camera's icon, a camera body and its lens, as HVIF bytes that "
             "tiku_icons_tiku.c includes.",
             "tools/icons/mkcameraicon.py",
             authored="TikuOS artwork"))
print("static const uint8_t tiku_icon_camera[] = {")
for at in range(0, len(blob), 12):
    print("    " + ", ".join(f"0x{b:02x}" for b in blob[at:at+12]) + ",")
print("};")
