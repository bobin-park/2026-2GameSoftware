"""Bind the three village NPC sculpts and share one Blender idle action."""
import json
import math
from pathlib import Path

import bpy
from mathutils import Quaternion, Vector


ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "Art/Blender"
OUT = ART / "VillageNpcIdle_v08"
OUT.mkdir(exist_ok=True)
ASSETS = (
    ("Bear", "VillageBear_Bare_v32", "Continuous bear body", 1.52, .49, .87, 1.18, .30, .91, 1.85, -2.75),
    ("Rabbit", "WhiteRabbit_v21", "Rabbit | continuous biped body", 1.61, .37, .68, .99, .28, .76, 1.92, 0),
    ("Meerkat", "VillageMeerkat_v23", "Meerkat body", 1.414, .34, .67, .90, .19, .83, 1.84, 2.75),
)
FPS = 24
END = 49
MONKEY_PATH = ART / "Monkey3D_Animation_v08/Woodland_Monkey_Animation_v08.blend"
MONKEY_ACTION = "Monkey_Anim_v06_Idle"
NPC_SCALE = {"Bear": 1.0, "Rabbit": .74, "Meerkat": .88}
ARMPIT_FILL = {"Bear": .048, "Rabbit": .085, "Meerkat": .09}
# Center height, vertical falloff, and width correction in unscaled model units.
# The intervals follow the chest and thigh transitions measured in the lowered-arm pose.
FLANK_TRANSITION = {
    "Bear": ((1.27, .38, .023), (.69, .30, .041)),
    "Rabbit": ((1.29, .37, .029), (.83, .29, .014)),
    "Meerkat": ((1.03, .40, .018), (.65, .30, .017)),
}


def smooth(start, end, value):
    t = max(0, min(1, (value - start) / (end - start)))
    return t * t * (3 - 2 * t)


def skeleton(name, shoulder, root_x, elbow, wrist, leg, hip, neck, collection):
    data = bpy.data.armatures.new(name + " skeleton")
    rig = bpy.data.objects.new(name + " | shared NPC rig", data)
    collection.objects.link(rig)
    rig.show_in_front = True
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")

    def bone(label, head, tail, parent=None):
        item = data.edit_bones.new(label)
        item.head, item.tail = head, tail
        item.align_roll(Vector((0, 1, 0)))
        if parent:
            item.parent = data.edit_bones[parent]

    chest = shoulder - .14
    bone("root", (0, 0, 0), (0, 0, .16))
    bone("pelvis", (0, 0, hip - .13), (0, 0, hip + .12), "root")
    bone("spine", (0, 0, hip + .12), (0, 0, chest), "pelvis")
    bone("chest", (0, 0, chest), (0, 0, neck - .12), "spine")
    bone("neck", (0, 0, neck - .12), (0, 0, neck), "chest")
    bone("head", (0, 0, neck), (0, 0, neck + .32), "neck")
    for side, label in ((1, ".L"), (-1, ".R")):
        bone("upper_arm" + label, (side * root_x, 0, shoulder), (side * elbow, 0, shoulder), "chest")
        bone("forearm" + label, (side * elbow, 0, shoulder), (side * wrist, 0, shoulder), "upper_arm" + label)
        bone("hand" + label, (side * wrist, 0, shoulder), (side * (wrist + .20), 0, shoulder), "forearm" + label)
        bone("thigh" + label, (side * leg, 0, hip), (side * leg, -.035, hip * .57), "pelvis")
        bone("shin" + label, (side * leg, -.035, hip * .57), (side * leg, .006, .17), "thigh" + label)
        bone("foot" + label, (side * leg, .006, .17), (side * leg, -.22, .17), "shin" + label)
    bpy.ops.object.mode_set(mode="OBJECT")
    return rig


def skin_body(obj, rig, name, shoulder, arm_root, elbow, wrist, hip, neck):
    obj.vertex_groups.clear()
    groups = {bone.name: obj.vertex_groups.new(name=bone.name) for bone in rig.data.bones}
    shoulder_region = obj.vertex_groups.new(name="Shoulder and armpit transition")
    world = obj.matrix_world.copy()
    to_local = world.to_3x3().inverted()
    flank_transition = FLANK_TRANSITION[name]
    for vertex in obj.data.vertices:
        x, y, z = world @ vertex.co
        reach = abs(x)
        # Extend the underside of the shoulder into the torso as a soft fillet.
        # Keep the outer shoulder, chest front, and elbow outside the edit.
        fillet = smooth(arm_root - .17, arm_root - .015, reach)
        fillet *= 1 - smooth(arm_root + .10, elbow - .045, reach)
        fillet *= smooth(shoulder - .46, shoulder - .27, z)
        fillet *= 1 - smooth(shoulder - .17, shoulder - .045, z)
        fillet *= 1 - smooth(.10, .30, abs(y))
        vertex.co += to_local @ Vector((0, 0, -ARMPIT_FILL[name] * fillet))
        # Fill the front wall of the armpit where it joins the chest.
        chest_join = smooth(arm_root - .21, arm_root - .055, reach)
        chest_join *= 1 - smooth(arm_root + .13, elbow - .035, reach)
        chest_join *= smooth(shoulder - .36, shoulder - .19, z)
        chest_join *= 1 - smooth(shoulder - .065, shoulder + .08, z)
        chest_join *= smooth(-.44, -.24, y) * (1 - smooth(-.10, .035, y))
        vertex.co += to_local @ Vector((0, -.095 * chest_join, -.025 * chest_join))
        suffix = ".L" if x >= 0 else ".R"
        arm = smooth(arm_root - .12, arm_root + .24, reach)
        arm *= smooth(shoulder - .31, shoulder - .15, z)
        arm *= 1 - smooth(shoulder + .14, shoulder + .30, z)
        if name == "Bear":
            # Keep the torso attached to the chest while giving the full arm cross-section
            # one consistent influence as it leaves the shoulder.
            band = smooth(shoulder - .33, shoulder - .18, z)
            band *= 1 - smooth(shoulder + .17, shoulder + .33, z)
            band *= 1 - smooth(.16, .32, abs(y))
            distal = smooth(.61, .78, reach)
            arm = smooth(.39, .70, reach) * (band + (1 - band) * distal)
        # Blend the measured corrections over the full height of the side wall.
        offset = sum(delta * (1 - smooth(0, radius, abs(z - center))) ** 2
                     for center, radius, delta in flank_transition)
        side_wall = smooth(.12, arm_root * .88, reach)
        side_wall *= 1 - smooth(arm_root + .12, elbow, reach)
        width = math.copysign(1, x) * offset * side_wall * (1 - arm) ** 2
        vertex.co += to_local @ Vector((width, 0, 0))
        shoulder_weight = smooth(arm_root - .18, arm_root - .04, reach)
        shoulder_weight *= 1 - smooth(arm_root + .18, elbow - .025, reach)
        shoulder_weight *= smooth(shoulder - .46, shoulder - .24, z)
        shoulder_weight *= 1 - smooth(shoulder + .13, shoulder + .28, z)
        if shoulder_weight > 0:
            shoulder_region.add([vertex.index], shoulder_weight, "REPLACE")
        forearm = smooth(elbow - .11, elbow + .11, reach)
        hand = smooth(wrist - .08, wrist + .10, reach)
        lower = (1 - smooth(hip - .20, hip + .08, z)) * (1 - arm)
        tail = 0
        if name == "Meerkat":
            tail = smooth(.29, .54, y) * (1 - smooth(.65, .9, z))
        upper = (1 - arm - lower) * (1 - tail)
        head = smooth(neck - .12, neck + .14, z)
        chest = smooth(shoulder - .34, shoulder - .07, z)
        spine = smooth(hip - .05, hip + .29, z)
        foot = 1 - smooth(.19, .30, z)
        shin = 1 - smooth(hip * .57 - .12, hip * .57 + .12, z)
        weights = {
            "upper_arm" + suffix: arm * (1 - forearm),
            "forearm" + suffix: arm * forearm * (1 - hand),
            "hand" + suffix: arm * forearm * hand,
            "foot" + suffix: lower * (1 - tail) * foot,
            "shin" + suffix: lower * (1 - tail) * (1 - foot) * shin,
            "thigh" + suffix: lower * (1 - tail) * (1 - foot) * (1 - shin),
            "head": upper * head,
            "chest": upper * (1 - head) * chest,
            "spine": upper * (1 - head) * (1 - chest) * spine,
            "pelvis": upper * (1 - head) * (1 - chest) * (1 - spine) + tail,
        }
        total = sum(weights.values())
        for label, weight in weights.items():
            if weight > 0:
                groups[label].add([vertex.index], weight / total, "REPLACE")
    modifier = obj.modifiers.new("NPC deformation", "ARMATURE")
    modifier.object = rig
    modifier.use_deform_preserve_volume = True
    obj.parent = rig
    obj.matrix_world = world
    if name == "Bear":
        region = obj.vertex_groups.new(name="Bear idle corrective region")
        for vertex in obj.data.vertices:
            x, y, z = world @ vertex.co
            weight = smooth(.23, .43, z) * (1 - smooth(1.69, 1.91, z))
            weight *= 1 - smooth(1.06, 1.20, abs(x))
            if weight > 0:
                region.add([vertex.index], weight, "REPLACE")
        corrective = obj.modifiers.new("Soften bear pose deformation", "CORRECTIVE_SMOOTH")
        corrective.vertex_group = region.name
        corrective.smooth_type = "LENGTH_WEIGHTED"
        corrective.iterations = 20
        corrective.factor = .65
    shoulder_finish = obj.modifiers.new("Round the shoulder into the torso", "CORRECTIVE_SMOOTH")
    shoulder_finish.vertex_group = shoulder_region.name
    shoulder_finish.smooth_type = "LENGTH_WEIGHTED"
    shoulder_finish.use_only_smooth = True
    shoulder_finish.iterations = 44
    shoulder_finish.factor = .72


def attach(obj, rig, name):
    world = obj.matrix_world.copy()
    center = sum((world @ Vector(point) for point in obj.bound_box), Vector()) / 8
    suffix = ".L" if center.x >= 0 else ".R"
    if obj.name.startswith(("Fore claw", "Finger claw", "Palm pad")):
        bone = "hand" + suffix
    elif obj.name.startswith(("Hind claw", "Toe claw", "Sole pad")):
        bone = "foot" + suffix
    elif obj.name.startswith("Round white tail"):
        bone = "pelvis"
    else:
        bone = "head"
    obj.parent = rig
    obj.parent_type = "BONE"
    obj.parent_bone = bone
    bpy.context.view_layer.update()
    obj.matrix_world = world


def aim_bone(rest, direction, palm=None, twist_weight=1):
    forward = Vector((0, 1, 0))
    orientation = (rest @ forward).rotation_difference(direction) @ rest
    if palm is not None:
        local_palm, facing = palm
        actual = orientation @ local_palm
        actual -= direction * actual.dot(direction)
        facing -= direction * facing.dot(direction)
        twist = math.atan2(direction.dot(actual.cross(facing)), actual.dot(facing))
        orientation = Quaternion(direction, twist_weight * twist) @ orientation
    return orientation


def player_idle(rigs):
    scene = bpy.context.scene
    with bpy.data.libraries.load(str(MONKEY_PATH), link=False) as (source, target):
        target.objects = [name for name in source.objects if name == "Monkey_Rig_v06"]
        target.actions = [MONKEY_ACTION]
    player = target.objects[0]
    scene.collection.objects.link(player)
    source_action = target.actions[0]
    assert tuple(source_action.frame_range) == (1, END)
    player.animation_data.use_nla = False
    player.animation_data.action = source_action
    player.animation_data.action_slot = source_action.slots[0]

    action = bpy.data.actions.new("Village NPC | Player Idle")
    action.use_fake_user = True
    action.use_frame_range = True
    action.frame_start, action.frame_end = 1, END
    for rig in rigs:
        data = rig.animation_data_create()
        data.action = action
        data.action_slot = action.slots.new("OBJECT", rig.name.split()[0])
        for bone in rig.pose.bones:
            bone.rotation_mode = "QUATERNION"

    source_bones = player.pose.bones
    previous = {}
    for frame in range(1, END + 1):
        scene.frame_set(1 if frame == END else frame)
        player_root = source_bones["root"]
        root_offset = player_root.bone.matrix_local.to_3x3() @ player_root.location
        for rig in rigs:
            bones = rig.pose.bones
            posed = {}

            def set_pose(name, rotation, location=None, absolute=False):
                bone = bones[name]
                rest = bone.bone.matrix_local
                parent_args = {}
                base = rest
                if bone.parent:
                    parent_rest = bone.parent.bone.matrix_local
                    parent_pose = posed[bone.parent.name]
                    parent_args = {"parent_matrix": parent_pose, "parent_matrix_local": parent_rest}
                    base = parent_pose @ parent_rest.inverted() @ rest
                if absolute:
                    rotation = base.to_quaternion().inverted() @ rotation
                key = (rig.name, name)
                if key in previous:
                    rotation.make_compatible(previous[key])
                previous[key] = rotation.copy()
                bone.rotation_quaternion = rotation
                bone.location = location if location is not None else Vector((0, 0, 0))
                posed[name] = bone.bone.convert_local_to_pose(bone.matrix_basis, rest, **parent_args)
                bone.keyframe_insert("rotation_quaternion", frame=frame, group=name)
                if location is not None:
                    bone.keyframe_insert("location", frame=frame, group=name)

            set_pose("root", Quaternion(), bones["root"].bone.matrix_local.to_3x3().inverted() @ root_offset)
            for name in ("pelvis", "spine", "chest", "neck", "head"):
                src = source_bones[name]
                dst = bones[name]
                axes = dst.bone.matrix_local.to_quaternion().inverted() @ src.bone.matrix_local.to_quaternion()
                set_pose(name, axes @ src.matrix_basis.to_quaternion() @ axes.inverted())

            for side, suffix, source_suffix in ((1, ".L", "_R"), (-1, ".R", "_L")):
                palm_normal = Vector((0, 0, -1) if rig.name.startswith("Meerkat") else (0, -1, 0))
                for limb in ("upper_arm", "forearm", "hand"):
                    name = limb + suffix
                    src = source_bones[limb + source_suffix]
                    direction = (src.tail - src.head).normalized()
                    rest = bones[name].bone.matrix_local.to_quaternion()
                    palm = None if limb == "upper_arm" else (
                        rest.inverted() @ palm_normal, Vector((-side, 0, 0)))
                    twist_weight = .60 if limb == "forearm" else 1
                    set_pose(name, aim_bone(rest, direction, palm, twist_weight), absolute=True)

                # Solve the NPC's own leg lengths against its planted rest ankle.
                thigh = bones["thigh" + suffix]
                shin = bones["shin" + suffix]
                foot = bones["foot" + suffix]
                hip = posed["pelvis"] @ bones["pelvis"].bone.matrix_local.inverted() @ thigh.bone.head_local
                ankle = foot.bone.head_local
                axis = (ankle - hip).normalized()
                distance = (ankle - hip).length
                projection = (thigh.length ** 2 - shin.length ** 2 + distance ** 2) / (2 * distance)
                bend = math.sqrt(max(0, thigh.length ** 2 - projection ** 2))
                source_knee = source_bones["shin" + source_suffix].head
                source_hip = source_bones["thigh" + source_suffix].head
                pole = (source_knee - source_hip).normalized()
                pole = (pole - axis * pole.dot(axis)).normalized()
                knee = hip + axis * projection + pole * bend
                set_pose(thigh.name, aim_bone(thigh.bone.matrix_local.to_quaternion(),
                                             (knee - hip).normalized()), absolute=True)
                set_pose(shin.name, aim_bone(shin.bone.matrix_local.to_quaternion(),
                                            (ankle - knee).normalized()), absolute=True)
                set_pose(foot.name, foot.bone.matrix_local.to_quaternion(), absolute=True)
                assert (posed[foot.name].translation - ankle).length < .0001, rig.name

    for layer in action.layers:
        for strip in layer.strips:
            for slot in action.slots:
                for curve in strip.channelbag(slot).fcurves:
                    for point in curve.keyframe_points:
                        point.interpolation = "LINEAR"
                    curve.modifiers.new("CYCLES")
    bpy.data.objects.remove(player, do_unlink=True)
    bpy.data.actions.remove(source_action)
    return action

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
rigs, bodies, audit = [], [], []
for name, version, body_name, shoulder, arm_root, elbow, wrist, leg, hip, neck, shift in ASSETS:
    path = ART / version / (version + ".blend")
    with bpy.data.libraries.load(str(path), link=False) as (source, target):
        target.objects = [label for label in source.objects if not label.startswith("Review floor")]
    objects = [obj for obj in target.objects if obj.type in {"MESH", "CURVE"} and
               obj.name != "Ground" and not obj.name.startswith(("Floor", "Backdrop"))]
    collection = bpy.data.collections.new(name)
    scene.collection.children.link(collection)
    for obj in objects:
        collection.objects.link(obj)
    bpy.context.view_layer.update()
    primary = next(obj for obj in objects if obj.name == body_name)
    audit.append({"npc": name, "source": version, "source_armatures": 0,
                  "source_actions": 0, "source_vertex_groups": [group.name for group in primary.vertex_groups],
                  "body_vertices": len(primary.data.vertices)})
    rig = skeleton(name, shoulder, arm_root, elbow, wrist, leg, hip, neck, collection)
    bpy.context.view_layer.update()
    skin_body(primary, rig, name, shoulder, arm_root, elbow, wrist, hip, neck)
    for obj in objects:
        if obj != primary:
            attach(obj, rig, name)
    rig.location.x = shift
    rig.scale = (NPC_SCALE[name],) * 3
    audit[-1]["uniform_scale"] = NPC_SCALE[name]
    rigs.append(rig)
    bodies.append(primary)

action = player_idle(rigs)
assert all(rig.animation_data.action == action for rig in rigs)
assert all(list(rig.data.bones.keys()) == list(rigs[0].data.bones.keys()) for rig in rigs)

scene.render.fps = FPS
scene.frame_start, scene.frame_end = 1, END - 1
for frame, description in ((1, "Idle start"), (13, "Breath"), (25, "Weight shift"), (END, "Loop seam")):
    scene.timeline_markers.new(description, frame=frame)


def evaluated_points(frame):
    scene.frame_set(frame)
    graph = bpy.context.evaluated_depsgraph_get()
    return [[obj.matrix_world @ vertex.co for vertex in obj.evaluated_get(graph).data.vertices]
            for obj in bodies]


start = evaluated_points(1)
middle = evaluated_points(25)
end = evaluated_points(END)
for info, first, mid, last, body in zip(audit, start, middle, end, bodies):
    drift = max((a - b).length for a, b in zip(first, last))
    ground = max((a - b).length for a, b in zip(first, mid) if a.z < .12)
    movement = max((a - b).length for a, b in zip(first, mid))
    joint_groups = {group.index for group in body.vertex_groups if group.name in rigs[0].data.bones}
    error = max(abs(sum(group.weight for group in v.groups if group.group in joint_groups) - 1)
                for v in body.data.vertices)
    assert drift < 1e-5 and ground < .012 and movement > .003 and error < 1e-5, (info, drift, ground, movement, error)
    info.update(loop_seam_drift=drift, planted_foot_drift=ground, peak_sample_motion=movement,
                max_weight_error=error)

# Verify that forearm flexion points forward and the palms turn inward throughout the loop.
for info, rig in zip(audit, rigs):
    palm_alignment = []
    elbow_flexion = []
    for frame in range(1, END + 1, 4):
        scene.frame_set(frame)
        for side, suffix in ((1, ".L"), (-1, ".R")):
            upper = rig.pose.bones["upper_arm" + suffix]
            forearm = rig.pose.bones["forearm" + suffix]
            hand = rig.pose.bones["hand" + suffix]
            source_palm = Vector((0, 0, -1) if info["npc"] == "Meerkat" else (0, -1, 0))
            rest_palm = hand.bone.matrix_local.to_3x3().inverted() @ source_palm
            normal = (hand.matrix.to_3x3() @ rest_palm).normalized()
            palm_alignment.append(normal.dot(Vector((-side, 0, 0))))
            upper_axis = (upper.tail - upper.head).normalized()
            forearm_axis = (forearm.tail - forearm.head).normalized()
            elbow_flexion.append(upper_axis.y - forearm_axis.y)
    info["min_inward_palm_alignment"] = min(palm_alignment)
    info["min_forward_forearm_flexion"] = min(elbow_flexion)
    assert min(palm_alignment) > .75 and min(elbow_flexion) > .07, info

bpy.ops.mesh.primitive_plane_add(size=200, location=(0, 0, -.018))
floor = bpy.context.object
floor.name = "Review floor"
material = bpy.data.materials.new("Neutral studio floor")
material.diffuse_color = (.20, .22, .24, 1)
floor.data.materials.append(material)
scene.world = bpy.data.worlds.new("Soft studio ambience")
scene.world.use_nodes = True
scene.world.node_tree.nodes["Background"].inputs[0].default_value = (.52, .59, .72, 1)
scene.world.node_tree.nodes["Background"].inputs[1].default_value = .55
for label, position, power, size in (
    ("Soft key", (-3.8, -5, 7), 1600, 6), ("Fill", (4, -4, 4.6), 850, 5),
    ("Rim", (0, 5, 6), 1400, 6),
):
    lamp = bpy.data.lights.new(label, "AREA")
    lamp.energy, lamp.size = power, size
    obj = bpy.data.objects.new(label, lamp)
    scene.collection.objects.link(obj)
    obj.location = position
    obj.rotation_euler = (Vector((0, 0, 1.4)) - obj.location).to_track_quat("-Z", "Y").to_euler()

bpy.ops.object.camera_add(location=(1.5, -14, 5.15))
camera = bpy.context.object
camera.rotation_euler = (Vector((0, 0, 1.75)) - camera.location).to_track_quat("-Z", "Y").to_euler()
camera.data.type = "ORTHO"
camera.data.ortho_scale = 8.9
scene.camera = camera
scene.render.engine = "CYCLES"
scene.cycles.samples = 16
scene.cycles.use_denoising = True
scene.render.resolution_x, scene.render.resolution_y = 1380, 740
scene.render.image_settings.file_format = "PNG"
scene.frame_set(1)
bpy.ops.object.select_all(action="DESELECT")
bpy.context.view_layer.objects.active = rigs[1]
rigs[1].select_set(True)
for area in bpy.context.screen.areas:
    if area.type == "VIEW_3D":
        area.spaces.active.region_3d.view_perspective = "CAMERA"
bpy.context.preferences.filepaths.save_version = 0
scene.render.filepath = str(OUT / "Shared_Idle.png")
source = OUT / "VillageNpcIdle_v08.blend"
bpy.ops.wm.save_as_mainfile(filepath=str(source))
bpy.ops.render.render(write_still=True)
scene.frame_set(25)
scene.render.filepath = str(OUT / "Shared_Idle_Breath.png")
bpy.ops.render.render(write_still=True)
bpy.ops.wm.open_mainfile(filepath=str(source))
loaded = [obj for obj in bpy.context.scene.objects if obj.type == "ARMATURE"]
assert len(loaded) == 3 and len({obj.animation_data.action for obj in loaded}) == 1
(OUT / "rig_validation.json").write_text(json.dumps({
    "frames": [1, END - 1], "loop_seam": END, "fps": FPS,
    "shared_action": loaded[0].animation_data.action.name,
    "source_action": MONKEY_ACTION,
    "joint_names": list(loaded[0].data.bones.keys()), "models": audit,
}, indent=2) + "\n", encoding="utf-8")
print("SHARED_NPC_IDLE_READY", flush=True)

# Append the player for the comparison render only, with its own idle action and native scale.
scene = bpy.context.scene
with bpy.data.libraries.load(str(MONKEY_PATH), link=False) as (source, target):
    target.objects = [label for label in source.objects if not label.startswith(("Preview", "PREVIEW"))]
    target.actions = [MONKEY_ACTION]
    comparison = target

monkey = bpy.data.collections.new("Monkey scale reference")
scene.collection.children.link(monkey)
root = bpy.data.objects.new("Monkey comparison placement", None)
monkey.objects.link(root)
monkey_objects = [obj for obj in comparison.objects if obj.type in {"MESH", "ARMATURE"}]
for obj in monkey_objects:
    monkey.objects.link(obj)
bpy.context.view_layer.update()
for obj in monkey_objects:
    if obj.parent is None:
        world = obj.matrix_world.copy()
        obj.parent = root
        obj.matrix_world = world
monkey_rig = next(obj for obj in monkey_objects if obj.type == "ARMATURE")
monkey_idle = comparison.actions[0]
monkey_rig.animation_data.use_nla = False
monkey_rig.animation_data.action = monkey_idle
monkey_rig.animation_data.action_slot = monkey_idle.slots[0]
scene.frame_set(1)

graph = bpy.context.evaluated_depsgraph_get()
monkey_bottom = min((evaluated.matrix_world @ vertex.co).z for obj in monkey_objects
                    if obj.type == "MESH" for evaluated in (obj.evaluated_get(graph),)
                    for vertex in evaluated.data.vertices)
root.location = (4.35, 0, -monkey_bottom)
for rig in loaded:
    rig.location.x = {"Bear": -4.15, "Rabbit": -1.40, "Meerkat": 1.38}[rig.name.split(" ")[0]]

camera = scene.camera
target = Vector((.08, 0, 1.32))
camera.location = target + Vector((.25, -16, 1.9))
camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
camera.data.ortho_scale = 11.65
scene.render.resolution_x, scene.render.resolution_y = 1600, 690
scene.render.filepath = str(OUT / "Npc_Size_Comparison.png")
bpy.ops.render.render(write_still=True)
print("NPC_SIZE_COMPARISON_READY", flush=True)
