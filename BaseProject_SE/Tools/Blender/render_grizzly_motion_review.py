"""Assemble a labeled MP4 review in Blender's native video sequencer."""
from pathlib import Path
import sys
import bpy

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "Art/Blender/GrizzlyCutout_v01"
if "--" in sys.argv:
    ART = (ROOT / sys.argv[sys.argv.index("--") + 1]).resolve()
    assert ART.is_relative_to(ROOT / "Art/Blender")
pass_name = "REDRAWN ATTACK PASS 2" if ART.name.endswith("v02") else "2D CUTOUT PASS 1"
CLIPS = ["idle", "walk", "sweep_windup", "sweep_strike", "slam_windup", "slam_strike",
         "leap_windup", "leap_strike", "recovery", "roar", "hit", "death"]
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.resolution_x = scene.render.resolution_y = 512
scene.render.resolution_percentage = 100
scene.render.fps = 8
scene.render.image_settings.media_type = "VIDEO"
scene.render.ffmpeg.format = "MPEG4"
scene.render.ffmpeg.codec = "H264"
scene.render.ffmpeg.constant_rate_factor = "HIGH"
scene.render.image_settings.color_mode = "RGB"
scene.render.filepath = str(ART / "motion-review.mp4")
scene.view_settings.view_transform = "Standard"
editor = scene.sequence_editor_create()
strips = editor.strips
background = strips.new_effect(name="Neutral woodland review background", type="COLOR", channel=1,
                               frame_start=1, length=192)
background.color = (.16, .20, .13)
for index, clip in enumerate(CLIPS):
    start = 1 + index * 16
    image = strips.new_image(name=clip, filepath=str(ART / "Frames" / (clip + "_00.png")),
                             channel=2, frame_start=start)
    for frame in list(range(1, 8)) + list(range(8)):
        image.elements.append(clip + "_%02d.png" % frame)
    image.blend_type = "ALPHA_OVER"
    image.transform.scale_x = image.transform.scale_y = 2
    title = strips.new_effect(name="label_" + clip, type="TEXT", channel=3,
                              frame_start=start, length=16)
    title.text = clip.replace("_", " ").upper() + "  |  " + pass_name
    title.font_size = 20
    title.location = (.5, .94)
    title.color = (.95, .89, .75, 1)
scene.frame_start, scene.frame_end = 1, 192
scene.render.use_sequencer = True
bpy.ops.render.render(animation=True)
print("GRIZZLY_MOTION_VIDEO_READY", scene.render.filepath, flush=True)
movie = bpy.data.movieclips.load(str(ART / "motion-review.mp4"))
assert tuple(movie.size) == (512, 512) and movie.frame_duration == 192
scene.frame_set(77)
scene.render.image_settings.media_type = "IMAGE"
scene.render.image_settings.file_format = "PNG"
scene.render.filepath = str(ART / "motion-review-frame.png")
bpy.ops.render.render(write_still=True)
print("GRIZZLY_VIDEO_VALIDATED", movie.frame_duration, tuple(movie.size), flush=True)
