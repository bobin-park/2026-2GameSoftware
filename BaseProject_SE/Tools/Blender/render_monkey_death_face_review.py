"""Native saved-model review: revised death from two angles, then facial states."""
import bpy
import json
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Art/Blender/Monkey3D_Animation_v02'
FRAMES = OUT / 'ReviewFrames'
FRAMES.mkdir(exist_ok=True)
manifest = json.loads((OUT / 'manifest.json').read_text(encoding='utf-8'))
bpy.ops.wm.open_mainfile(filepath=str(OUT / 'Woodland_Monkey_Animation_v02.blend'))
scene = bpy.context.scene
rig = bpy.data.objects['Monkey_Rig_v06']
scene.cycles.samples = 8
scene.render.resolution_x = scene.render.resolution_y = 512
scene.render.resolution_percentage = 100
scene.render.image_settings.media_type = 'IMAGE'
scene.render.image_settings.file_format = 'PNG'
camera = scene.camera
sections = []
death = next(clip for clip in manifest['clips'] if clip['name'] == 'Death')
specs = [
    ('DEATH FRONT', death['action'], list(range(1, 66, 2)), (4, -7, 3.6), (.45, .05, 1.0), 3.8),
    ('DEATH SIDE', death['action'], list(range(1, 66, 2)), (5, -3, 2.8), (.45, .05, 1.0), 3.8),
    ('FACE', manifest['face_preview'], list(range(1, 98, 2)), (2, -6, 3), (0, -.02, 1.654), 1.78),
]
for label, action_name, frames, location, target, scale in specs:
    rig.animation_data.action = bpy.data.actions[action_name]
    camera.location = location
    camera.rotation_euler = (Vector(target)-camera.location).to_track_quat('-Z', 'Y').to_euler()
    camera.data.ortho_scale = scale
    files = []
    labels = []
    for frame in frames:
        scene.frame_set(frame)
        filename = label.lower().replace(' ', '_')+'_'+str(frame).zfill(3)+'.png'
        scene.render.filepath = str(FRAMES / filename)
        bpy.ops.render.render(write_still=True)
        files.append(filename)
        labels.append(label if label != 'FACE' else ['NEUTRAL / BLINK', 'HAPPY / BLINK', 'HIT', 'DEATH'][min(3, (frame-1)//24)])
    if label != 'FACE':
        files += [files[-1]]*8
        labels += [labels[-1]]*8
    sections.append((files, labels))
    print('DEATH_FACE_REVIEW_SECTION', label, flush=True)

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
scene.render.filepath = str(OUT / 'death-face-review.mp4')
scene.view_settings.view_transform = 'Standard'
editor = scene.sequence_editor_create()
start = 1
for files, labels in sections:
    strip = editor.strips.new_image(name=labels[0], filepath=str(FRAMES/files[0]), channel=1, frame_start=start)
    for filename in files[1:]:
        strip.elements.append(filename)
    run_start = 0
    for index in range(1, len(labels)+1):
        if index == len(labels) or labels[index] != labels[run_start]:
            title = editor.strips.new_effect(name=labels[run_start], type='TEXT', channel=2,
                frame_start=start+run_start, length=index-run_start)
            title.text = labels[run_start]+' | v02'
            title.font_size = 19
            title.color = (.96, .92, .80, 1)
            title.location = (.5, .95)
            run_start = index
    start += len(files)
scene.frame_start, scene.frame_end = 1, start-1
scene.render.use_sequencer = True
bpy.ops.render.render(animation=True)
movie = bpy.data.movieclips.load(str(OUT / 'death-face-review.mp4'))
assert tuple(movie.size) == (512, 512)
assert movie.frame_duration == start-1
(OUT / 'review.json').write_text(json.dumps({'frames': start-1, 'fps': 12,
    'duration_seconds': (start-1)/12, 'native_saved_model': True}, indent=2), encoding='utf-8')
print('MONKEY_DEATH_FACE_VIDEO_COMPLETE', start-1, flush=True)
