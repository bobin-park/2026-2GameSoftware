"""Export approved packed UV faces at bounded runtime size; preserve all blend sources."""
import bpy,json,hashlib,os
from pathlib import Path

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'SimpleGame/Assets/Models/Monkey_v1'
manifest=json.loads((OUT/'manifest.json').read_text(encoding='utf-8'))
SOURCE=ROOT/manifest['source']
before=hashlib.sha256(SOURCE.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
assert manifest['materials'][2]['object']=='Simple rounded A head'
names=[('blink','Face_Blink_v02'),('happy','Face_Happy_v02'),('happy-blink','Face_HappyBlink_v02'),
       ('hit','Face_Hit_v02'),('death','Face_Death_v02')]
records=[]
for state,name in names:
    original=bpy.data.images[name]
    image=original.copy()
    image.scale(1024,1024)
    image.filepath_raw=str(OUT/f'face-{state}.pending.png')
    image.file_format='PNG'
    image.save()
    output=OUT/f'face-{state}.png'
    os.replace(image.filepath_raw,output)
    records.append(dict(state=state,file=output.name,width=1024,height=1024,
                        source_image=name,sha256=hashlib.sha256(output.read_bytes()).hexdigest()))
assert hashlib.sha256(SOURCE.read_bytes()).hexdigest()==before
report=dict(version=1,source=str(SOURCE.relative_to(ROOT)),source_sha256=before,source_unchanged=True,
            material=2,maps=records,game_runtime_verified=False)
(OUT/'face-manifest.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print('MONKEY_FACES_EXPORTED',len(records),flush=True)
