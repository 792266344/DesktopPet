"""Pack the Blender renders as a grid of premade overlays, shared on Windows and macOS."""

from pathlib import Path

import numpy as np
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
RENDERS = ROOT / "build" / "interaction"
TILE = 320  # bottom left 160 points at 2x
atlas = Image.new("RGBA", (8 * TILE, 8 * TILE))


def add(index, layer):
    atlas.paste(layer.crop((0, 400 - TILE, TILE, 400)), (index % 8 * TILE, index // 8 * TILE))


def band(index):
    with Image.open(RENDERS / f"band{index}.png") as image:
        return image.convert("RGBA")


for i in range(19):
    add(i, band(i))

# The two eyelids were rendered simultaneously. Keep only the target eye,
# feathering the patch into the stationary fur outside the eye socket.
y, x = np.ogrid[:400, :400]
for side, (cx, cy) in enumerate([(128, 180), (231, 170)]):
    radius = np.hypot(x - cx, y - cy)
    alpha = Image.fromarray((255 * np.clip((47 - radius) / 9, 0, 1)).astype("uint8"))
    poses = []
    for i in range(6):
        with Image.open(RENDERS / f"eyes{i}.png") as image:
            patch = image.convert("RGBA")
        patch.putalpha(alpha)
        poses.append(patch)
        add(51 + 6 * side + i, Image.alpha_composite(patch, band(0)))
    for i in range(16):
        layer = band(19 + 16 * side + i)
        if i >= 4:
            lid = [2, 5, 5, 5, 5, 5, 5, 4, 3, 3, 4, 5][i - 4]
            layer = Image.alpha_composite(poses[lid], layer)
        add(19 + 16 * side + i, layer)

atlas.save(ROOT / "Assets" / "Interaction.png")
