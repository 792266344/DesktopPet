"""Render the foam plug and two finger poses using the elastic's studio."""
import sys
from math import cos, sin, pi
from pathlib import Path

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from elastic import scene, sphere, finger, cream, aqua, teal, material

root = Path(__file__).resolve().parents[1]
scene.render.resolution_x = scene.render.resolution_y = 512
scene.cycles.samples = 64
scene.render.filepath = str(root / "Assets/Toy.png")
green = material("Spring green foam", "44eb51", 0.72, 0.12)
rim = material("Emerald", "06ae66", 0.55, 0.12)
lime = material("Leaf", "bfff55", 0.55, 0.2)

# Tapered, round-nosed earplug with a flared base.
rings = [(-12, 0), (-11.7, 2.1), (-10.7, 3.9), (-9.2, 5.2), (-7, 5.9),
         (4, 6.8), (6, 7.1), (7, 7.8), (8, 8.0), (9.4, 8.0), (10.2, 7.8),
         (10.8, 7.2), (11, 6.6), (11, 0)]
vertices, faces = [], []
for j, (x, r) in enumerate(rings):
    for k in range(64):
        a = k * pi / 32
        vertices.append((150 + x, 150 + r * cos(a), r * sin(a)))
        if j:
            i, n = j * 64 + k, j * 64 + (k + 1) % 64
            faces.append((i - 64, n - 64, n, i))
mesh = bpy.data.meshes.new("Foam")
mesh.from_pydata(vertices, [], faces)
mesh.materials.append(green)
mesh.materials.append(rim)
for p in mesh.polygons:
    p.use_smooth = True
    p.material_index = int(p.index // 64 in (6, 7, 8))
plug = bpy.data.objects.new("Earplug", mesh)
scene.collection.objects.link(plug)
# A small paw print on the side of the plug.
sphere((149, 51.4, 6.28), (2.35, 1.87, 0.40), lime)
for dx in (-2.55, 0, 2.55):
    sphere((149 + dx, 47.7 + abs(dx)*0.44, 6.1 + dx*0.11), (1, 1.26, 0.47), lime)


def hand(x, extended):
    def p(a, b, z=0):
        return Vector((x + a, 150 + b, z))

    sphere(p(-4, 5), (15, 15, 9), cream)
    sphere(p(-17, 8), (6, 14, 9), teal, -0.22)
    sphere(p(-14, 7, 1), (3.5, 14, 9.3), aqua, -0.22)
    for i in range(3):
        finger(p(1, 4 + i * 5, 6), p(12 - 2*i, 3 + i*5, 6), 4.6 - 0.3*i)
    finger(p(-8, -2, 4), p(4, -12, 4), 5.8)
    if extended:
        finger(p(3, -4, 6), p(30, 0, 6), 5.4)
    else:
        finger(p(2, -3, 7), p(13, -6, 8), 5.4)
        finger(p(13, -6, 8), p(11, 0, 12), 5.25)


hand(50, False)
hand(150, True)
bpy.ops.render.render(write_still=True)
