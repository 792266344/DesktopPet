"""Rebuild the desktop sprite with Blender 4.3. See README for invocation."""

import math
import os
from math import cos, exp, pi, radians, sin, sqrt
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector

ROOT = Path(__file__).resolve().parent.parent
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "CYCLES"
scene.cycles.samples = int(os.getenv("SAMPLES", "96"))
scene.cycles.use_denoising = False
scene.render.film_transparent = True
scene.render.resolution_x = scene.render.resolution_y = int(os.getenv("SIZE", "1024"))
scene.render.image_settings.color_mode = "RGBA"
scene.render.filepath = os.getenv("OUTPUT", str(ROOT / "Assets/Siamese.png"))
scene.view_settings.view_transform = "AgX"
scene.view_settings.look = "AgX - Medium High Contrast"
scene.world = bpy.data.worlds.new("Studio")
scene.world.color = (0.40, 0.38, 0.49)


def rgb(code):
    return np.array([int(code[i : i + 2], 16) / 255 for i in (0, 2, 4)]) ** 2.2


def blend(a, b, weight):
    t = np.clip(weight, 0, 1)
    return a + (b - a) * (t * t * (3 - 2 * t))


cream, seal, cocoa = map(rgb, ["ffebc8", "321d20", "693927"])
ink = rgb("130b18")


def finish(name, rough, metallic=0, glow=0, plush=False):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    bsdf = nodes.get("Principled BSDF")
    colors = nodes.new("ShaderNodeVertexColor")
    colors.layer_name = "Tint"
    link = mat.node_tree.links.new
    link(colors.outputs[0], bsdf.inputs["Base Color"])
    bsdf.inputs["Roughness"].default_value = rough
    bsdf.inputs["Metallic"].default_value = metallic
    if glow:
        link(colors.outputs[0], bsdf.inputs["Emission Color"])
        bsdf.inputs["Emission Strength"].default_value = glow
    if plush:
        bsdf.inputs["Sheen Weight"].default_value = 0.12
        noise = nodes.new("ShaderNodeTexNoise")
        noise.inputs["Scale"].default_value = 140
        bump = nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 0.31
        bump.inputs["Distance"].default_value = 0.009
        link(noise.outputs["Fac"], bump.inputs["Height"])
        link(bump.outputs[0], bsdf.inputs["Normal"])
    return mat


fur = finish("Velvet", 0.87, plush=True)
satin = finish("Satin", 0.53)
glass = finish("Iris", 0.27, glow=0.15)
shine = finish("Catchlight", 0.25, glow=1.8)
gold = finish("Brass", 0.28, 0.78)

head = bpy.data.objects.new("Head tilt", None)
scene.collection.objects.link(head)
head.location = (0, -0.14, 2.29)
head.rotation_euler = (radians(-8), radians(-5), radians(3))


def surface(name, point, color, parent=None, mat=fur, n=96, m=64):
    vertices, faces, tints = [], [], []
    for j in range(m + 1):
        for i in range(n):
            u, v = 2 * pi * i / n, j / m
            p = point(u, v)
            vertices.append(p)
            c = color(*p, u, v) if callable(color) else color
            tints.extend((*c, 1))
            if j:
                a, b = (j - 1) * n + i, (j - 1) * n + (i + 1) % n
                faces.append((a, b, b + n, a + n))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    mesh.polygons.foreach_set("use_smooth", [True] * len(faces))
    attr = mesh.color_attributes.new(name="Tint", type="FLOAT_COLOR", domain="POINT")
    attr.data.foreach_set("color", tints)
    mesh.materials.append(mat)
    obj = bpy.data.objects.new(name, mesh)
    scene.collection.objects.link(obj)
    obj.parent = parent
    return obj


def ball(name, center, size, color, parent=None, mat=fur, warp=None, n=80, m=48):
    def point(u, v):
        t = pi * (v - 0.5)
        d = np.array((cos(u) * cos(t), sin(u) * cos(t), sin(t)))
        return center + size * (warp(*d) if warp else d)

    return surface(name, point, color, parent, mat, n, m)


def cord(name, points, radius, color, parent=None, mat=satin, taper=None):
    curve = bpy.data.curves.new(name, "CURVE")
    curve.dimensions = "3D"
    curve.bevel_depth = radius
    curve.bevel_resolution = 4
    spline = curve.splines.new("BEZIER")
    spline.bezier_points.add(len(points) - 1)
    for i, (bp, p) in enumerate(zip(spline.bezier_points, points)):
        bp.co = p
        bp.handle_left_type = bp.handle_right_type = "AUTO"
        bp.radius = taper[i] if taper else 1
    obj = bpy.data.objects.new(name, curve)
    scene.collection.objects.link(obj)
    obj.parent = parent
    solid = mat.copy()
    solid.node_tree.nodes.remove(next(n for n in solid.node_tree.nodes if n.type == "VERTEX_COLOR"))
    solid.node_tree.nodes.get("Principled BSDF").inputs["Base Color"].default_value = (*color, 1)
    curve.materials.append(solid)


def mask(x, y, z, u, v):
    x = abs(x)
    d = min(
        math.hypot(x * 0.85, (z + 0.18) * 1.18), math.hypot(x - 0.48, (z + 0.10) * 1.14) + 0.235
    )
    d += max(0, y + 0.62) * 1.35
    base = blend(seal, cocoa, (d - 0.31) / 0.67)
    base = blend(base, cream, (d - 0.70) / 0.50)
    return blend(
        base, rgb("f0957b"), 0.76 * exp(-(((x - 0.87) / 0.19) ** 2) - ((z + 0.38) / 0.103) ** 2)
    )


ball(
    "Seal point mask",
    np.zeros(3),
    (1.34, 1.01, 1.075),
    mask,
    head,
    warp=lambda x, y, z: np.array([x * (1 - 0.14 * z), y, z]),
    n=256,
    m=144,
)

for side in [-1, 1]:

    def ear(u, v, side=side):
        r = (1 - v) ** 0.43 * (1 - 0.48 * v) * min(1, (v / 0.245) ** 0.5)
        r *= 0.96 + 0.04 * cos(v * pi)
        x = 0.675 + 0.45 * v + side * 0.648 * r * cos(u)
        y = 0.02 - 0.08 * v + 0.372 * r * sin(u)
        y += 0.16 * (1 - v) * max(-sin(u), 0) ** 8
        return side * x, y, 0.19 + 1.37 * v + 0.10 * side * cos(u) * r

    def inner(x, y, z, u, v):
        band = abs(cos(u)) + 0.4 * v
        edge = blend(cocoa, seal, v * 1.3)
        if sin(u) > 0:
            return edge
        return blend(edge, blend(rgb("a7474e"), rgb("f68f80"), v * 1.6), (0.77 - band) * 6)

    surface("Ear", ear, inner, head)

    eye = bpy.data.objects.new("Gaze", None)
    scene.collection.objects.link(eye)
    eye.parent = head
    eye.location = (side * 0.54, -0.872, -0.075)
    eye.rotation_euler[2] = side * 0.37

    def iris(x, y, z, u, v, side=side):
        d = math.hypot(x / 0.335, z / 0.353)
        blue = blend(rgb("39dfff"), rgb("103b92"), (z + 0.29) * 2.5)
        blue *= 1 + 0.10 * sin(52 * math.atan2(x, z))
        blue = blend(blue, ink, (d - 0.797) / 0.123)
        pupil = math.hypot((x + side * 0.036) / 0.218, (z - 0.042) / 0.273)
        return blend(rgb("080b22"), blue, (pupil - 0.95) * 12)

    ball("Blue eye", (0, 0, 0), (0.335, 0.158, 0.353), iris, eye, glass, n=192, m=112)
    for x, z, r in [(-0.099, 0.13, 0.074), (0.077, 0.056, 0.031), (0.125, -0.18, 0.018)]:
        y = -0.158 * sqrt(1 - (x / 0.335) ** 2 - (z / 0.353) ** 2)
        ball("Spark", (x, y - 0.004, z), (r, r * 0.48, r), rgb("fffffa"), eye, shine, n=24, m=16)
    ball("Muzzle", (0.13 * side, -0.917, -0.343), (0.219, 0.136, 0.16), rgb("694033"), head)
    cord(
        "Smile",
        [
            (0, -1.056, -0.318),
            (0.035 * side, -1.056, -0.387),
            (0.122 * side, -1.056, -0.414),
            (0.19 * side, -1.048, -0.374),
        ],
        0.018,
        ink,
        head,
        taper=[1, 1, 1, 0.25],
    )
    for i in range(3):
        z = -0.329 - 0.082 * i
        cord(
            "Whisker",
            [
                (0.794 * side, -0.808, z),
                (1.17 * side, -0.73, z + 0.03 - 0.038 * i),
                ((1.54 - 0.056 * i) * side, -0.61, z + 0.04 - 0.093 * i),
            ],
            0.009,
            rgb("ffe9cd"),
            head,
            taper=[0.2, 1, 0.06],
        )

ball(
    "Nose",
    (0, -1.057, -0.284),
    (0.108, 0.055, 0.073),
    rgb("c16b6a"),
    head,
    satin,
    warp=lambda x, y, z: np.array([x * (1 + 0.41 * z), y, z]),
)

ball(
    "Chest",
    (0, 0.08, 1.003),
    (0.736, 0.647, 0.824),
    cream,
    warp=lambda x, y, z: np.array([x * (1 - 0.24 * z), y * (1 - 0.16 * z), z]),
)
for s in [-1, 1]:
    ball("Haunch", (0.638 * s, 0.04, 0.483), (0.393, 0.456, 0.46), cream)
    ball("Hind paw", (0.76 * s, -0.27, 0.186), (0.257, 0.344, 0.182), rgb("4f2a23"))
    ball(
        "Foreleg",
        (0.322 * s, -0.413, 0.677),
        (0.273, 0.323, 0.59),
        lambda x, y, z, u, v: blend(seal, cream, (z - 0.31) / 0.425),
    )
    ball("Mitten", (0.322 * s, -0.626, 0.213), (0.295, 0.346, 0.211), seal)
    for i in range(-1, 2):
        ball(
            "Toe",
            (0.322 * s + 0.144 * i, -0.832 + 0.03 * i * i, 0.174),
            (0.139, 0.155, 0.134),
            rgb("462821"),
        )

cord(
    "Collar",
    [
        (-0.65, -0.25, 1.32),
        (-0.45, -0.54, 1.233),
        (0, -0.693, 1.165),
        (0.45, -0.54, 1.233),
        (0.65, -0.25, 1.32),
    ],
    0.077,
    rgb("c02327"),
)
ball("Bell", (0, -0.787, 1.025), (0.143, 0.143, 0.143), rgb("ffb733"), mat=gold)
ball("Slot", (0, -0.924, 1.005), (0.029, 0.012, 0.029), ink, mat=satin, n=24, m=16)
cord("Slot", [(0, -0.927, 1.005), (0, -0.912, 0.956), (0, -0.881, 0.926)], 0.009, ink)


def tail(u, v):
    # Sweep a soft tube along a cubic Bezier arc, rounding over the tip.
    t = min(v / 0.83, 1)
    a, b, c, d = [0.65, 0.27], [1.70, 0.045], [2.19, 0.794], [1.72, 1.391]
    p, q, r, s = np.array([a, b, c, d])
    point = (1 - t) ** 3 * p + 3 * (1 - t) ** 2 * t * q + 3 * (1 - t) * t * t * r + t**3 * s
    tangent = (1 - t) ** 2 * (q - p) + 2 * t * (1 - t) * (r - q) + t * t * (s - r)
    tangent /= np.linalg.norm(tangent)
    angle = max(0, (v - 0.83) / 0.17) * pi / 2
    radius = 0.184 + 0.052 * sin(pi * t * 0.76)
    normal = np.array([tangent[1], -tangent[0]])
    x, z = point + radius * (sin(angle) * tangent + cos(angle) * cos(u) * normal)
    return x, 0.27 + radius * sin(u) * cos(angle), z


surface("Tail", tail, lambda x, y, z, u, v: blend(rgb("593024"), seal, v), m=96)


# Fine tapered tufts follow the surface, with a slight downward comb.
rng = np.random.default_rng(17)
fuzz = finish("Down", 0.88, glow=0.20)
# A thin tuft transmits some of the light coming from behind it.
nodes = fuzz.node_tree.nodes
link = fuzz.node_tree.links.new
back = nodes.new("ShaderNodeBsdfTranslucent")
link(next(n for n in nodes if n.type == "VERTEX_COLOR").outputs[0], back.inputs[0])
mix = nodes.new("ShaderNodeMixShader")
mix.inputs[0].default_value = 0.46
link(nodes.get("Principled BSDF").outputs[0], mix.inputs[1])
link(back.outputs[0], mix.inputs[2])
link(mix.outputs[0], nodes.get("Material Output").inputs["Surface"])


def flock(obj, length):
    mesh = obj.data
    mesh.calc_loop_triangles()
    triangles = np.empty(len(mesh.loop_triangles) * 3, dtype=np.int32)
    mesh.loop_triangles.foreach_get("vertices", triangles)
    triangles = triangles.reshape(-1, 3)
    vertices = np.empty(len(mesh.vertices) * 3, dtype=np.float32)
    normals = np.empty_like(vertices)
    mesh.vertices.foreach_get("co", vertices)
    mesh.vertices.foreach_get("normal", normals)
    vertices = vertices.reshape(-1, 3)
    p, q, r = vertices[triangles].transpose(1, 0, 2)
    area = np.linalg.norm(np.cross(q - p, r - p), axis=1) * 0.5
    count = int(area.sum() * 6500)
    indices = triangles[rng.choice(len(area), count, p=area / area.sum())]
    weights = rng.dirichlet([1, 1, 1], count)[:, :, None]

    def sample(array):
        return (array[indices] * weights).sum(1)

    base = sample(vertices)
    normal = sample(normals.reshape(-1, 3))
    axis = np.cross(normal, rng.normal(size=normal.shape))
    width = axis * 0.0013
    direction = normal + 0.28 * axis - (0, 0, 0.35)
    tip = base + direction * length * rng.uniform(0.62, 1.48, (count, 1))
    points = np.stack([base - width, base + width, tip], axis=1).reshape(-1, 3)
    coat = bpy.data.meshes.new("Down")
    coat.vertices.add(3 * count)
    coat.vertices.foreach_set("co", points.astype("f").ravel())
    coat.loops.add(3 * count)
    coat.loops.foreach_set("vertex_index", np.arange(3 * count, dtype="i"))
    coat.polygons.add(count)
    coat.polygons.foreach_set("loop_start", np.arange(0, 3 * count, 3, dtype="i"))
    coat.update()
    coat.polygons.foreach_set("use_smooth", np.ones(count, dtype=bool))
    coat.normals_split_custom_set_from_vertices(np.repeat(normal, 3, axis=0))
    tint = np.empty(len(vertices) * 4, dtype="f")
    mesh.color_attributes["Tint"].data.foreach_get("color", tint)
    colors = sample(tint.reshape(-1, 4))
    colors[:, :3] *= rng.uniform(0.8, 1.22, (count, 1))
    layer = coat.color_attributes.new(name="Tint", type="FLOAT_COLOR", domain="POINT")
    layer.data.foreach_set("color", np.repeat(colors, 3, axis=0).astype("f").ravel())
    coat.materials.append(fuzz)
    down = bpy.data.objects.new("Down", coat)
    scene.collection.objects.link(down)
    down.parent = obj
    down.visible_shadow = False
    down.visible_diffuse = False


if "SMOOTH" not in os.environ:
    for part in list(scene.objects):
        if part.type == "MESH" and part.active_material == fur:
            flock(part, 0.012 if part.name.startswith(("Toe", "Muzzle")) else 0.026)


def aim(obj, target):
    obj.rotation_euler = (Vector(target) - obj.location).to_track_quat("-Z", "Y").to_euler()


def softbox(name, location, size, power, color):
    data = bpy.data.lights.new(name, "AREA")
    data.energy, data.shape, data.size, data.color = power, "DISK", size, color
    obj = bpy.data.objects.new(name, data)
    scene.collection.objects.link(obj)
    obj.location = location
    aim(obj, (0, 0, 2))


softbox("Window", (-3, -4, 6.5), 4.3, 520, (1, 0.86, 0.74))
softbox("Fill", (4, -3, 3), 4, 205, (0.71, 0.82, 1))
softbox("Sun", (2, 2, 5), 3, 570, (1, 0.78, 0.55))
bpy.ops.object.camera_add(location=(0.255, -14, 4.058))
scene.camera = bpy.context.object
scene.camera.data.type = "ORTHO"
scene.camera.data.ortho_scale = 4.245
aim(scene.camera, (0.255, 0, 1.918))
if "BLEND" in os.environ:
    bpy.ops.wm.save_as_mainfile(filepath=os.environ["BLEND"], compress=True)
if __name__ == "__main__":
    bpy.ops.render.render(write_still=True)
