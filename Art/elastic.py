"""Render the glove, elastic and impact as transparent 3D foreground layers."""

import math
from math import cos, pi, sin
from pathlib import Path

import bpy
from mathutils import Vector

output = Path(__file__).resolve().parents[1] / "build" / "interaction"
output.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = 16
scene.cycles.max_bounces = 3
scene.cycles.use_denoising = False
scene.render.resolution_x = scene.render.resolution_y = 400
scene.render.film_transparent = True
scene.world = bpy.data.worlds.new("Studio")
scene.world.color = (0.29, 0.28, 0.4)
scene.view_settings.view_transform = "AgX"
scene.view_settings.look = "AgX - Medium High Contrast"
bpy.ops.object.camera_add(location=(100, 100, 320))
scene.camera = bpy.context.object
scene.camera.data.type = "ORTHO"
scene.camera.data.ortho_scale = 200
for location, watts, size in [((-40, 170, 160), 360000, 110), ((160, 65, 60), 68000, 80)]:
    bpy.ops.object.light_add(type="AREA", location=location)
    light = bpy.context.object
    light.rotation_euler = (
        (Vector((50, 60, 4)) - light.location).to_track_quat("-Z", "Y").to_euler()
    )
    light.data.energy = watts
    light.data.size = size


def material(name, color, rough=0.4, glow=0):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    rgba = (*(int(color[i : i + 2], 16) / 255 for i in (0, 2, 4)), 1)
    rgba = tuple(x**2.2 for x in rgba)
    bsdf.inputs["Base Color"].default_value = rgba
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Emission Color"].default_value = rgba
    bsdf.inputs["Emission Strength"].default_value = glow
    return mat


cream = material("Glove", "ffefd7", 0.66)
teal = material("Cuff", "138eaf")
aqua = material("Rim", "55f5ed")
pink = material("Elastic", "ff2056", 0.29)
gold = material("Clasp", "ffb014", 0.26, 0.35)
flash = material("Stars", "ffcd30", 0.38, 1.55)
white = material("Speed", "fffde0", 0.3, 1.3)
active = []


def finish(obj, mat):
    obj.data.materials.append(mat)
    active.append(obj)


def sphere(pos, scale, mat, angle=0):
    x, y, z = pos
    bpy.ops.mesh.primitive_uv_sphere_add(segments=28, ring_count=16, location=(x, 200 - y, z))
    obj = bpy.context.object
    obj.scale = scale
    obj.rotation_euler[2] = -angle
    for p in obj.data.polygons:
        p.use_smooth = True
    finish(obj, mat)


def tube(points, radius, mat, closed=False):
    curve = bpy.data.curves.new(mat.name, "CURVE")
    curve.dimensions = "3D"
    curve.bevel_depth = radius
    curve.bevel_resolution = 3
    spline = curve.splines.new("POLY")
    spline.points.add(len(points) - 1)
    for p, (x, y, z) in zip(spline.points, points):
        p.co = (x, 200 - y, z, 1)
    spline.use_cyclic_u = closed
    obj = bpy.data.objects.new(mat.name, curve)
    scene.collection.objects.link(obj)
    finish(obj, mat)


def loop(center, long, short, angle, thickness, mat):
    def point(t):
        a, b = long * cos(t), short * sin(t)
        return center + Vector(
            (a * cos(angle) - b * sin(angle), a * sin(angle) + b * cos(angle), 0)
        )

    tube([point(i * pi / 32) for i in range(64)], thickness, mat, True)
    if mat == pink:
        sphere(
            point(0.48), (thickness * 1.65, thickness * 1.22, thickness * 1.18), gold, angle + 1.9
        )


def button(scale):
    x, y = 19, 180
    if scale < 0.01:
        return
    sphere((x, y, -5), (17.6 * scale, 17.6 * scale, 2), teal)
    sphere((x, y - 0.9, -3.5), (16.6 * scale, 16.6 * scale, 2), cream)
    loop(Vector((x, y - 0.8, -2.7)), 16 * scale, 16 * scale, 0, scale, aqua)


def smooth(t):
    n = max(0, min(1, t))
    return n * n * (3 - 2 * n)


def finger(a, b, r):
    tube([a, b], r, cream)
    for p in [a, b]:
        sphere(p, (r, r, r), cream)


def glove(reach, pull, release):
    # Palm faces the viewer. Thumb and index draw the loop apart, then curl on release.
    center = Vector((20 + 13 * pull, 198 - 28 * pull, 10))
    center += Vector((-22, 49, 0)) * (1 - reach)
    center += Vector((4 * release - 22 * release**2, 68 * release**2, 0))

    def at(x, y, z):
        return center + Vector((x, y, z))

    sphere(center, (17, 18, 9), cream, 0.38)
    sphere(at(-7, 15, 0), (16, 7.7, 9), teal, 0.38)
    sphere(at(-6, 12, 1), (16, 4.5, 9.6), aqua, 0.38)
    for i in range(3):
        knuckle = at(5.5 + i * 5.8, -12.5 + i * 4.9, 7)
        finger(knuckle, knuckle + Vector((-1.9, 7 - i * 0.85, 2)), 5.3 - i * 0.48)
    thumb = at(-10 - 13 * pull + release * 13, -14 + 4 * pull - 7 * release, 9)
    index = at(3 + 3 * pull + 7 * release, -19 - 21 * pull - 6 * release, 2)
    finger(at(-9, 2, 4), thumb, 6)
    finger(at(-5, -9, 1), index, 5.6)
    # The two fingertip anchors are in screen space, with the front loop above the glove.
    return thumb, index


def windup(frame):
    reach = smooth(frame / 7)
    pull = smooth((frame - 6) / 11)
    button(1 - smooth((frame - 4) / 6))
    thumb, index = glove(reach, pull, 0)
    caught = smooth((frame - 4) / 4)
    center = Vector((19, 180, 25)).lerp((thumb + index) * 0.5, caught)
    center.z = 25
    d = index - thumb
    tilt = -0.52 * (1 - caught) + math.atan2(d.y, d.x) * caught
    loop(
        center,
        11 * (1 - caught) + (d.length / 2 + 4.7) * caught,
        8 - 3 * pull,
        tilt,
        2.25 - 0.72 * pull,
        pink,
    )


def spark(x, y, scale):
    for angle in [0, pi / 2]:
        sphere((x, y, 36), (scale, scale * 0.23, 1), flash, angle)
    sphere((x, y, 37), (0.32 * scale, 0.32 * scale, 0.5), white)


def launch(i, right):
    goal = Vector((115, 76, 28) if right else (64, 81, 28))
    start = Vector((24.5, 145, 28))
    if i < 7:
        glove(1, 1, i / 6)
    if i < 6:
        t = (i + 1) / 6
        p = start.lerp(goal, t)
        p.y -= 8 * sin(pi * t)
        angle = math.atan2(goal.y - start.y, goal.x - start.x)
        length = 11 + 13 * (1 - t) ** 5
        loop(p, length, 5 + t * 2, angle, 1.6 + t * 0.4, pink)
        for dy in (-5, 5):
            tube(
                [
                    p
                    + Vector(
                        (j * cos(angle) - dy * sin(angle), j * sin(angle) + dy * cos(angle), 0)
                    )
                    for j in (-length - 2, -length - 12)
                ],
                0.83,
                white,
            )
    else:
        # A brief rebound followed by a gravity arc back to the button.
        t = (i - 6) / 9
        p = goal.lerp(Vector((19, 180, 28)), t)
        p.y -= 36 * 4 * t * (1 - t)
        p.x += 16 * sin(pi * t)
        button(smooth((i - 12) / 3))
        loop(p, 11, 4 + 4 * t, -0.52 + 2 * pi * t, 2.25, pink)
    if 5 <= i < 10:
        t = (i - 5) / 5
        for k in range(7):
            angle = -pi * 0.95 + k * pi * 0.15
            r = 13 + 17 * t
            pos = goal + Vector((cos(angle) * r, sin(angle) * r, 0))
            if k % 2:
                spark(pos.x, pos.y, (1 - t) * 5.8)
            else:
                sphere(pos, (6 * (1 - t), 1.6 * (1 - t), 1), flash, angle)


def render(frame):
    scene.render.filepath = str(output / f"band{frame}.png")
    bpy.ops.render.render(write_still=True)
    for obj in active:
        bpy.data.objects.remove(obj, do_unlink=True)
    active.clear()


for frame in range(19):
    windup(frame)
    render(frame)
for right in [False, True]:
    for i in range(16):
        launch(i, right)
        render(19 + i + 16 * right)
