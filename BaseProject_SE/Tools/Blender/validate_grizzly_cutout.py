"""Read-only Blender rig and baked-frame checks. Does not validate the game runtime."""
import json
from pathlib import Path
import bpy
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "Art/Blender/GrizzlyCutout_v01"
bpy.ops.wm.open_mainfile(filepath=str(ART / "Woodland_Grizzly_Cutout_v01.blend"))
rig = bpy.data.objects["Grizzly_2D_Rig"]
assert len(rig.data.bones) == 9
assert len([a for a in bpy.data.actions if a.name.startswith("Grizzly_")]) == 12
manifest = json.loads((ART / "manifest.json").read_text(encoding="utf-8"))
image = bpy.data.images.load(str(ROOT / "SimpleGame/Assets/Sprites/Grizzly/grizzly-cutout-v1.png"))
assert tuple(image.size) == (2048, 3072)
pixels = np.empty(2048 * 3072 * 4, dtype=np.float32)
image.pixels.foreach_get(pixels)
pixels = pixels.reshape(3072, 2048, 4)
boxes = []
for row in range(12):
    for frame in range(8):
        tile = pixels[(11-row)*256:(12-row)*256, frame*256:(frame+1)*256]
        yy, xx = np.where(tile[:, :, 3] > .5)
        assert len(xx) > 1000
        box = [int(xx.min()), int(yy.min()), int(xx.max()), int(yy.max())]
        assert min(box[:2]) > 1 and max(box[2:]) < 254, (row, frame, box)
        boxes.append(box)
assert abs(boxes[0][1] / 256 - .1796875) <= 1 / 256, "Update the runtime foot anchor for a changed canvas"
print("GRIZZLY_VALIDATION", json.dumps({"bones": 9, "actions": 12, "frames": 96,
    "dimensions": [2048, 3072], "idle_bottom_uv": boxes[0][1] / 256,
    "min_border_pixels": min(min(b[0], b[1], 255-b[2], 255-b[3]) for b in boxes),
    "packed_images": len([i for i in bpy.data.images if i.packed_file])}), flush=True)
