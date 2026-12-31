"""Pack the sixteen Blender poses, in playback order, at 1.6x logical size."""
from pathlib import Path
from PIL import Image

root = Path(__file__).resolve().parents[1]
atlas = Image.new("RGBA", (1280, 1280))
for i in range(16):
    with Image.open(root / "build" / "fetch" / f"cat{i}.png") as pose:
        atlas.paste(pose, (320 * (i % 4), 320 * (i // 4)))
atlas.save(root / "Assets/Fetch.png")
