"""Render the world dice offline with Blender 5.0.1 (Bullet and CPU Cycles).

From the project root, run

    blender -b -t 2 --factory-startup --python-exit-code 1 -P tools/render_world_dice.py
    python3 tools/pack_world_dice.py

The first step uses the Blender Python environment. The second needs Pillow.
Set DICE_FONT to a bold TrueType font if Arial Bold is unavailable.
No part of either step runs while playing the game.
"""

import json
import os
from pathlib import Path
import random
from math import atan2, cos, pi, radians, sin, sqrt

import bpy
from mathutils import Matrix, Quaternion, Vector

ROOT = Path(__file__).resolve().parents[1] / "output/world/dice-render"
FONT = os.environ.get("DICE_FONT", "/System/Library/Fonts/Supplemental/Arial Bold.ttf")
# Each entry records the selected launch seed, camera roll, and last frame.
# Throws were selected for visibility and a clean landing, indexed by their
# actual upper face. Never swap a marking during a throw to force a result.
THROWS = {
    6: [
        (399, 0.09496300017302799, 43),
        (3349, -0.05229735280871387, 47),
        (3381, 0.22733345945102745, 41),
        (2009, -0.3791425926445654, 59),
        (791, -0.030756115204055613, 44),
        (716, -0.17254199324734662, 51),
    ],
    12: [
        (2445, -0.34837377968098343, 58),
        (343, -0.16481403015587343, 67),
        (1835, 0.4165445201388916, 64),
        (2143, 0.2530767227112659, 70),
        (2135, 0.2898809971515617, 57),
        (2899, 0.09852750794992393, 64),
        (552, -0.7642682410681879, 77),
        (578, 0.19759394946573902, 49),
        (3239, 0.5396977162143508, 55),
        (38, -0.431122054415156, 70),
        (891, -0.6080118496572816, 56),
        (960, 0.060256273686072115, 56),
    ],
}
Z = Vector((0.0, 0.0, 1.0))
X = Vector((1.0, 0.0, 0.0))
Y = Vector((0.0, 1.0, 0.0))
FPS = 60


def solid(n):
    """Return unit-radius convex geometry and a local frame for each marking."""
    normals = [Z, -Z]
    if n == 6:
        normals += [X, -X, Y, -Y]
    else:
        for i in range(10):
            t = i * pi / 5 + pi / 2
            normals.append(Vector((2 * cos(t), 2 * sin(t), 1 if i % 2 == 0 else -1)).normalized())
    labels = [1, 6, 3, 4, 2, 5] if n == 6 else [1, 12, 2, 5, 10, 9, 7, 11, 8, 3, 4, 6]
    points = []
    polygons = []
    mounts = {}
    for normal, label in zip(normals, labels):
        u = (Y if abs(normal.y) < 0.9 else Z).cross(normal).normalized()
        v = normal.cross(u)
        neighbors = [p for p in normals if abs(normal.dot(p) - (0 if n == 6 else 1 / sqrt(5))) < 0.0001]
        neighbors.sort(key=lambda p: atan2(p.dot(v), p.dot(u)))
        corners = [
            (normal + p + neighbors[(j + 1) % len(neighbors)]).normalized() for j, p in enumerate(neighbors)
        ]
        poly = []
        for p in corners:
            idx = next((i for i, q in enumerate(points) if (q - p).length < 0.00001), len(points))
            if idx == len(points):
                points.append(p)
            poly.append(idx)
        polygons.append(poly)
        center = normal.dot(corners[0]) * normal
        up = v if n == 6 else (corners[0] - center).normalized()
        mounts[label] = Matrix((up.cross(normal), up, normal)).transposed().to_quaternion()
    assert len(points) == (8 if n == 6 else 20)
    return points, polygons, mounts, center.length


def make_mesh(name, data):
    geo = bpy.data.meshes.new(name)
    geo.from_pydata(data[0], [], data[1])
    geo.update()
    return geo


def obj(name, mesh):
    thing = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(thing)
    return thing


def rigid(thing, passive=False):
    bpy.context.view_layer.objects.active = thing
    bpy.ops.rigidbody.object_add()
    r = thing.rigid_body
    r.type = "PASSIVE" if passive else "ACTIVE"
    r.collision_shape = "BOX" if passive else "CONVEX_HULL"
    r.use_margin = True
    r.collision_margin = 0.012
    return r


def simulate(n):
    steps = 96
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.fps = FPS
    # One scene unit is the 12 mm circumradius of the die, played in slow motion.
    sc.gravity = (0, 0, -9.81 / 0.012 * 0.35**2)
    sc.frame_end = steps
    bpy.ops.mesh.primitive_cube_add(size=2, location=(0, 0, -1))
    tray = bpy.context.object
    tray.dimensions = (1100, 1100, 2)
    floor = rigid(tray, True)
    floor.friction = 0.80
    floor.restitution = 0.86
    env = sc.rigidbody_world
    env.point_cache.frame_end = steps
    env.substeps_per_frame = 7
    env.solver_iterations = 16
    geo = make_mesh("hull", solid(n))
    dice = []
    # Keep the launch positions used when selecting the takes. Dice are
    # spaced 40 radii apart so no other throw interferes with the recording.
    for seed, _, _ in THROWS[n]:
        i = seed % 400
        rng = random.Random(seed * 7919 + n)
        p = Vector(((i % 20 - 10) * 40, (i // 20 - 10) * 40, rng.uniform(2.0, 3.15)))
        throw = Vector((rng.uniform(6, 11), rng.uniform(-2, 2), rng.uniform(-4, 1)))
        axis = Vector((rng.uniform(-0.9, 0.9), rng.uniform(-1, 1), rng.uniform(-0.55, 0.55))).normalized()
        w = rng.uniform(12, 32)
        q = Quaternion((rng.gauss(0, 1), rng.gauss(0, 1), rng.gauss(0, 1), rng.gauss(0, 1))).normalized()
        die = obj(str(seed), geo)
        r = rigid(die)
        r.mass = 0.009
        r.friction = rng.uniform(0.40, 0.68)
        r.restitution = rng.uniform(0.56, 0.78)
        r.linear_damping = 0.16
        r.angular_damping = 0.55
        die.rotation_mode = "QUATERNION"
        # Bullet inherits both velocities when the animated body is released.
        for f in (1, 2, 3, 4):
            die.location = p + throw * ((f - 3) / FPS)
            die.rotation_quaternion = Quaternion(axis, (f - 3) * w / FPS) @ q
            die.keyframe_insert("location", frame=f)
            die.keyframe_insert("rotation_quaternion", frame=f)
            r.kinematic = f < 4
            r.keyframe_insert("kinematic", frame=f)
        dice.append((die, p, []))
    for f in range(1, steps + 1):
        sc.frame_set(f)
        if f < 3:
            continue
        for d, p, log in dice:
            m = d.matrix_world
            log.append(
                [
                    round(m.translation.x - p.x, 6),
                    round(m.translation.y - p.y, 6),
                    round(m.translation.z, 6),
                    *[round(x, 7) for x in m.to_quaternion()],
                ]
            )
    return [t[2] for t in dice]


def material(name, rgb, rough, coat=0, metallic=0):
    mat = bpy.data.materials.new(name)
    p = mat.node_tree.nodes.get("Principled BSDF")
    p.inputs["Base Color"].default_value = (*rgb, 1)
    p.inputs["Roughness"].default_value = rough
    p.inputs["Metallic"].default_value = metallic
    p.inputs["Coat Weight"].default_value = coat
    p.inputs["Coat Roughness"].default_value = 0.16
    return mat


def bevel(die, width):
    mod = die.modifiers.new("Round the corners", "BEVEL")
    mod.width = width
    mod.segments = 6
    mod.material = 1
    mod.harden_normals = True
    mod.use_clamp_overlap = False
    mask = die.modifiers.new("Polished faces", "WEIGHTED_NORMAL")
    mask.keep_sharp = True


PIPS = [[], [4], [0, 8], [0, 4, 8], [0, 2, 6, 8], [0, 2, 4, 6, 8], [0, 2, 3, 5, 6, 8]]


def build(side):
    mesh = solid(side)
    die = obj("Ivory", make_mesh("Die", mesh))
    coat = material("Enamel", (0.89, 0.845, 0.765), 0.20, 0.38)
    trim = material("Chamfer", (0.65, 0.52, 0.34), 0.20, 0.21, 0.46)
    ink = material("Inlay", (0.002, 0.009, 0.014), 0.38)
    ink.node_tree.nodes.get("Principled BSDF").inputs["Specular IOR Level"].default_value = 0.06
    nt = ink.node_tree
    weight = nt.nodes.new("ShaderNodeLayerWeight")
    weight.inputs["Blend"].default_value = 0.5
    fade = nt.nodes.new("ShaderNodeValToRGB")
    ramp = fade.color_ramp
    ramp.interpolation = "EASE"
    ramp.elements[0].position = 0.096
    ramp.elements[0].color = (0.002, 0.008, 0.009, 1)
    ramp.elements[1].position = 0.51
    ramp.elements[1].color = (0.31, 0.31, 0.29, 1)
    nt.links.new(weight.outputs["Facing"], fade.inputs[0])
    nt.links.new(fade.outputs["Color"], nt.nodes.get("Principled BSDF").inputs["Base Color"])
    die.data.materials.append(coat)
    die.data.materials.append(trim)
    bevel(die, 0.082 if side == 6 else 0.034)
    if side == 12:
        font = bpy.data.fonts.load(FONT)
    for f, rot in mesh[2].items():
        if side == 12:
            data = bpy.data.curves.new("Letter", "FONT")
            data.body = str(f)
            data.font = font
            data.align_x = "CENTER"
            data.align_y = "CENTER"
            data.resolution_u = 7
            glyph = obj(str(f), data)
            bpy.context.view_layer.objects.active = glyph
            glyph.select_set(True)
            bpy.ops.object.convert(target="MESH")
            glyph.select_set(False)
            size = glyph.dimensions
            w = min(0.718 / size.x, 0.48 / size.y)
            ctr = sum((Vector(p) for p in glyph.bound_box), Vector()) / 8
            for p in glyph.data.vertices:
                p.co = (p.co - ctr) * w
            glyph.data.materials.append(ink)
            glyph.parent = die
            glyph.rotation_mode = "QUATERNION"
            glyph.rotation_quaternion = rot
            glyph.location = rot @ Vector((0, -0.028 if f in (6, 9) else -0.035, mesh[3] + 0.001))
            if f in (6, 9):
                bpy.ops.mesh.primitive_cube_add(size=1)
                mark = bpy.context.object
                mark.scale = (0.21, 0.035, 0.002)
                mark.parent = die
                mark.rotation_mode = "QUATERNION"
                mark.rotation_quaternion = rot
                mark.data.materials.append(ink)
                mark.location = rot @ Vector((0, -0.303, mesh[3] + 0.001))
                mark.select_set(False)
        else:
            for i in PIPS[f]:
                bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=0.105, depth=0.002)
                pip = bpy.context.object
                pip.parent = die
                pip.data.materials.append(ink)
                pip.location = rot @ Vector(((i % 3 - 1) * 0.294, (i // 3 - 1) * 0.294, mesh[3] + 0.0001))
                pip.rotation_mode = "QUATERNION"
                pip.rotation_quaternion = rot
                pip.select_set(False)
    die.rotation_mode = "QUATERNION"
    return die


def scene(side):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    sc.cycles.device = "CPU"
    sc.cycles.max_bounces = 3
    sc.cycles.diffuse_bounces = 1
    sc.cycles.glossy_bounces = 2
    sc.cycles.use_denoising = False
    sc.cycles.use_adaptive_sampling = False
    sc.render.use_persistent_data = True
    sc.render.film_transparent = True
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_mode = "RGBA"
    sc.render.resolution_percentage = 100
    sc.view_settings.view_transform = "AgX"
    sc.view_settings.look = "AgX - Medium High Contrast"
    w = bpy.data.worlds.new("Room")
    w.color = (0.22, 0.24, 0.275)
    sc.world = w

    def area(name, position, power, width, height, color):
        a = bpy.data.lights.new(name, "AREA")
        a.energy = power
        a.shape = "RECTANGLE"
        a.size = width
        a.size_y = height
        a.color = color
        lamp = obj(name, a)
        lamp.location = position
        lamp.rotation_euler = (Z - Vector(position)).to_track_quat("-Z", "Y").to_euler()

    area("Window", (-3.65, 1.3, 8.3), 910, 4.2, 3.1, (1, 0.935, 0.838))
    area("Rim", (3, 4.8, 4.2), 450, 3.1, 0.9, (0.78, 0.94, 1))
    area("Fill", (6, -3, 3), 68, 2, 4, (0.68, 0.9, 1))
    area("Front", (-3, -6, 2), 45, 3, 0.65, (0.60, 0.85, 1))
    bpy.ops.mesh.primitive_plane_add(size=200)
    ground = bpy.context.object
    ground.data.materials.append(material("Baize", (0.018, 0.067, 0.064), 0.9))
    ground.visible_camera = False
    ground.select_set(False)
    bpy.ops.object.camera_add()
    cam = sc.camera = bpy.context.object
    cam.select_set(False)
    tilt = radians(18 if side == 6 else 10)
    cam.data.type = "PERSP"
    cam.data.lens = 36 * 16 / SPAN
    cam.rotation_euler = (tilt, 0, 0)
    return sc, build(side), cam


SPAN = 2.16


def prepare(n, f, die, cam, log, offset):
    frames = []
    center = Vector(log[-1][:3])
    prev = None
    for j, k in enumerate(log):
        # Rotate the camera position around the table to show the number upright.
        r = offset @ Quaternion(k[3:])
        if prev and r.dot(prev) < 0:
            r.negate()
        prev = r
        delta = offset @ (Vector(k[:3]) - center)
        # Follow the die. The frame origin and contact shadow are packed with the clip.
        die.location = (0, 0, k[2])
        die.rotation_quaternion = r
        cam.location = Vector((0, 0, k[2])) + cam.rotation_euler.to_quaternion() @ Vector((0, 0, 16))
        cam.keyframe_insert("location", frame=j + 1)
        for prop in ("location", "rotation_quaternion"):
            die.keyframe_insert(prop, frame=j + 1)
        frames.append([round(float(v), 5) for v in delta])
    up = max(solid(n)[2], key=lambda i: (prev @ solid(n)[2][i] @ Z).z)
    if up != f or (prev @ solid(n)[2][f] @ Z).z < 0.9997:
        raise ValueError(f"Recheck D{n} take {f}, landed on {up}. Physics engines can differ across builds.")
    return frames


def gild():
    def inputs(name):
        return bpy.data.materials[name].node_tree.nodes["Principled BSDF"].inputs

    p = inputs("Enamel")
    p["Base Color"].default_value = (0.99, 0.492, 0.064, 1)
    p["Metallic"].default_value = 0.38
    p["Roughness"].default_value = 0.235
    p["Coat Weight"].default_value = 0.35
    p = inputs("Chamfer")
    p["Base Color"].default_value = (0.85, 0.374, 0.047, 1)
    p["Metallic"].default_value = 0.67
    ramp = next(
        node for node in bpy.data.materials["Inlay"].node_tree.nodes if node.type == "VALTORGB"
    ).color_ramp
    ramp.elements[1].color = (0.287, 0.097, 0.006, 1)
    ramp.elements[0].color = (0.016, 0.005, 0.001, 1)


def render(n, tracks):
    sc, die, cam = scene(n)
    sc.render.use_motion_blur = True
    sc.render.motion_blur_shutter = 0.29
    sc.render.fps = FPS
    sc.render.image_settings.compression = 8
    for f, (_, rotation, stop) in enumerate(THROWS[n], 1):
        folder = ROOT / f"{n}-{f}"
        folder.mkdir(parents=True, exist_ok=True)
        die.animation_data_clear()
        cam.animation_data_clear()
        frames = prepare(n, f, die, cam, tracks[f - 1][: stop + 1], Quaternion(Z, rotation))
        path = dict(sides=n, face=f, tilt=cam.rotation_euler.x, span=SPAN, frames=frames)
        (folder / "frames.json").write_text(json.dumps(path))
        for i in range(stop + 1):
            sc.cycles.samples = 40 if i == stop else 18
            sc.render.resolution_x = sc.render.resolution_y = 344 if i == stop else 232
            sc.frame_set(i + 1)
            sc.render.filepath = str(folder / f"{i:03d}.png")
            bpy.ops.render.render(write_still=True)
    # The hit highlight is a second exposure of the very same landing.
    gild()
    sc.render.use_motion_blur = False
    sc.cycles.samples = 38
    die.animation_data_clear()
    cam.animation_data_clear()
    for f, (_, rotation, stop) in enumerate(THROWS[n], 1):
        k = tracks[f - 1][stop]
        die.rotation_quaternion = Quaternion(Z, rotation) @ Quaternion(k[3:])
        die.location = (0, 0, k[2])
        cam.location = die.location + cam.rotation_euler.to_quaternion() @ Vector((0, 0, 16))
        sc.render.filepath = str(ROOT / f"{n}-{f}" / "gold.png")
        bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    for n in THROWS:
        render(n, simulate(n))
