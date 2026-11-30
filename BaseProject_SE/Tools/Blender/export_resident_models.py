"""Export the three resident meshes from the shared Idle scene."""
from pathlib import Path
import struct
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_scorpion_runtime import checksum, to_game

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / "SimpleGame/Assets/Models/Environment_v2"
SOURCE = ROOT / "Art/Blender/VillageNpcIdle_v08/VillageNpcIdle_v08.blend"
MOUTH = {
    "Bear": (1.980, .161, .048, .022),
    "Rabbit": (1.523, .100, .028, .017),
    "Meerkat": (1.582, .105, .031, .019),
}


def smile_surface(name, rig, graph):
    height, half_width, depth, corners = MOUTH[name]
    points = []
    for index in range(25):
        t = (index - 12) / 12
        x = t * half_width
        upper = height + corners * t * t
        lower = upper - depth * (1 - t * t)
        for z in (lower, upper):
            start = Vector((rig.location.x + x, -1.6, z))
            hit, point, _, _, _, _ = bpy.context.scene.ray_cast(graph, start, Vector((0, 1, 0)))
            assert hit and point.y < -.25, (name, x, z)
            point.y -= .012
            points.append(point)
    faces = [(i, i + 2, i + 3, i + 1) for i in range(0, 48, 2)]
    mesh = bpy.data.meshes.new(name + " smile")
    mesh.from_pydata(points, [], faces)
    material = bpy.data.materials.new(name + " warm smile")
    material.diffuse_color = (.024, .008, .007, 1)
    material.use_nodes = True
    shader = material.node_tree.nodes.get("Principled BSDF")
    shader.inputs["Base Color"].default_value = material.diffuse_color
    shader.inputs["Roughness"].default_value = .7
    mesh.materials.append(material)
    smile = bpy.data.objects.new(mesh.name, mesh)
    bpy.data.collections[name].objects.link(smile)
    return smile


def bake_coat(obj, evaluated, graph):
    """Capture the authored Base Color, including named masks and procedural pigments."""
    mesh = bpy.data.meshes.new_from_object(evaluated, preserve_all_data_layers=True, depsgraph=graph)
    sample = bpy.data.objects.new("Resident pigment bake", mesh)
    bpy.context.scene.collection.objects.link(sample)
    sample.matrix_world = evaluated.matrix_world.copy()
    materials = []
    try:
        for i, source in enumerate(list(mesh.materials)):
            material = source.copy()
            materials.append(material)
            mesh.materials[i] = material
            nodes = material.node_tree.nodes
            shader = next(n for n in nodes if n.type == "BSDF_PRINCIPLED")
            base = shader.inputs["Base Color"]
            emission = nodes.new("ShaderNodeEmission")
            if base.is_linked:
                material.node_tree.links.new(base.links[0].from_socket, emission.inputs["Color"])
            else:
                emission.inputs["Color"].default_value = base.default_value
            output = next(n for n in nodes if n.type == "OUTPUT_MATERIAL" and n.is_active_output)
            material.node_tree.links.new(emission.outputs[0], output.inputs["Surface"])
        layer = mesh.color_attributes.new("Runtime pigment", "FLOAT_COLOR", "CORNER")
        mesh.color_attributes.active_color = layer
        bpy.ops.object.select_all(action="DESELECT")
        sample.select_set(True)
        bpy.context.view_layer.objects.active = sample
        bpy.context.scene.render.engine = "CYCLES"
        bpy.context.scene.cycles.samples = 1
        bpy.ops.object.bake(type="EMIT", target="VERTEX_COLORS")
        colors = [tuple(min(1., max(0., c)) ** (1 / 2.2) for c in entry.color[:3]) for entry in layer.data]
        assert any(max(rgb) > .01 for rgb in colors), obj.name
        return colors
    finally:
        bpy.data.objects.remove(sample, do_unlink=True)
        bpy.data.meshes.remove(mesh)
        for material in materials:
            bpy.data.materials.remove(material)

def export_resident(name, cold=False):
    objects = [obj for obj in bpy.data.collections[name].objects if obj.type == "MESH"]
    rig = next(obj for obj in bpy.data.collections[name].objects if obj.type == "ARMATURE")
    graph = bpy.context.evaluated_depsgraph_get()
    for obj in objects:
        faces = len(obj.evaluated_get(graph).data.polygons)
        if faces > 800 and not obj.modifiers.get("Runtime mesh budget"):
            reduction = obj.modifiers.new("Runtime mesh budget", "DECIMATE")
            reduction.ratio = min(1, 900 / faces)
    bpy.context.view_layer.update()
    graph = bpy.context.evaluated_depsgraph_get()
    rows = []
    for obj in objects:
        evaluated = obj.evaluated_get(graph)
        shaders = [next((n for n in mat.node_tree.nodes if n.type == "BSDF_PRINCIPLED"), None)
                   if mat and mat.node_tree else None for mat in obj.data.materials]
        linked = any(shader and shader.inputs["Base Color"].is_linked for shader in shaders)
        colors = bake_coat(obj, evaluated, graph) if linked else None
        evaluated = obj.evaluated_get(graph)
        mesh = evaluated.to_mesh()
        matrix = evaluated.matrix_world
        normals = matrix.to_3x3().inverted().transposed()
        mesh.calc_loop_triangles()
        for triangle in mesh.loop_triangles:
            polygon = mesh.polygons[triangle.polygon_index]
            material = mesh.materials[polygon.material_index] if mesh.materials else None
            shader = shaders[polygon.material_index] if material else None
            base = shader.inputs["Base Color"].default_value if shader else material.diffuse_color if material else (.5,) * 3
            color = tuple(c ** (1 / 2.2) for c in base[:3])
            points = [matrix @ mesh.vertices[index].co for index in triangle.vertices]
            if (points[1] - points[0]).cross(points[2] - points[0]).length_squared < 1e-14:
                continue
            for index, corner in enumerate(triangle.loops):
                normal = to_game((normals @ mesh.corner_normals[corner].vector).normalized())
                point = to_game(points[index] - rig.location)
                coat = name == "Bear" and obj.name == "Continuous bear body"
                rows.append((point, normal, colors[corner] if colors else color, float(coat)))
        evaluated.to_mesh_clear()

    floor = min(row[0].y for row in rows)
    if cold:
        write_mesh(f"resident-{name.lower()}-cold", rows, floor)
        return
    write_mesh(f"resident-{name.lower()}", rows, floor)

    smile = smile_surface(name, rig, graph)
    mesh = smile.data
    mesh.calc_loop_triangles()
    color = tuple(c ** (1 / 2.2) for c in mesh.materials[0].diffuse_color[:3])
    smile_rows = [
        (to_game(mesh.vertices[index].co - rig.location), to_game(triangle.normal), color, 0.)
        for triangle in mesh.loop_triangles if triangle.area > 1e-8
        for index in triangle.vertices
    ]
    write_mesh(f"resident-{name.lower()}-smile", smile_rows, floor)
    smile.parent = rig
    smile.matrix_parent_inverse = rig.matrix_world.inverted()
    rig.rotation_euler.x = -.075


def pose_cold(rig):
    rig.animation_data_clear()
    for side, suffix in ((1, ".L"), (-1, ".R")):
        bone = rig.pose.bones["forearm" + suffix]
        direction = (bone.tail - bone.head).normalized()
        target = Vector((-.45 * side, -.82, .35)).normalized()
        pose = direction.rotation_difference(target).to_matrix().to_4x4() @ bone.matrix
        pose.translation = bone.head
        bone.matrix = pose
    bpy.context.view_layer.update()


def write_mesh(name, rows, floor):
    payload = bytearray()
    for point, normal, color, coat in rows:
        position = point - Vector((0, floor, 0))
        axis = Vector((0, 1, 0)) if abs(normal.y) < .9 else Vector((1, 0, 0))
        tangent = axis.cross(normal).normalized()
        payload.extend(struct.pack("<17f", *position, *normal, *color, 0, coat, 0, *tangent, 1, 0))
    assert 0 < len(rows) <= 90000 and len(rows) % 3 == 0
    header = struct.pack("<8sIIIIQ", b"SGMESH1\0", 2, 68, len(rows), len(payload), checksum(payload))
    (OUT / f"{name}.sgmesh").write_bytes(header + payload)
    print(f"{name}: {len(rows) // 3} triangles", flush=True)


if __name__ == "__main__":
    names = ("Bear",) if "--bear-only" in sys.argv else ("Bear", "Rabbit", "Meerkat")
    bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
    bpy.context.scene.frame_set(1)
    for name in names:
        export_resident(name)
    scene = bpy.context.scene
    scene.render.filepath = str(SOURCE.parent / "Resident_Conversation_Smile.png")
    if '--meshes-only' not in sys.argv:
        bpy.ops.render.render(write_still=True)
    bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
    scene = bpy.context.scene
    scene.frame_set(1)
    for name in names:
        rig = next(obj for obj in bpy.data.collections[name].objects if obj.type == "ARMATURE")
        pose_cold(rig)
        export_resident(name, cold=True)
    scene.render.filepath = str(SOURCE.parent / "Resident_Cold_Pose.png")
    if '--meshes-only' not in sys.argv:
        bpy.ops.render.render(write_still=True)
