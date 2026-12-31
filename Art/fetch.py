"""Pose the original Siamese model for a right-facing gallop, pounce and turn."""
import os
import sys
from math import atan2, cos, sin, pi, radians
from pathlib import Path

import bpy
from mathutils import Vector, Matrix
from bpy_extras.object_utils import world_to_camera_view

sys.path.insert(0, str(Path(__file__).resolve().parent))
import siamese as cat

scene = cat.scene
output = cat.ROOT / "build" / "fetch"
output.mkdir(parents=True, exist_ok=True)
scene.render.resolution_x = scene.render.resolution_y = 320
scene.cycles.samples = int(os.getenv("SAMPLES", "48"))
scene.cycles.max_bounces = 3
scene.render.use_persistent_data = True
scene.camera.location.x = 0
cat.aim(scene.camera, (0, 0, 1.918))
parts = list(scene.objects)
original = {o: o.matrix_basis.copy() for o in parts}


def named(name):
    return [o for o in parts if o.name.split(".")[0] == name]


def move(obj, pivot, to, rotation=0, stretch=(1, 1, 1)):
    obj.matrix_basis = (Matrix.Translation(Vector(to)) @ Matrix.Rotation(rotation, 4, "Y")
                        @ Matrix.Diagonal((*stretch, 1)) @ Matrix.Translation(-Vector(pivot))
                        @ original[obj])


def pose(phase, turn, bow):
    # The fore and hind feet pass under the torso in opposite phases.
    lift = turn * (1 - bow)
    bounce = 0.115 * cos(phase) * lift
    chest = Vector((-0.18 * turn, 0.08, 1.003 + bounce + 0.12 * lift - 0.14 * bow))
    lean = 0.56 * turn + 0.28 * bow
    move(named("Chest")[0], (0, 0.08, 1.003), chest, lean, (1, 1, 1 + 0.28 * turn))
    cat.head.location = (0.33 * turn, -0.14 - 0.21 * turn,
                         2.29 - 0.16 * turn + bounce - 0.61 * bow)
    cat.head.rotation_euler = (radians(-8 + 9 * turn + 18 * bow),
                               radians(-5 + 5 * turn + 7 * bow) + bounce * 0.37,
                               radians(32 * turn))
    for name in ("Collar", "Bell", "Slot"):
        for obj in named(name):
            move(obj, (0, 0.08, 1.003), chest + Vector((0.28 * turn, 0, 0)), lean * 0.4)
    move(named("Tail")[0], (0.65, 0.27, 0.27), (-0.65, 0.27, 0.27 + 0.26 * turn + bounce),
         0.10 * sin(phase - 1) * lift + 0.12 * bow, (-0.84, 1, 1))
    for i, s in enumerate((-1, 1)):
        stride = phase + 0.58 * s
        step = sin(stride)
        reach = 0.51 * lift * cos(stride) + 0.30 * bow
        paw = Vector((0.322 * s + 0.4 * turn + reach, -0.626 + s * 0.26 * turn,
                      0.213 + lift * (0.21 + 0.21 * step)))
        shoulder = chest + Vector((0.32 * s + 0.31 * turn, -0.37 + s * 0.22 * turn, 0.16))
        leg = shoulder - paw
        move(named("Foreleg")[i], (0.322 * s, -0.413, 0.677), (shoulder + paw) / 2,
             atan2(leg.x, leg.z), (1, 1, leg.length))
        for obj in [named("Mitten")[i], *named("Toe")[3*i:3*i+3]]:
            move(obj, (0.322 * s, -0.626, 0.213), paw, -0.25 * step * lift)
        hip = Vector((s * (0.638 - 0.31 * turn) - 0.69 * turn, 0.08 + 0.29 * s * turn,
                      0.483 + 0.23 * turn + bounce))
        move(named("Haunch")[i], (0.638 * s, 0.04, 0.483), hip, 0.56 * lift * cos(stride),
             (1 + 0.16 * turn, 1, 1 + 0.32 * turn))
        foot = hip + Vector((-reach * 0.72, -0.19, -0.3 - 0.14 * lift * step - bounce - 0.18 * bow))
        move(named("Hind paw")[i], (0.76 * s, -0.27, 0.186), foot, 0.32 * lift * step,
             (1.13, 1, 1 + 0.32 * turn))


# 8..11 turn from front to running stance, 12..15 dip to grab the plug.
anchors = []
for i in range(16):
    pose(i * pi / 4 if i < 8 else pi / 2, min(1, (i - 8) / 3) if i >= 8 else 1,
         max(0, (i - 11) / 4))
    bpy.context.view_layer.update()
    mouth = cat.head.matrix_world @ Vector((0, -1.056, -0.395))
    p = world_to_camera_view(scene, scene.camera, mouth)
    anchors.append(f"{{{p.x*200:.1f}, {(1-p.y)*200:.1f}}}")
    if str(i) in os.getenv("POSES", " ".join(map(str, range(16)))).split():
        scene.render.filepath = str(output / f"cat{i}.png")
        bpy.ops.render.render(write_still=True)
print("Mouth anchors:", ", ".join(anchors))
