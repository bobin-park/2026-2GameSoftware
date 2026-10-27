"""Atlas contracts and a native reopen/rerender check for the redrawn attacks."""
import json
from pathlib import Path
import bpy
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "Art/Blender/GrizzlyCutout_v02"
metadata = json.loads((ART / "manifest.json").read_text(encoding="utf-8"))
assert metadata["foot_uv"] == .11328125
assert metadata["world_quad_size"] == 11.4 and metadata["left_facing_horizontal_offset"] == -.76
bpy.ops.wm.open_mainfile(filepath=str(ART / "Woodland_Grizzly_Attack_v02.blend"))
assert len(bpy.data.objects["Grizzly_2D_Rig"].data.bones) == 9
for name in ("V1 skinned pose bake", "Redrawn sweep poses", "Redrawn slam poses"):
    assert bpy.data.objects.get(name) is not None
image = bpy.data.images.load(str(ROOT / "SimpleGame/Assets/Sprites/Grizzly/grizzly-cutout-v2.png"))
assert tuple(image.size) == (2048, 3072)
pixels = np.empty(2048 * 3072 * 4, dtype=np.float32)
image.pixels.foreach_get(pixels)
pixels = pixels.reshape(3072, 2048, 4)
boxes = []
for row in range(12):
    for f in range(8):
        tile = pixels[(11-row)*256:(12-row)*256, f*256:(f+1)*256]
        y, x = np.where(tile[:, :, 3] > .5)
        assert len(x) > 300
        box = (int(x.min()), int(y.min()), int(x.max()), int(y.max()))
        assert min(box[:2]) > 1 and max(box[2:]) < 254, (row, f, box)
        boxes.append(box)
assert boxes[0][1] == 29
# Standing windup must really be much taller than the crouched neutral, not a shifted image.
idle_height = boxes[0][3] - boxes[0][1]
standing = boxes[4*8+7]
assert standing[3] - standing[1] > idle_height * 1.45
# Foot baseline of the 32 redrawn poses must remain within two baked pixels.
attack_feet = [b[1] for b in boxes[16:48]]
assert max(attack_feet) - min(attack_feet) <= 2
scene = bpy.context.scene
scene.frame_set(40)  # Slam windup frame 7 in the editable 96-frame timeline.
scene.render.filepath = str(ART / "native-reopen-check.png")
bpy.ops.render.render(write_still=True)
check = bpy.data.images.load(scene.render.filepath, check_existing=False)
actual = np.empty(256*256*4, dtype=np.float32)
check.pixels.foreach_get(actual)
actual = actual.reshape(256, 256, 4)
expected = pixels[7*256:8*256, 7*256:8*256]
mean_error = float(np.abs(actual-expected).mean())
assert mean_error < .004, ("native timeline differs from baked sheet", mean_error)
print("GRIZZLY_V2_VALIDATION", json.dumps({"frames": 96, "new_attack_poses": 32,
    "standing_height_ratio": (standing[3]-standing[1])/idle_height,
    "attack_foot_drift_px": max(attack_feet)-min(attack_feet),
    "min_border_px": min(min(b[0], b[1], 255-b[2], 255-b[3]) for b in boxes),
    "native_reopen_mean_error": mean_error}), flush=True)
