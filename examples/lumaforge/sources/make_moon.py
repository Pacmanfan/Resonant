#!/usr/bin/env python3
"""Draws moon.png, the grey picture of the example "A Picture Made of Light".

A full moon on a black sky: a disc with limb darkening, dark "seas" (maria) and a few craters
with bright rims, 256 x 256 pixels, 8-bit grey. It is drawn from these numbers, so the picture
can be made again exactly: python3 make_moon.py (needs numpy and Pillow).
"""
import numpy as np
from PIL import Image

N = 256
y, x = np.mgrid[0:N, 0:N].astype(float)
cx = cy = (N - 1) / 2.0
R = 0.43 * N
r = np.hypot(x - cx, y - cy) / R
inside = r < 1.0


def soft(d, edge):
    """1 inside a disc of distance d < 0, fading to 0 over `edge` (fractions of R)."""
    return np.clip(0.5 - d / edge, 0.0, 1.0)


# The disc, with limb darkening (brighter in the middle).
mu = np.sqrt(np.clip(1.0 - r * r, 0.0, 1.0))
moon = 0.55 + 0.45 * mu

# Seas: broad dark patches (centre x, centre y in units of R, radius, depth).
for mx, my, mr, depth in [(-0.30, -0.25, 0.38, 0.38), (0.10, -0.42, 0.26, 0.33), (0.28, 0.05, 0.30, 0.30),
                          (-0.42, 0.25, 0.22, 0.28), (0.05, 0.30, 0.18, 0.22)]:
    d = np.hypot((x - cx) / R - mx, (y - cy) / R - my) - mr
    moon *= 1.0 - depth * soft(d, 0.12)

# Craters: a dark floor and a bright rim.
for kx, ky, kr in [(0.35, 0.55, 0.10), (-0.15, 0.62, 0.07), (0.55, -0.30, 0.08), (-0.60, -0.10, 0.06), (0.00, 0.00, 0.05)]:
    d = np.hypot((x - cx) / R - kx, (y - cy) / R - ky) - kr
    moon *= 1.0 - 0.35 * soft(d, 0.03)
    moon += 0.25 * np.exp(-((d - 0.015) / 0.012) ** 2) * mu

picture = np.where(inside, np.clip(moon, 0.0, 1.0), 0.0) * soft(r - 1.0, 0.02 * N / R)
Image.fromarray(np.round(255.0 * picture).astype(np.uint8), mode="L").save("moon.png")
