"""Render the little meadow that stays at home while the pet is fetching."""
import sys
from math import sin, cos, pi
from pathlib import Path
from random import Random

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
from elastic import scene, sphere, tube, material

scene.render.resolution_x = scene.render.resolution_y = 600
scene.cycles.samples = 48
scene.render.filepath = str(Path(__file__).resolve().parents[1] / "Assets/Ground.png")
rng = Random(29)
soil = material("Earth", "78432a", 0.93)
moss = material("Moss", "65883b", 0.95)
lawn = material("Meadow", "b2cc63", 0.93)
sand = material("Sunlit clearing", "f6d390", 0.94)
leaves = [material("Blade", c, 0.75) for c in ("397849", "71a840", "a0cf48", "d5e966")]
ivory = material("Petals", "fffbe6", 0.6, 0.25)
honey = material("Pollen", "ffb713", 0.56, 0.1)

sphere((100, 183, -7), (96.5, 16.7, 4), soil)
sphere((100, 181, -4), (98, 17.0, 4), moss)
sphere((100, 179, -2), (98, 17.2, 4), lawn)
sphere((99, 181, 0), (92, 13.7, 3.2), sand)

# Tucked tufts follow the perspective of the front edge.
for i in range(76):
    t = rng.uniform(0, 2*pi)
    x, y = 100 + 95*cos(t), 179 + 16.2*sin(t)
    if y > 180 and (x < 41 or x > 155):
        continue
    for j in range(3):
        h = rng.uniform(1.0, 2.5)
        sphere((x + j - 1, y, 3), (0.75, h, 0.7), rng.choice(leaves), (j-1)*0.6)

for x, y, direction in [(12, 173, -1), (33, 169, 1), (155, 169, -1), (190, 176, 1)]:
    for i in range(5):
        a = (i-2)*0.43
        r = rng.uniform(5, 10)
        sphere((x + 0.68*r*sin(a), y - 0.72*r*cos(a), 3.5+i*0.32),
               (2.8, r, 1.4), leaves[i % 3], a)
    cx, cy = x + direction*2, y-12
    tube([(x,y,4), (cx,cy,5)], 0.64, leaves[0])
    for i in range(5):
        a = 2*pi*i/5
        sphere((cx+2.9*cos(a), cy+2.9*sin(a), 6), (2.35, 1.68, 1.1), ivory, a)
    sphere((cx, cy, 7), (2.0, 1.93, 1.4), honey)

bpy.ops.render.render(write_still=True)
