"""Create the high-detail honey drop and venom sac review scene in Blender."""
import math
from pathlib import Path
import sys

import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree

sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft_prop_common as props


def material(name, color, roughness, transmission=0, coat=.18, ior=1.45):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1)
    mat.use_nodes = True
    shader = mat.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (*color, 1)
    shader.inputs["Roughness"].default_value = roughness
    shader.inputs["Transmission Weight"].default_value = transmission
    shader.inputs["Coat Weight"].default_value = coat
    shader.inputs["IOR"].default_value = ior
    return mat


def loft(name, profile, sampler, mat, sides=72):
    vertices = [sampler(row, math.tau * side / sides) for row in profile for side in range(sides)]
    faces = [(row * sides + side, row * sides + (side + 1) % sides,
              (row + 1) * sides + (side + 1) % sides, (row + 1) * sides + side)
             for row in range(len(profile) - 1) for side in range(sides)]
    faces += [tuple(reversed(range(sides))),
              tuple((len(profile) - 1) * sides + side for side in range(sides))]
    obj = props.mesh(name, vertices, faces, mat)
    modifier = obj.modifiers.new("Smooth close-up contours", "SUBSURF")
    modifier.levels = modifier.render_levels = 2
    return obj


def build_honey():
    honey = material("Clear golden honey", (1, .69, .24), .105, 1, .22, 1.47)
    absorption = honey.node_tree.nodes.new("ShaderNodeVolumeAbsorption")
    absorption.inputs["Color"].default_value = (1, .55, .06, 1)
    absorption.inputs["Density"].default_value = .85
    honey.node_tree.links.new(absorption.outputs["Volume"], honey.node_tree.nodes["Material Output"].inputs["Volume"])
    air = material("Air bubbles in honey", (1, .94, .73), .06, 1, 0, 1.18)
    profile = [(0, .006, .068), (0, .012, .215), (0, .03, .36),
               (-.017, .10, .475), (-.045, .25, .541), (-.05, .43, .535),
               (-.041, .63, .458), (.015, .82, .354), (.083, 1.01, .252),
               (.175, 1.17, .168), (.235, 1.32, .10), (.245, 1.435, .059),
               (.213, 1.514, .036), (.154, 1.54, .026), (.11, 1.516, .012)]

    def point(row, a):
        x, z, radius = row
        r = radius * (1 + .027 * math.cos(3*a + z * 4))
        return (x + r * math.cos(a), .84 * r * math.sin(a), z)

    loft("Honey | curled drop", profile, point, honey)
    for index, (x, y, z, radius) in enumerate([
        (-.24, -.17, .28, .047), (.25, -.07, .25, .063), (.17, -.13, .64, .041),
        (-.14, -.09, .65, .022), (.10, .02, .38, .027), (-.29, -.14, .41, .018),
        (.32, -.09, .45, .020), (.18, -.09, .44, .012), (.07, -.11, .89, .015),
    ], 1):
        props.ell(f"Honey | air bubble {index:02d}", (x, y, z), (radius, radius, radius), air)


SAC_PROFILE = [(0, .006, .065), (0, .015, .24), (-.012, .065, .409),
               (-.02, .15, .51), (-.023, .29, .567), (-.02, .45, .552),
               (.006, .61, .495), (.043, .75, .405), (.093, .86, .299),
               (.128, .945, .202), (.156, 1.02, .123), (.16, 1.073, .08),
               (.16, 1.104, .064)]


def sac_point(row, angle):
    x, z, radius = row
    seam_angle = -1.63 + .96 * (z - .5)
    seam = math.exp(-((math.sin((angle - seam_angle)*.5) * 18)**2))
    r = radius * (1 + .055 * math.cos(angle*2+.4) + .025*math.sin(angle*3+z*3) - .045*seam)
    return Vector((x + r * math.cos(angle), r * .83 * math.sin(angle), z))


def spline(knots, samples=8):
    points = [Vector(knot) for knot in knots]
    output = []
    for i, (a, b) in enumerate(zip(points, points[1:])):
        p = points[max(0, i - 1)]
        q = points[min(len(points) - 1, i + 2)]
        for step in range(samples):
            t = step / samples
            output.append(a + .5*t*((b-p) + t*((2*p-5*a+4*b-q) + t*(3*a-p-3*b+q))))
    return output + [points[-1]]


def membrane_line(surface, name, path, mat):
    points, radii = [], []
    for z, angle, radius in spline(path):
        radial = Vector((math.cos(angle), .83*math.sin(angle), 0)).normalized()
        center = Vector((.12 * z**3, 0, z))
        point, normal, _, _ = surface.ray_cast(center + 2*radial, -radial, 2.5)
        if point is None:
            raise ValueError(f"Vein missed the membrane at height {z:.3f}")
        radius = max(.0007, radius)
        points.append(point - normal * radius * .48)
        radii.append(radius)
    props.tube(name, points, radii, mat, 12)


def build_venom():
    skin = material("Layered wine and plum membrane", (.27, .024, .13), .38, .045, .20)
    shader = skin.node_tree.nodes["Principled BSDF"]
    shader.inputs["Subsurface Weight"].default_value = .11
    shader.inputs["Subsurface Radius"].default_value = (.70, .12, .31)
    shader.inputs["Subsurface Scale"].default_value = .09
    nodes = skin.node_tree.nodes
    links = skin.node_tree.links
    mottling = nodes.new("ShaderNodeTexNoise")
    mottling.inputs["Scale"].default_value = 5
    mottling.inputs["Detail"].default_value = 4
    pigment = nodes.new("ShaderNodeValToRGB")
    pigment.color_ramp.elements[0].position = .18
    pigment.color_ramp.elements[0].color = (.074, .006, .032, 1)
    pigment.color_ramp.elements[1].position = .81
    pigment.color_ramp.elements[1].color = (.375, .036, .226, 1)
    pigment.color_ramp.elements.new(.49).color = (.198, .016, .102, 1)
    links.new(mottling.outputs["Fac"], pigment.inputs[0])
    links.new(pigment.outputs["Color"], shader.inputs["Base Color"])
    grain = nodes.new("ShaderNodeTexNoise")
    grain.inputs["Scale"].default_value = 122
    grain.inputs["Detail"].default_value = 2.5
    pores = nodes.new("ShaderNodeTexVoronoi")
    pores.feature = "DISTANCE_TO_EDGE"
    pores.inputs["Scale"].default_value = 61
    patterned = nodes.new("ShaderNodeMath")
    patterned.operation = "MULTIPLY_ADD"
    links.new(pores.outputs["Distance"], patterned.inputs[0])
    patterned.inputs[1].default_value = .42
    links.new(grain.outputs["Fac"], patterned.inputs[2])
    bump = nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = .23
    bump.inputs["Distance"].default_value = .008
    links.new(patterned.outputs[0], bump.inputs["Height"])
    links.new(bump.outputs["Normal"], shader.inputs["Normal"])
    membrane = loft("Venom sac | asymmetrical membrane", SAC_PROFILE, sac_point, skin)
    bpy.context.view_layer.update()
    surface = BVHTree.FromObject(membrane, bpy.context.evaluated_depsgraph_get())
    seam = material("Soft raised membrane seam", (.22, .029, .125), .42, coat=.08)
    veins = material("Plum vascular channels", (.145, .013, .076), .46, coat=.06)
    membrane_line(surface, "Venom sac | central seam",
                  [(.10,-2.02,.002),(.23,-1.95,.011),(.41,-1.73,.019),
                   (.57,-1.45,.022),(.72,-1.41,.020),(.87,-1.35,.016),(1.025,-1.12,.005)], seam)
    paths = [
        [(.84,-1.38,.012),(.68,-1.89,.009),(.54,-2.34,.007),(.46,-2.72,.004),(.33,-2.99,.001)],
        [(.65,-1.99,.007),(.54,-2.06,.005),(.44,-2.20,.003),(.27,-2.33,.001)],
        [(.54,-2.34,.006),(.58,-2.58,.005),(.56,-2.80,.003),(.51,-3.01,.001)],
        [(.72,-1.41,.011),(.64,-.99,.009),(.50,-.58,.007),(.43,-.28,.004),(.30,-.10,.001)],
        [(.50,-.58,.006),(.42,-.70,.005),(.30,-.65,.004),(.18,-.48,.001)],
        [(.63,-1.02,.006),(.70,-.69,.005),(.69,-.42,.004),(.63,-.17,.001)],
        [(.41,-1.73,.011),(.36,-1.20,.008),(.29,-.93,.005),(.20,-.84,.001)],
        [(.30,-1.03,.005),(.22,-1.12,.004),(.15,-1.04,.001)],
        [(.26,-1.92,.008),(.22,-2.25,.006),(.17,-2.50,.004),(.14,-2.68,.001)],
        [(.89,-1.31,.011),(.78,-.63,.009),(.67,.15,.008),(.52,.44,.005),(.31,.60,.001)],
        [(.81,-2.08,.009),(.73,-2.75,.008),(.60,-3.37,.006),(.37,-3.74,.001)],
    ]
    for index, path in enumerate(paths, 1):
        membrane_line(surface, f"Venom sac | branching vein {index:02d}", path, veins)

    chitin = material("Wine-dark chitin duct", (.115, .022, .022), .31)
    edge = material("Fine warm duct ribs", (.205, .046, .04), .37)
    collar = material("Plum chitin collar", (.154, .024, .048), .37)
    def collar_point(row, angle):
        z, radius, folds = row
        petal = .5 + .5 * math.cos(6*angle+.55)
        r = radius * (1 + folds*.12*petal)
        return (.136 + r*math.cos(angle), .82*r*math.sin(angle), z - folds*.090*petal**2)
    loft("Venom sac | chitin collar lobes",
         [(.985,.19,1),(.990,.198,1),(1.012,.183,.9),
          (1.053,.137,.42),(1.083,.108,.05),(1.105,.100,0)], collar_point, collar)
    steps = 10
    axis = spline([(.146,.015,.980,.072),(.164,.017,1.12,.092),(.209,.025,1.245,.076),
                   (.294,.027,1.345,.063),(.407,.026,1.398,.046),(.505,.018,1.398,.024),
                   (.566,.003,1.363,.002)], steps)
    axis_points = [point.to_3d() for point in axis]
    props.tube("Venom sac | rounded chitin duct", axis_points, [p[3] for p in axis], chitin, 36)
    for index, row in enumerate(range(10, 51, 8), 1):
        tangent = (axis_points[row+1] - axis_points[row-1]).normalized()
        across = tangent.cross(Vector((0, 1, 0))).normalized()
        perpendicular = across.cross(tangent).normalized()
        ring = [axis_points[row] + axis[row][3] * (perpendicular * math.cos(a*math.tau/32)
                                   + across * math.sin(a*math.tau/32)) for a in range(33)]
        props.tube(f"Venom sac | duct rib {index:02d}", ring, .0048, edge, 10)


def move_group(collection, x):
    for obj in collection.objects:
        obj.location.x += x


props.start("HoneyDrop")
honey_collection = props.model
build_honey()
venom_collection = bpy.data.collections.new("Model_VenomSac")
bpy.context.scene.collection.children.link(venom_collection)
props.model = venom_collection
build_venom()
move_group(honey_collection, -.97)
move_group(venom_collection, .91)
props.setup_stage()

scene = bpy.context.scene
camera = scene.camera
camera.location = (1.26, -6, 2.01)
camera.rotation_euler = (Vector((1.02, 0, .72)) - camera.location).to_track_quat("-Z", "Y").to_euler()
camera.data.ortho_scale = 1.91
scene.render.resolution_x = scene.render.resolution_y = 1050
scene.cycles.samples = 32
scene.cycles.transmission_bounces = 12
scene.cycles.transparent_max_bounces = 12
scene.view_settings.exposure = .25
folder = props.ROOT / "Art/Blender/MonsterRewards_v03"
folder.mkdir(parents=True, exist_ok=True)
scene.render.filepath = str(folder / "VenomSac_Detail.png")
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(folder / "MonsterRewards_v03.blend"))
bpy.ops.render.render(write_still=True)
print("MONSTER_REWARD_MODELS_READY", flush=True)
