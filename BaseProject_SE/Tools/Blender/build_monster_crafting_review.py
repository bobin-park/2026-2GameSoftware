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
    cloth = props.material("Vest | weathered brown outer fabric", (.118,.050,.025), True, .73)
    lining_mat = props.material("Vest | dark woven lining", (.064,.032,.016), True, .78)
    binding = props.material("Vest | rounded suede piping", (.174,.086,.049), True, .67)
    thread = props.material("Vest | warm linen stitching", (.51,.35,.17), True, .71)
    webbing = props.material("Vest | pale woven side belt", (.346,.233,.121), True, .72)
    shell = finish_material("Vest | grey-green pillbug cuticle", (.112,.133,.095), .40, .14)
    rim = finish_material("Vest | worn chitin rims", (.151,.159,.099), .57)
    color_variation(shell, 6.8, (.031,.035,.032), (.119,.145,.081), 115)
    color_variation(rim, 20, (.099,.114,.072), (.224,.23,.149))

    def edge_z(angle):
        return 1.40 - .23*max(0, -math.sin(angle))**4 - .065*max(0, math.sin(angle))**3

    def garment_point(angle, u, offset=0):
        r = .517 + .073*math.sin(u*math.pi) - .137*u*u + offset
        r *= 1 + .019*math.sin(angle*3+u*5)
        return (r*math.cos(angle), .672*r*math.sin(angle), .095+(edge_z(angle)-.095)*u)

    def signed_angle(angle, center):
        return math.remainder(angle-center, math.tau)

    columns, rows = 112, 46
    hole_height, hole_center, hole_angle = .229, .681, .65
    points = []
    for row in range(rows):
        u = row/(rows-1)
        for col in range(columns):
            a = col*math.tau/columns
            points.append(garment_point(a, u))
    faces = []
    edges = {}
    for row in range(rows-1):
        for col in range(columns):
            a = (col+.5)*math.tau/columns
            u = (row+.5)/(rows-1)
            angle = min(abs(signed_angle(a, center)) for center in (0, math.pi))
            if (angle/hole_angle)**2 + ((u-hole_center)/hole_height)**2 < 1:
                continue
            next_col = (col+1)%columns
            face = (row*columns+col, row*columns+next_col,
                    (row+1)*columns+next_col, (row+1)*columns+col)
            faces.append(face)
            for first, second in zip(face, (*face[1:], face[0])):
                key = tuple(sorted((first, second)))
                edges[key] = edges.get(key, 0) + 1
    openings = [[], []]
    border = {index for pair,count in edges.items() if count == 1 for index in pair}
    for index in border:
        row, col = divmod(index, columns)
        if row in (0, rows-1):
            continue
        a = col*math.tau/columns
        u = row/(rows-1)
        side = 0 if math.cos(a) > 0 else 1
        center = side*math.pi
        phi = math.atan2((u-hole_center)/hole_height, signed_angle(a, center)/hole_angle)
        points[index] = garment_point(center+hole_angle*math.cos(phi), hole_center+hole_height*math.sin(phi))
        openings[side].append((phi, index))
    usable = sorted({index for face in faces for index in face})
    remap = {index: new_index for new_index,index in enumerate(usable)}
    base = props.mesh("Vest | hollow fitted garment",
                      [points[index] for index in usable],
                      [tuple(remap[index] for index in face) for face in faces], cloth)
    base.data.materials.append(lining_mat)
    lining = base.modifiers.new("Garment lining and thickness", "SOLIDIFY")
    lining.thickness = .048
    lining.material_offset = 1
    lining.material_offset_rim = 1
    top_edge = points[-columns:] + [points[-columns]]
    bottom_edge = points[:columns] + [points[0]]
    props.tube("Vest | rolled neckline piping", top_edge, .022, binding, 14)
    props.tube("Vest | rounded bottom hem", bottom_edge, .030, binding, 14)
    for side, opening in enumerate(openings):
        loop = [points[index] for _,index in sorted(opening)]
        props.tube("Vest | rolled armhole edge", loop+[loop[0]], .021, binding, 16)
        center = side*math.pi
        for i in range(23):
            phi = math.tau*i/23
            seam = [garment_point(center+.679*math.cos(phi+t), .681+.246*math.sin(phi+t), offset)
                    for t,offset in [(-.024,.005),(0,.011),(.024,.005)]]
            props.tube("Vest | armhole edging stitches", seam, .005, thread, 8)
        angle = -.77 if side == 0 else math.pi+.77
        for i in range(8):
            u = .12 + .052*i
            seam = [garment_point(angle-.012,u-.013,.0),
                    garment_point(angle,u,.014),
                    garment_point(angle+.012,u+.013,.0)]
            props.tube("Vest | inset hand stitch", seam, .006, thread, 8)
        belt_points = [garment_point(center+(.94*i/25-.47), u, .020)
                       for u in (.31,.405) for i in range(26)]
        belt = props.mesh("Vest | woven side retention strap", belt_points,
                          [(i,i+1,27+i,26+i) for i in range(25)], webbing)
        belt.modifiers.new("Thick woven side strap", "SOLIDIFY").thickness = .024
        props.tube("Vest | strap lower hem", belt_points[:26], .007, binding, 10)
        props.tube("Vest | strap upper hem", belt_points[26:], .007, binding, 10)
    for i in range(42):
        a = math.tau*i/42
        seam = [garment_point(a-.016,.963,.002),
                garment_point(a,.969,.011),
                garment_point(a+.016,.974,.002)]
        props.tube("Vest | collar blanket stitch", seam, .005, thread, 8)

    for index in range(4):
        width = (.465,.449,.407,.356)[index]
        z0 = .145+.226*index
        vertices = []
        for row in range(15):
            v = row/14
            for col in range(45):
                u = 2*col/44-1
                chip = (.027*math.exp(-((u-.37+.18*index)/.065)**2) +
                        .018*math.exp(-((u+.56-.11*index)/.04)**2))
                x = width*u*(.95+.05*math.sin(v*math.pi))
                z = z0+.308*v+.093*abs(u)**2+(1-v)**6*chip + .013*u*(index%2-.5)
                torso_height = min(1, (z-.095)/1.18)
                torso_radius = .517+.073*math.sin(torso_height*math.pi)-.137*torso_height**2
                front = -.672*math.sqrt(max(.005, torso_radius**2-x*x))
                y = front - .016 - .063*(1-v)**1.5 + .006*math.cos(u*4+index)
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
        props.tube("Vest | thin worn shell lip", vertices[:45],
                   [.004 + .003*math.sin(i*math.pi/44)**2 for i in range(45)], rim, 10)
        if index == 3:
            for sign in (-1, 1):
                x, y, z = vertices[-45+(5 if sign < 0 else 39)]
                for crossing in (-1, 1):
                    props.tube("Vest | crossed top plate stitches",
                               [(x-.018,y+.002,z-.020*crossing),
                                (x,y-.012,z),
                                (x+.018,y+.002,z+.020*crossing)], .0065, thread, 10)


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
vest_only = "--vest-only" in sys.argv
if vest_only:
    props.start("ShellVest")
    vest()
    stage_model(props.model, 0, 0)
elif spear_only:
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
if vest_only:
    camera.location = (2.9,-6.3,2.75)
    target, width = (0,0,.68), 1.94
    scene.render.resolution_x = scene.render.resolution_y = 1100
    scene.cycles.samples = 40
    folder_name, image_name = "ShellVest_v03", "ShellVest_Review.png"
elif spear_only:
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
scene.view_settings.exposure = .04 if skewer_only or spear_only or vest_only else .08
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
elif vest_only:
    camera.location = (6.1,-1.82,2.67)
    camera.rotation_euler = (Vector((0,0,.68))-camera.location).to_track_quat("-Z","Y").to_euler()
    camera.data.ortho_scale = 1.82
    scene.render.resolution_x = scene.render.resolution_y = 920
    scene.cycles.samples = 32
    scene.render.filepath = str(folder / "ShellVest_Side.png")
    bpy.ops.render.render(write_still=True)
print("MONSTER_CRAFTING_REVIEW_READY", flush=True)
