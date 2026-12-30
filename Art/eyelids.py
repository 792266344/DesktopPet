"""Render eyelid poses for the two desktop clients in Blender."""

import sys
from math import cos, pi, sin
from pathlib import Path

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
import siamese as cat

scene = cat.scene
output = cat.ROOT / "build" / "interaction"
output.mkdir(parents=True, exist_ok=True)
scene.render.resolution_x = scene.render.resolution_y = 400
scene.render.use_border = True
scene.render.border_min_y = 0.2
scene.render.border_max_y = 0.72
scene.render.border_min_x = 0.17
scene.render.border_max_x = 0.72
scene.cycles.samples = 40
scene.cycles.max_bounces = 3
scene.render.use_persistent_data = True


def render(name):
    scene.render.filepath = str(output / f"{name}.png")
    bpy.ops.render.render(write_still=True)


def eyelid(eye, amount):
    # Each lid travels over the ellipsoid, meeting in a curved crease.
    side = 1 if eye.location.x > 0 else -1
    # Sink the closed eye into the face and tighten the crease.
    eye.location.y = -0.872 + 0.102 * amount**2
    eye.scale.z = 1 - 0.26 * amount**2
    parts = []
    for upper in [-1, 1]:

        def coords(u, v, upper=upper):
            longitude = (u - pi) * 0.5
            edge = (1 - amount) * upper * 1.38 + amount * (
                0.215 - 0.52 * abs(sin(longitude)) + 0.14 * side * sin(longitude)
            )
            latitude = edge * (1 - v) + upper * v * 1.95
            return (
                0.353 * sin(longitude),
                -0.23 * cos(latitude) * cos(longitude),
                0.368 * sin(latitude) * cos(longitude),
            )

        # Unlike the full ellipsoids, this patch is open along the corners.
        mesh = bpy.data.meshes.new("Lid")
        vertices = [coords(i * 2 * pi / 64, j / 24) for j in range(25) for i in range(65)]
        faces = []
        for j in range(24):
            for i in range(64):
                a = j * 65 + i
                face = (a, a + 1, a + 66, a + 65)
                faces.append(face if upper > 0 else face[::-1])
        mesh.from_pydata(vertices, [], faces)
        mesh.update()
        mesh.polygons.foreach_set("use_smooth", [True] * len(faces))
        color = mesh.color_attributes.new(name="Tint", type="FLOAT_COLOR", domain="POINT")
        for p, tint in zip(vertices, color.data):
            c = cat.mask(eye.location.x + p[0], -0.98, eye.location.z + p[2], 0, 0)
            tint.color = (*c, 1)
        mesh.materials.append(cat.fur)
        obj = bpy.data.objects.new("Lid", mesh)
        scene.collection.objects.link(obj)
        obj.parent = eye
        parts.append(obj)
        if upper > 0:
            pts = [coords(i * 2 * pi / 16, 0) for i in range(17)]
            cat.cord(
                "Lash",
                [(x, y - 0.007, z) for x, y, z in pts],
                0.042,
                cat.ink,
                eye,
                taper=[0.05, 0.4, 0.7, 0.9] + [1] * 9 + [0.9, 0.7, 0.4, 0.05],
            )
            parts.append(next(x for x in eye.children if x.name.startswith("Lash")))
    return parts


def render_eyes():
    for i, amount in enumerate([0.22, 0.42, 0.59, 0.74, 0.86, 1.0]):
        parts = []
        for eye in [bpy.data.objects["Gaze"], bpy.data.objects["Gaze.001"]]:
            parts.extend(eyelid(eye, amount))
        render(f"eyes{i}")
        for part in parts:
            bpy.data.objects.remove(part, do_unlink=True)


render_eyes()
