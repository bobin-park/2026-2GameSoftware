"""Build three editable monster-reward crafting props and a Cycles review image."""
import math
from pathlib import Path
import sys

import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft_prop_common as props


def finish_material(name, color, roughness, coat=0, transmission=0):
    mat = props.material(name, color, roughness=roughness)
    shader = mat.node_tree.nodes["Principled BSDF"]
    shader.inputs["Coat Weight"].default_value = coat
    shader.inputs["Transmission Weight"].default_value = transmission
    return mat


def color_variation(mat, scale, dark, light, fine_scale=None):
    nodes = mat.node_tree.nodes
    links = mat.node_tree.links
    noise = nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = scale
    noise.inputs["Detail"].default_value = 4.5
    ramp = nodes.new("ShaderNodeValToRGB")
    ramp.color_ramp.elements[0].position = .28
    ramp.color_ramp.elements[0].color = (*dark, 1)
    ramp.color_ramp.elements[1].position = .73
    ramp.color_ramp.elements[1].color = (*light, 1)
    links.new(noise.outputs["Fac"], ramp.inputs[0])
    shader = nodes["Principled BSDF"]
    links.new(ramp.outputs["Color"], shader.inputs["Base Color"])
    if fine_scale:
        pores = nodes.new("ShaderNodeTexVoronoi")
        pores.inputs["Scale"].default_value = fine_scale
        bump = nodes.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = .19
        bump.inputs["Distance"].default_value = .008
        links.new(pores.outputs["Distance"], bump.inputs["Height"])
        links.new(bump.outputs["Normal"], shader.inputs["Normal"])


def rounded_rings(name, center, profile, mat, lobes=0, segments=48):
    x, y, z = center
    points = []
    for ring, (height, radius) in enumerate(profile):
        for index in range(segments):
            angle = index * math.tau / segments
            r = radius * (1 + lobes * math.cos(5*angle + .2*ring) + .017*math.sin(angle*3+ring*.75))
            points.append((x + r*math.cos(angle), y + r*.94*math.sin(angle),
                           z + height + .005*math.sin(angle*3 + ring)))
    faces = [(row*segments+i, row*segments+(i+1)%segments,
              (row+1)*segments+(i+1)%segments, (row+1)*segments+i)
             for row in range(len(profile)-1) for i in range(segments)]
    faces += [tuple(reversed(range(segments))),
              tuple((len(profile)-1)*segments+i for i in range(segments))]
    return props.mesh(name, points, faces, mat)


def toast_marks(mat):
    nodes = mat.node_tree.nodes
    links = mat.node_tree.links
    shader = nodes["Principled BSDF"]
    base = shader.inputs["Base Color"].links[0].from_socket
    uv = nodes.new("ShaderNodeTexCoord")
    wave = nodes.new("ShaderNodeTexWave")
    wave.bands_direction = "X"
    wave.inputs["Scale"].default_value = 2.4
    wave.inputs["Distortion"].default_value = 5.2
    wave.inputs["Detail Scale"].default_value = 3.3
    links.new(uv.outputs["UV"], wave.inputs["Vector"])
    threshold = nodes.new("ShaderNodeMapRange")
    threshold.inputs["From Min"].default_value = .82
    threshold.inputs["From Max"].default_value = .99
    threshold.inputs["To Max"].default_value = .79
    links.new(wave.outputs["Fac"], threshold.inputs["Value"])
    stain = nodes.new("ShaderNodeMixRGB")
    links.new(threshold.outputs["Result"], stain.inputs[0])
    links.new(base, stain.inputs[1])
    stain.inputs[2].default_value = (.080,.017,.004,1)
    links.new(stain.outputs[0], shader.inputs["Base Color"])


def skin_of_honey(slice_object, center, first_angle, last_angle, mat):
    sides, span = 64, 32
    source = slice_object.data.vertices
    points = []
    for band in range(7):
        ratio = band / 6
        for col in range(span):
            angle = first_angle + (last_angle-first_angle)*col/(span-1)
            index = angle/math.tau*sides
            left = math.floor(index)
            fraction = index-left
            flow = .32*math.sin(4*angle)+.21*math.cos(9*angle)
            low = 2.05+flow
            high = 6.72+.22*math.sin(angle*5+.6)
            row = low+(high-low)*ratio
            lower = math.floor(row)
            above = source[(lower+1)*sides+left%sides].co.lerp(
                source[(lower+1)*sides+(left+1)%sides].co, fraction)
            below = source[lower*sides+left%sides].co.lerp(
                source[lower*sides+(left+1)%sides].co, fraction)
            p = below.lerp(above, row-lower)
            radial = Vector((p.x-center.x, p.y-center.y, 0)).normalized()
            p += radial * (.003 + .005*math.sin(ratio*math.pi))
            if row > 5:
                p.z += .005 * (row-5)
            points.append(p)
    faces = [(a,a+1,a+span+1,a+span) for row in range(6) for col in range(span-1)
             for a in (row*span+col,)]
    obj = props.mesh("Skewer | translucent flowing honey", points, faces, mat)
    smooth = obj.modifiers.new("Soft molten edges", "SUBSURF")
    smooth.levels = smooth.render_levels = 2
    film = obj.modifiers.new("Thin honey coating", "SOLIDIFY")
    film.thickness = .003


def skewer():
    timber = finish_material("Toasted pale carving wood", (.43,.235,.088), .51)
    banana = finish_material("Warm sliced banana flesh", (.87,.63,.26), .42, .12)
    roast = finish_material("Caramel browned banana edges", (.51,.19,.031), .265, .33)
    seed = finish_material("Banana seed marks", (.28,.124,.045), .58)
    fiber = finish_material("Banana cut-face fibers", (.48,.265,.086), .61)
    glaze = finish_material("Lucent amber honey glaze", (1,.71,.25), .105, .18, 1)
    glaze.node_tree.nodes["Principled BSDF"].inputs["IOR"].default_value = 1.47
    color_variation(banana, 7, (.61,.37,.119), (.91,.696,.322), 87)
    color_variation(roast, 8, (.205,.052,.007), (.74,.344,.061), 105)
    toast_marks(roast)
    color_variation(timber, 7, (.18,.070,.023), (.42,.231,.088))
    props.tube("Skewer | wooden stick", [(0,0,.035),(.005,0,.065),(.011,0,.33),
               (0,0,1.54),(-.012,0,1.77),(-.012,0,1.805)], [.015,.036,.036,.031,.029,.012], timber, 32)
    for index, z in enumerate((.51,.792,1.078,1.347)):
        previous = set(props.model.objects)
        x = .014*math.sin(index*1.6)
        radius = (.254,.236,.255,.225)[index]
        ring = rounded_rings(
            f"Skewer | roasted banana slice {index+1}", (x,0,z),
            [(-.132,.031),(-.127,radius*.68),(-.109,radius*.91),(-.075,radius*.993),
             (-.021,radius),(.043,radius*.986),(.088,radius*.934),(.119,radius*.80),
             (.132,radius*.52),(.135,.04)],
            banana, .063, 64)
        ring.data.materials.append(roast)
        for polygon in ring.data.polygons:
            if 2 <= polygon.index//64 <= 6:
                polygon.material_index = 1
        ring_smooth = ring.modifiers.new("Rounded soft fruit edges", "SUBSURF")
        ring_smooth.levels = ring_smooth.render_levels = 1
        for spot in range(5):
            a = spot*math.tau/5 + .16*index
            props.ell("Banana brown fleck", (x+.061*math.cos(a),.065*math.sin(a),z+.133),
                      (.008,.005,.0023), seed)
            points = [(x+r*math.cos(a+.08*r/radius), .94*r*math.sin(a), z+height)
                      for r,height in [(.038,.135),(.083,.134),(.123,.133),(.166,.129)]]
            props.tube("Banana | radial cut-face fiber", points, [.0015,.002,.002,.0007], fiber, 8)
        skin_of_honey(ring, Vector((x,0,z)), -4.50+.08*index, .46-.09*index, glaze)
        center = Vector((x,0,z))
        tilt = (Matrix.Rotation((-.09,.07,-.055,.13)[index], 4, "Y") @
                Matrix.Rotation((-.14,-.08,-.17,-.24)[index], 4, "X"))
        pivot = Matrix.Translation(center) @ tilt @ Matrix.Translation(-center)
        bpy.context.view_layer.update()
        for obj in props.model.objects:
            if obj not in previous:
                obj.matrix_world = pivot @ obj.matrix_world
    path_tube("Skewer | elongated honey droplet",
              [(.090,-.214,.467),(.096,-.224,.418),(.106,-.230,.368),(.105,-.229,.342)],
              [.024,.015,.032,.006], glaze, 24)


def path_tube(name, knots, radii, mat, sides=24):
    # Subdivide the path with a cubic curve for round hooks and bent handles.
    values = [Vector((*point, radius)) for point, radius in zip(knots, radii)]
    samples = []
    for i, (p, q) in enumerate(zip(values, values[1:])):
        a = values[max(i-1, 0)]
        b = values[min(i+2, len(values)-1)]
        for step in range(8):
            t = step/8
            samples.append(p+.5*t*(q-a+t*(2*a-5*p+4*q-b+t*(3*p-a-3*q+b))))
    samples.append(values[-1])
    return props.tube(name, [v.to_3d() for v in samples], [max(.001,v.w) for v in samples], mat, sides)


def fiber_wrap(name, z, height, radius, x0, x1, rope, fiber):
    for direction in (-1, 1):
        for strand in range(3):
            def point(step):
                t = step/96
                angle = direction * 2.1*math.tau*t+strand*.13
                r = radius+.004*direction+.002*strand
                return (x0+(x1-x0)*t+r*math.cos(angle), r*math.sin(angle),
                        z+height*t+.006*strand)
            props.tube(f"{name} | crossing strand", [point(i) for i in range(97)],
                       .007, rope if strand == 1 else fiber, 10)


def chitin_plate(name, center, axis, radius, shell, rim):
    axis = Vector(axis).normalized()
    side = Vector((0,1,0))
    across = side.cross(axis).normalized()
    base = Vector(center)
    # The wider lip overlaps the next plate and follows a scalloped dorsal edge.
    profile = [(-.082,.86),(-.071,1.10),(-.056,1.13),(-.026,1.04),
               (.022,1.00),(.070,.88),(.083,.83)]
    sides = 56
    points = []
    for row, (z, width) in enumerate(profile):
        for i in range(sides):
            a = i*math.tau/sides
            lobed = radius*width*(1+.049*math.sin(4*a)+.022*math.cos(7*a))
            scallop = .024*(.6*math.cos(a)+.35*math.sin(3*a))*(1-row/6)**3
            points.append(base + axis*(z+scallop) +
                          lobed*(side*.86*math.sin(a)+across*math.cos(a)))
    faces = [(j*sides+i,j*sides+(i+1)%sides,(j+1)*sides+(i+1)%sides,(j+1)*sides+i)
             for j in range(len(profile)-1) for i in range(sides)]
    plate = props.mesh(name, points, faces, shell)
    plate.data.materials.append(rim)
    for face in plate.data.polygons:
        if face.index < sides*2:
            face.material_index = 1
    wall = plate.modifiers.new("Thin chitin rim", "SOLIDIFY")
    wall.thickness = .012
    bevel = plate.modifiers.new("Light-worn shell edge", "BEVEL")
    bevel.width = .003
    bevel.segments = 2


def spear():
    bark = finish_material("Dark weathered branch", (.113,.045,.018), .53)
    raised = finish_material("Exposed brown wood ridges", (.162,.068,.027), .52)
    rope = props.palette["rope"]
    fiber = props.material("Flax | worn outer threads", (.47,.287,.094), True, .60)
    armor = finish_material("Plum-black scorpion chitin", (.056,.020,.027), .36, .21)
    rim = finish_material("Warm worn carapace ridges", (.123,.052,.033), .44, .10)
    venom = finish_material("Wine-purple stinger", (.166,.013,.061), .26, .31)
    color_variation(bark, 11, (.038,.014,.007), (.104,.047,.019), 65)
    color_variation(armor, 6, (.020,.008,.012), (.094,.033,.033), 95)
    color_variation(venom, 4, (.081,.008,.030), (.242,.023,.091))
    path_tube("Spear | rising crooked branch",
              [(0,0,.017),(0,0,.07),(-.035,0,.37),(-.052,0,.70),
               (-.036,-.01,1.10),(.008,0,1.46),(.022,0,1.88)],
              [.018,.047,.048,.048,.042,.038,.041], bark)
    path_tube("Branch | split grain ridge", [(-.029,-.033,.12),(-.067,-.036,.57),
              (-.057,-.044,.92),(-.031,-.040,1.18),(.018,-.033,1.49)],
              [.001,.004,.004,.003,.001], raised, 9)
    path_tube("Branch | narrow exposed grain", [(.018,-.039,.16),(.005,-.045,.40),
              (-.021,-.046,.63),(-.014,-.045,.89),(.009,-.038,1.20)],
              [.001,.0028,.003,.003,.001], raised, 10)
    props.ell("Branch | old knot", (-.081,-.019,.89), (.031,.030,.052), raised)
    fiber_wrap("Spear | bottom binding", .23, .23, .047, -.019, -.042, rope, fiber)
    fiber_wrap("Spear | head binding", 1.60, .27, .041, .017, .022, rope, fiber)
    head = [(.021,0,1.84),(.024,0,1.96),(.056,0,2.12),(.094,0,2.27),(.144,.009,2.39)]
    path_tube("Spear | dark purple core", head, [.050,.071,.064,.052,.048], venom, 36)
    for i, (x, z, radius, lean) in enumerate([
        (.032,1.997,.108,.18),(.055,2.111,.102,.24),(.090,2.220,.086,.36),(.132,2.322,.073,.52)
    ], 1):
        chitin_plate(f"Spear | layered carapace {i:02d}", (x,0,z), (lean,0,1), radius, armor, rim)
    path_tube("Spear | curved violet thorn",
              [(.107,.002,2.305),(.145,.005,2.391),(.19,.010,2.46),
               (.286,.015,2.51),(.37,.012,2.51),(.429,.004,2.477)],
              [.041,.060,.055,.042,.021,.0015], venom, 32)
    for sign in (-1,1):
        path_tube("Spear | flared base of chitin",
                  [(.011+sign*.053,0,1.85),(.018+sign*.105,-.011,1.93),
                   (.021+sign*.142,-.004,2.016)], [.028,.037,.003], armor, 18)


def vest():
    cloth = props.material("Vest | brown woven underlayer", (.137,.066,.033), True, .72)
    binding = props.material("Vest | rounded suede piping", (.208,.105,.055), True, .58)
    thread = props.material("Vest | warm linen stitching", (.51,.35,.17), True, .71)
    shell = finish_material("Vest | grey-green pillbug cuticle", (.112,.133,.095), .40, .14)
    rim = finish_material("Vest | worn chitin rims", (.151,.159,.099), .57)
    color_variation(shell, 6.5, (.046,.050,.044), (.155,.185,.109), 115)
    color_variation(rim, 20, (.099,.114,.072), (.224,.23,.149))

    def edge_z(angle):
        # Lower side openings expose the inside and keep a rounded sleeveless silhouette.
        return 1.19 + .19*math.sin(angle)**2 - .53*abs(math.cos(angle))**12

    def garment_point(angle, u, offset=0):
        r = .55 + .080*math.sin(u*math.pi) - .078*u*u + offset
        return (r*math.cos(angle), .58*r*math.sin(angle), .095+(edge_z(angle)-.095)*u)

    columns, rows = 88, 20
    points = []
    for row in range(rows):
        u = row/(rows-1)
        for col in range(columns):
            a = col*math.tau/columns
            points.append(garment_point(a, u))
    faces = [(row*columns+i,row*columns+(i+1)%columns,
              (row+1)*columns+(i+1)%columns,(row+1)*columns+i)
             for row in range(rows-1) for i in range(columns)]
    base = props.mesh("Vest | hollow fitted garment", points, faces, cloth)
    lining = base.modifiers.new("Garment lining and thickness", "SOLIDIFY")
    lining.thickness = .048
    top_edge = points[-columns:] + [points[-columns]]
    bottom_edge = points[:columns] + [points[0]]
    props.tube("Vest | collar and armhole piping", top_edge, .027, binding, 14)
    props.tube("Vest | rounded bottom hem", bottom_edge, .030, binding, 14)
    for sign in (-1,1):
        x = .32*sign
        path_tube("Vest | shoulder strap",
                  [(x,-.257,1.073),(x,-.203,1.301),(x,-.080,1.421),(x,.096,1.415),
                   (x,.218,1.280),(x,.259,1.098)], [.070,.080,.084,.082,.075,.066], binding, 22)
        angle = -.47 if sign > 0 else math.pi+.47
        for i in range(13):
            u = .10 + .055*i
            seam = [garment_point(angle-.012,u-.013,.0),
                    garment_point(angle,u,.014),
                    garment_point(angle+.012,u+.013,.0)]
            props.tube("Vest | inset hand stitch", seam, .006, thread, 8)
    for i in range(42):
        a = math.tau*i/42
        seam = [garment_point(a-.016,.963,.002),
                garment_point(a,.969,.011),
                garment_point(a+.016,.974,.002)]
        props.tube("Vest | collar blanket stitch", seam, .005, thread, 8)

    for index in range(4):
        width = (.48,.490,.451,.391)[index]
        z0 = .17+.245*index
        vertices = []
        for row in range(15):
            v = row/14
            for col in range(45):
                u = 2*col/44-1
                chip = .036*math.exp(-((u-.37+.18*index)/.065)**2)
                x = width*u*(.95+.05*math.sin(v*math.pi))
                y = -.43 + .130*u*u + .044*v - .016*index + .013*math.cos(u*4+index)
                z = z0+.322*v+.096*abs(u)**2+(1-v)**6*chip + .013*u*(index%2-.5)
                vertices.append((x,y,z))
        faces = [(a,a+1,a+46,a+45) for row in range(14) for col in range(44) for a in (row*45+col,)]
        plate = props.mesh(f"Vest | shell plate {index+1}", vertices, faces, shell)
        plate.data.materials.append(rim)
        thickness = plate.modifiers.new("Solid shell wall", "SOLIDIFY")
        thickness.thickness = .029
        thickness.material_offset_rim = 1
        bevel = plate.modifiers.new("Worn rounded rim", "BEVEL")
        bevel.width = .006
        bevel.segments = 3
        props.tube("Vest | lighter shell lip", vertices[:45], .009, rim, 10)


def stage_model(collection, x, angle):
    rotation = Matrix.Rotation(angle, 4, "Y")
    bpy.context.view_layer.update()
    for obj in collection.objects:
        obj.matrix_world = rotation @ obj.matrix_world
    bpy.context.view_layer.update()
    depsgraph = bpy.context.evaluated_depsgraph_get()
    lowest = min((item.matrix_world @ vertex.co).z for obj in collection.objects
                 for item in (obj.evaluated_get(depsgraph),) for vertex in item.data.vertices)
    for obj in collection.objects:
        obj.location += Vector((x,0,.009-lowest))


skewer_only = "--skewer-only" in sys.argv
spear_only = "--spear-only" in sys.argv
if spear_only:
    props.start("VenomSpear")
    spear()
    stage_model(props.model, -.60, .40)
elif skewer_only:
    props.start("HoneySkewer")
    skewer()
    stage_model(props.model, -.25, .45)
else:
    props.start("HoneySkewer")
    skewer()
    stage_model(props.model, -1.88, .29)
    for name, build, x, angle in [
        ("VenomSpear", spear, -.42, .235),
        ("ShellVest", vest, 1.77, 0),
    ]:
        props.model = bpy.data.collections.new(f"Model_{name}")
        bpy.context.scene.collection.children.link(props.model)
        build()
        stage_model(props.model, x, angle)
props.setup_stage()
scene = bpy.context.scene
camera = scene.camera
if spear_only:
    camera.location = (.32,-7.6,3.24)
    target, width = (.04,0,1.15), 2.80
    scene.render.resolution_x, scene.render.resolution_y = 1000, 1240
    scene.cycles.samples = 38
    folder_name, image_name = "VenomSpear_v03", "VenomSpear_Review.png"
elif skewer_only:
    camera.location = (1.08,-5.3,3.5)
    target, width = (.15,0,.82), 2.02
    scene.render.resolution_x = scene.render.resolution_y = 1100
    scene.cycles.samples = 42
    folder_name, image_name = "HoneySkewer_v03", "HoneySkewer_Detail.png"
else:
    camera.location = (.2,-8,3.46)
    target, width = (.17,0,1.18), 5.35
    scene.render.resolution_x, scene.render.resolution_y = 1740, 1000
    scene.cycles.samples = 36
    folder_name, image_name = "MonsterCrafting_v02", "MonsterCrafting_Review.png"
camera.rotation_euler = (Vector(target)-camera.location).to_track_quat("-Z","Y").to_euler()
camera.data.ortho_scale = width
scene.view_settings.exposure = .04 if skewer_only or spear_only else .08
folder = props.ROOT / "Art/Blender" / folder_name
folder.mkdir(parents=True, exist_ok=True)
bpy.context.preferences.filepaths.save_version = 0
scene.render.filepath = str(folder / image_name)
bpy.ops.wm.save_as_mainfile(filepath=str(folder / (folder_name + ".blend")))
bpy.ops.render.render(write_still=True)
if spear_only:
    camera.location = (1.75,-4.7,2.90)
    camera.rotation_euler = (Vector((.31,0,1.91))-camera.location).to_track_quat("-Z","Y").to_euler()
    camera.data.ortho_scale = .99
    scene.render.resolution_x = scene.render.resolution_y = 920
    scene.cycles.samples = 32
    scene.render.filepath = str(folder / "VenomSpear_Tip.png")
    bpy.ops.render.render(write_still=True)
print("MONSTER_CRAFTING_REVIEW_READY", flush=True)
