"""Render saved actions to frames and assemble a labeled MP4 using Blender."""
import bpy
import json
import sys
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Art/Blender/Monkey3D_Animation_v01'
FRAMES = OUT / 'ReviewFrames'
FRAMES.mkdir(exist_ok=True)
manifest = json.loads((OUT / 'manifest.json').read_text(encoding='utf-8'))
bpy.ops.wm.open_mainfile(filepath=str(OUT / 'Woodland_Monkey_Animation_v01.blend'))
scene = bpy.context.scene
rig = bpy.data.objects['Monkey_Rig_v06']
camera = scene.camera
camera.location = (4, -7, 3.6)
camera.rotation_euler = (Vector((0, -.30, 1.02))-camera.location).to_track_quat('-Z', 'Y').to_euler()
camera.data.ortho_scale = 3.85
scene.cycles.samples = 8
scene.render.resolution_x = scene.render.resolution_y = 512
scene.render.resolution_percentage = 100
scene.render.image_settings.media_type = 'IMAGE'
scene.render.image_settings.file_format = 'PNG'
sections = []
for clip in manifest['clips']:
    rig.animation_data.action = bpy.data.actions[clip['action']]
    frame_numbers = list(range(1, clip['end'] if clip['loop'] else clip['end']+1, 2))
    files = []
    for frame in frame_numbers:
        scene.frame_set(frame)
        filename = clip['name'].lower()+'_'+str(frame).zfill(3)+'.png'
        if '--refresh-death' not in sys.argv or clip['name'] == 'Death' or not (FRAMES / filename).exists():
            scene.render.filepath = str(FRAMES / filename)
            bpy.ops.render.render(write_still=True)
        files.append(filename)
    if clip['name'] == 'Death':
        files += [files[-1]]*12
    sections.append({'name': clip['name'], 'files': files})
    print('MONKEY_REVIEW_SECTION', clip['name'], len(files), flush=True)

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
scene.render.filepath = str(OUT / 'motion-review.mp4')
scene.view_settings.view_transform = 'Standard'
editor = scene.sequence_editor_create()
start = 1
for section in sections:
    files = section['files']
    strip = editor.strips.new_image(name=section['name'], filepath=str(FRAMES/files[0]),
                                    channel=1, frame_start=start)
    for filename in files[1:]:
        strip.elements.append(filename)
    title = editor.strips.new_effect(name='label_'+section['name'], type='TEXT', channel=2,
                                     frame_start=start, length=len(files))
    title.text = section['name'].upper()+' | FIRST ANIMATION PASS'
    title.font_size = 19
    title.color = (.96, .92, .80, 1)
    title.location = (.5, .95)
    start += len(files)
scene.frame_start, scene.frame_end = 1, start-1
scene.render.use_sequencer = True
bpy.ops.render.render(animation=True)
movie = bpy.data.movieclips.load(str(OUT / 'motion-review.mp4'))
assert tuple(movie.size) == (512, 512)
assert movie.frame_duration == start-1
(OUT / 'review.json').write_text(json.dumps({'fps': 12, 'frames': start-1,
    'duration_seconds': (start-1)/12, 'native_blender_frames': True,
    'sections': [{'name': item['name'], 'frames': len(item['files'])} for item in sections]},
    indent=2), encoding='utf-8')
print('MONKEY_REVIEW_VIDEO_COMPLETE', start-1, flush=True)
