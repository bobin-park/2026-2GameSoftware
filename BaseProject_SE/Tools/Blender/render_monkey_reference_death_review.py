"""Native saved v05 death review from front and side, without altering source art."""
import bpy
import json
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Art/Blender/Monkey3D_Animation_v05'
FRAMES = OUT / 'ReviewFrames'
FRAMES.mkdir(exist_ok=True)
manifest = json.loads((OUT / 'manifest.json').read_text(encoding='utf-8'))
death = next(clip for clip in manifest['clips'] if clip['name'] == 'Death')
bpy.ops.wm.open_mainfile(filepath=str(OUT / 'Woodland_Monkey_Animation_v05.blend'))
scene = bpy.context.scene
rig = bpy.data.objects['Monkey_Rig_v06']
rig.animation_data.action = bpy.data.actions[death['action']]
scene.cycles.samples = 8
scene.render.resolution_x = scene.render.resolution_y = 512
scene.render.resolution_percentage = 100
scene.render.image_settings.media_type = 'IMAGE'
scene.render.image_settings.file_format = 'PNG'
sections = []
for label, location in [('KNEEL AND COLLAPSE - FRONT', (4, -7, 3.6)), ('KNEEL AND COLLAPSE - SIDE', (6, -.5, 3))]:
    camera = scene.camera
    camera.location = location
    camera.rotation_euler = (Vector((0, -.55, .85))-camera.location).to_track_quat('-Z', 'Y').to_euler()
    camera.data.ortho_scale = 3.8
    files = []
    for frame in range(1, 80, 2):
        scene.frame_set(frame)
        filename = ('front_' if label.endswith('FRONT') else 'side_')+str(frame).zfill(3)+'.png'
        scene.render.filepath = str(FRAMES / filename)
        bpy.ops.render.render(write_still=True)
        files.append(filename)
    files += [files[-1]]*8
    sections.append((label, files))
    print('FORWARD_REVIEW_SECTION', label, flush=True)

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.resolution_x = scene.render.resolution_y = 512
scene.render.resolution_percentage = 100
scene.render.fps = 12
scene.render.image_settings.media_type = 'VIDEO'
scene.render.image_settings.color_mode = 'RGB'
scene.render.ffmpeg.format = 'MPEG4'
scene.render.ffmpeg.codec = 'H264'
scene.render.ffmpeg.constant_rate_factor = 'HIGH'
scene.render.filepath = str(OUT / 'reference-death-review.mp4')
scene.view_settings.view_transform = 'Standard'
editor = scene.sequence_editor_create()
start = 1
for label, files in sections:
    strip = editor.strips.new_image(name=label, filepath=str(FRAMES/files[0]), channel=1, frame_start=start)
    for filename in files[1:]:
        strip.elements.append(filename)
    title = editor.strips.new_effect(name=label, type='TEXT', channel=2, frame_start=start, length=len(files))
    title.text = label+' | v05'
    title.font_size = 17
    title.color = (.96, .92, .80, 1)
    title.location = (.5, .95)
    start += len(files)
scene.frame_start, scene.frame_end = 1, start-1
scene.render.use_sequencer = True
bpy.ops.render.render(animation=True)
movie = bpy.data.movieclips.load(str(OUT / 'reference-death-review.mp4'))
assert tuple(movie.size) == (512, 512) and movie.frame_duration == start-1
(OUT / 'review.json').write_text(json.dumps({'frames': start-1, 'fps': 12,
    'duration_seconds': (start-1)/12, 'native_saved_model': True}, indent=2), encoding='utf-8')
print('MONKEY_FORWARD_VIDEO_COMPLETE', start-1, flush=True)
