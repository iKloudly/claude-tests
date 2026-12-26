"""The animation set shared by every animal, posed in code with two-bone leg IK."""
import math
import os

import bpy
from mathutils import Euler, Matrix, Vector

FPS = 30
TAU = math.tau
sin, cos = math.sin, math.cos
LEGS = {
    "fl": ("farm_l", "flow_l", "fpaw_l"), "fr": ("farm_r", "flow_r", "fpaw_r"),
    "hl": ("thigh_l", "shin_l", "hpaw_l"), "hr": ("thigh_r", "shin_r", "hpaw_r"),
}


def ease(t):
    t = max(0, min(1, t))
    return t * t * (3 - 2 * t)


def keys(t, *pairs):
    """Smooth interpolation through (time, value) pairs."""
    if t <= pairs[0][0]:
        return pairs[0][1]
    for (a, x), (b, y) in zip(pairs, pairs[1:]):
        if t <= b:
            return x + (y - x) * ease((t - a) / (b - a))
    return pairs[-1][1]


class Pose:
    """Offsets from the standing pose. Angles in degrees: (roll, pitch, yaw), pitch up is positive."""

    def __init__(self):
        self.move = Vector((0, 0, 0))
        self.rot = {}
        self.feet = {k: Vector((0, 0, 0)) for k in LEGS}
        self.toe = {k: 0.0 for k in LEGS}
        self.body_feet = False  # True: feet move with the body instead of staying on the ground

    def turn(self, bone, roll=0, pitch=0, yaw=0):
        a = self.rot.get(bone, (0, 0, 0))
        self.rot[bone] = (a[0] + roll, a[1] + pitch, a[2] + yaw)

    def tail(self, pitch=0, yaw=0, curl=0):
        for i in range(1, 5):
            self.turn(f"tail{i}", 0, (pitch if i == 1 else 0) + curl, yaw)

    def ears(self, pitch=0, out=0):
        self.turn("ear_l", out, pitch, 0)
        self.turn("ear_r", -out, pitch, 0)


def apply(rig, pose, frame):
    bones = rig.data.bones
    rest = {b.name: b.matrix_local.copy() for b in bones}
    for m in rest.values():
        m.translation *= .01
    out = _solve(rest, bones, pose)
    for pb in rig.pose.bones:
        n, par = pb.name, pb.parent
        local = rest[par.name].inverted() @ rest[n] if par else rest[n]
        now = out[par.name].inverted() @ out[n] if par else out[n]
        basis = local.inverted() @ now
        pb.rotation_mode = "QUATERNION"
        q = basis.to_quaternion()
        last = _last.get(n)
        if last and last.dot(q) < 0:
            q.negate()
        _last[n] = q
        pb.location, pb.rotation_quaternion = basis.to_translation() * 100, q
        pb.keyframe_insert("rotation_quaternion", frame=frame)
        if n == "pelvis":
            pb.keyframe_insert("location", frame=frame)


_last = {}


def _solve(rest, bones, pose):
    out = {}
    legs_done = set()

    def rot(name):
        r, p, y = pose.rot.get(name, (0, 0, 0))
        return Euler((math.radians(r), math.radians(-p), math.radians(y)), "XYZ").to_matrix().to_4x4()

    for b in bones:
        n, par = b.name, b.parent
        if n in legs_done:
            continue
        if par is None:
            out[n] = rest[n].copy()
            continue
        carry = out[par.name] @ rest[par.name].inverted()
        m = carry @ rest[n]
        if n == "pelvis":
            pivot = Vector((-.05, 0, .50))
            m = Matrix.Translation(pivot + pose.move) @ rot(n) @ Matrix.Translation(-pivot) @ m
        else:
            at = m.to_translation()
            m = Matrix.Translation(at) @ rot(n) @ Matrix.Translation(-at) @ m
        out[n] = m
        leg = next((k for k, v in LEGS.items() if v[0] == n), None)
        if not leg:
            continue
        up, lo, paw = LEGS[leg]
        legs_done.update((lo, paw))
        A, B, C = (rest[x].to_translation() for x in (up, lo, paw))
        c3 = carry.to_3x3()
        target = C + pose.feet[leg]
        if pose.body_feet:
            target = carry @ target
        hip = m.to_translation()
        l1, l2 = (B - A).length, (C - B).length
        d = target - hip
        dist = min(max(d.length, abs(l1 - l2) + .012), l1 + l2 - .003)
        d.normalize()
        pole = c3 @ Vector((-1, 0, 0) if leg[0] == "f" else (1, 0, 0))
        side = (pole - d * pole.dot(d)).normalized()
        a = (l1 * l1 - l2 * l2 + dist * dist) / (2 * dist)
        knee = hip + d * a + side * math.sqrt(max(l1 * l1 - a * a, 0))
        end = hip + d * dist
        q1 = (c3 @ (B - A)).rotation_difference(knee - hip).to_matrix()
        q2 = (c3 @ (C - B)).rotation_difference(end - knee).to_matrix()
        out[up] = Matrix.Translation(hip) @ (q1 @ c3 @ rest[up].to_3x3()).to_4x4()
        out[lo] = Matrix.Translation(knee) @ (q2 @ c3 @ rest[lo].to_3x3()).to_4x4()
        t = Euler((0, math.radians(-pose.toe[leg]), 0)).to_matrix()
        base = c3 if pose.body_feet else Matrix.Identity(3)
        out[paw] = Matrix.Translation(end) @ (t @ base @ rest[paw].to_3x3()).to_4x4()
    return out


# ---------------------------------------------------------------- moves
def stride(p, t, phase, length, lift, duty):
    """One foot's path: planted and sliding back for duty, then swinging forward."""
    u = (t + phase) % 1
    if u < duty:
        return length * (.5 - u / duty), 0, 0
    s = (u - duty) / (1 - duty)
    return length * (-.5 + ease(s)), lift * sin(s * math.pi), -45 * sin(s * math.pi) * (1 - s)


def gait(p, t, phases, length, lift, duty):
    for leg, ph in phases.items():
        x, z, toe = stride(p, t, ph, length, lift, duty)
        p.feet[leg] += Vector((x, 0, z))
        p.toe[leg] += toe


def idle(p, t):
    b = sin(t * TAU * 2)
    p.move.z = -.006 + .005 * b
    p.turn("chest", pitch=.8 * b)
    p.turn("head", pitch=-1.0 * b, yaw=9 * sin(t * TAU), roll=3 * sin(t * TAU))
    p.tail(yaw=9 * sin(t * TAU), curl=3 * sin(t * TAU + 1))
    p.ears(out=0, pitch=-14 * max(0, sin(t * TAU * 3 + 1)) ** 12)


def walk(p, t):
    gait(p, t, dict(hl=0, fl=.25, hr=.5, fr=.75), .26, .075, .62)
    p.move.z = -.018 + .008 * cos(t * TAU * 2)
    p.turn("pelvis", roll=3 * sin(t * TAU), yaw=4 * cos(t * TAU))
    p.turn("chest", roll=-3 * sin(t * TAU), yaw=-7 * cos(t * TAU))
    p.turn("head", yaw=3 * cos(t * TAU), pitch=2 * cos(t * TAU * 2))
    p.tail(yaw=7 * sin(t * TAU), curl=3)


def trot(p, t):
    gait(p, t, dict(hl=0, fr=.03, hr=.5, fl=.53), .42, .12, .46)
    p.move.z = -.015 + .026 * cos(t * TAU * 2 + 2.4)
    p.turn("pelvis", pitch=1.5 * sin(t * TAU * 2), yaw=5 * cos(t * TAU))
    p.turn("chest", yaw=-9 * cos(t * TAU))
    p.turn("head", yaw=4 * cos(t * TAU), pitch=-2 * sin(t * TAU * 2))
    p.tail(yaw=5 * sin(t * TAU), pitch=6, curl=2 * sin(t * TAU * 2))


def run(p, t):
    gait(p, t, dict(hl=0, hr=.09, fl=.46, fr=.55), .78, .17, .34)
    s = sin(t * TAU + .4)
    p.move.z = .01 + .055 * sin(t * TAU * 1 + 2.2)
    p.move.x = .02 * s
    p.turn("pelvis", pitch=-13 * s)
    p.turn("spine", pitch=15 * s)
    p.turn("chest", pitch=11 * s)
    p.turn("neck", pitch=-14 - 8 * s)
    p.turn("head", pitch=12 - 7 * s)
    p.tail(pitch=-20, curl=-8 + 7 * sin(t * TAU - 1))
    p.ears(pitch=-22)


def jump(p, t):
    k = ease(t * 1.6)
    p.body_feet = True
    p.turn("pelvis", pitch=26 * k)
    p.turn("chest", pitch=6 * k)
    p.turn("head", pitch=-10 * k)
    for s in "lr":
        p.feet["f" + s] = Vector((.24, 0, .20)) * k
        p.feet["h" + s] = Vector((-.26, 0, .03)) * k
        p.toe["h" + s] = -50 * k
    p.tail(pitch=-25 * k, curl=-7 * k)


def fall(p, t):
    w = sin(t * TAU)
    p.body_feet = True
    p.turn("pelvis", pitch=-9)
    p.turn("head", pitch=12)
    for i, s in enumerate("lr"):
        o = w * (1 if i else -1) * .025
        p.feet["f" + s] = Vector((.17 + o, .05 * (1 - 2 * i), .13))
        p.feet["h" + s] = Vector((-.05 - o, .05 * (1 - 2 * i), .11))
    p.tail(pitch=35, yaw=9 * w, curl=6)
    p.ears(pitch=-15, out=12)


def land(p, t):
    k = keys(t, (0, .4), (.22, 1), (1, 0))
    p.move.z = -.19 * k
    p.turn("chest", pitch=-7 * k)
    p.turn("head", pitch=10 * k)
    p.tail(pitch=20 * k, curl=5 * k)


def crouch_base(p):
    p.move.z = -.215
    p.turn("neck", pitch=-26)
    p.turn("head", pitch=22)
    p.tail(pitch=-38, curl=-9)
    p.ears(pitch=-14, out=9)


def crouch(p, t):
    crouch_base(p)
    p.move.z += .004 * sin(t * TAU * 2)
    p.turn("tail3", yaw=20 * sin(t * TAU * 2))
    p.turn("tail4", yaw=26 * sin(t * TAU * 2 - .8))
    p.turn("head", yaw=6 * sin(t * TAU))


def sneak(p, t):
    crouch_base(p)
    gait(p, t, dict(hl=0, fl=.25, hr=.5, fr=.75), .24, .06, .66)
    p.turn("pelvis", yaw=5 * cos(t * TAU))
    p.turn("chest", roll=-5 * sin(t * TAU), yaw=-8 * cos(t * TAU))
    p.tail(yaw=5 * sin(t * TAU))


def climb(p, t):
    """Body upright against a wall in front. The game rotates nothing."""
    p.body_feet = True
    p.move = Vector((.12, 0, .12))
    p.turn("pelvis", pitch=80, roll=0)
    p.turn("neck", pitch=-22)
    p.turn("head", pitch=-26, yaw=0)
    for leg, ph in dict(fl=0, hr=.08, fr=.5, hl=.58).items():
        x, z, _ = stride(p, t, ph, .30, .05, .6)
        front = leg[0] == "f"
        p.feet[leg] = Vector((x + (.16 if front else -.02), .05 * (1 if leg[1] == "l" else -1), .20 + z))
        p.toe[leg] = 0
    p.turn("chest", yaw=8 * cos(t * TAU))
    p.tail(pitch=-20, yaw=9 * sin(t * TAU), curl=-4)


def swipe(side):
    def f(p, t):
        k = keys(t, (0, 0), (.22, -1), (.45, 1), (1, 0))
        up = keys(t, (0, 0), (.2, 1), (.55, .8), (1, 0))
        y = 1 if side == "l" else -1
        p.move.x = .07 * max(k, 0)
        p.turn("pelvis", pitch=9 * up)
        p.turn("chest", pitch=7 * up, yaw=-16 * y * k, roll=6 * y * up)
        p.turn("head", yaw=10 * y * k, pitch=-9 * up)
        p.feet["f" + side] = Vector((.12 * up + .20 * max(k, 0), -.14 * y * k, .30 * up))
        p.toe["f" + side] = 35 * up
        p.turn("jaw", pitch=-16 * up)
        p.ears(pitch=-25 * up, out=10 * up)
        p.tail(yaw=9 * k, curl=4 * up)
    return f


def slam(p, t):
    up = keys(t, (0, 0), (.38, 1), (.52, 0), (1, 0))
    hit = keys(t, (.42, 0), (.54, 1), (1, 0))
    p.move = Vector((.05 * hit, 0, .07 * up - .09 * hit))
    p.turn("pelvis", pitch=42 * up - 6 * hit)
    p.turn("head", pitch=-24 * up + 8 * hit)
    for s in "lr":
        p.feet["f" + s] = Vector((.10 * up + .20 * hit, 0, .52 * up))
        p.toe["f" + s] = 40 * up
    p.turn("jaw", pitch=-24 * max(up, hit))
    p.ears(pitch=-30 * max(up, hit), out=12)
    p.tail(pitch=-20 * up, curl=6 * hit)


def pounce(p, t):
    p.body_feet = True
    p.turn("pelvis", pitch=10 - 16 * t)
    p.turn("head", pitch=8)
    for i, s in enumerate("lr"):
        p.feet["f" + s] = Vector((.34, .03 * (1 - 2 * i), .27))
        p.feet["h" + s] = Vector((-.28, 0, .12))
        p.toe["f" + s], p.toe["h" + s] = 45, -55
    p.turn("jaw", pitch=-22)
    p.ears(pitch=-30, out=10)
    p.tail(pitch=-20, curl=-5)


def dodge(p, t):
    k = sin(math.pi * min(1, t * 1.05))
    p.body_feet = True
    p.move.z = -.16 * k
    p.turn("pelvis", roll=360 * ease(t))
    for leg in LEGS:
        p.feet[leg] = Vector((.10 if leg[0] == "h" else -.04, 0, .20)) * k
    p.turn("neck", pitch=-30 * k)
    p.tail(pitch=-40 * k, curl=-20 * k)


def hurt(p, t):
    k = keys(t, (0, 0), (.2, 1), (1, 0))
    p.move = Vector((-.07 * k, 0, -.05 * k))
    p.turn("chest", yaw=14 * k, pitch=6 * k)
    p.turn("head", yaw=20 * k, roll=22 * k)
    p.turn("jaw", pitch=-24 * k)
    p.ears(pitch=-35 * k, out=20 * k)
    p.tail(pitch=20 * k, curl=7 * k)


def knockout(p, t):
    k = keys(t, (0, 0), (.42, 1), (1, 1))
    b = sin(max(0, t - .42) * 17) * keys(t, (.42, 1), (1, 0))
    p.body_feet = True
    p.move.z = -.265 * k + .14 * sin(math.pi * min(1, t / .42)) + .02 * b
    p.turn("pelvis", roll=172 * k)
    for i, leg in enumerate(LEGS):
        p.feet[leg] = Vector((.05 * (1 if leg[0] == "f" else -1), 0, .10 + .02 * (i % 3))) * k
        p.toe[leg] = -45 * k
    p.turn("neck", pitch=-14 * k)
    p.turn("head", pitch=-12 * k, yaw=16 * k)
    p.turn("jaw", pitch=-20 * k)
    p.tail(pitch=-25 * k, yaw=7 * k)


def sit_base(p):
    p.move = Vector((-.03, 0, -.115))
    p.turn("pelvis", pitch=42)
    p.turn("spine", pitch=8)
    p.turn("neck", pitch=-22)
    p.turn("head", pitch=-28)
    for s in "lr":
        p.feet["f" + s] = Vector((-.10, 0, 0))
        p.feet["h" + s] = Vector((.13, .03 if s == "l" else -.03, 0))
    p.turn("tail1", pitch=-62)
    p.turn("tail2", pitch=-22, yaw=35)
    p.turn("tail3", pitch=-42, yaw=40)
    p.turn("tail4", pitch=-46, yaw=30)


def sit(p, t):
    sit_base(p)
    p.turn("head", yaw=13 * sin(t * TAU), roll=5 * sin(t * TAU * 2))
    p.turn("chest", pitch=1.2 * sin(t * TAU * 2))
    p.ears(pitch=-16 * max(0, sin(t * TAU * 3)) ** 12)


def drive(p, t):
    sit_base(p)
    for s in "lr":
        p.feet["f" + s] = Vector((.13, 0, .27))
        p.toe["f" + s] = 50
    p.turn("head", pitch=2 * sin(t * TAU * 2), roll=2 * sin(t * TAU))


def sleep(p, t):
    b = sin(t * TAU)
    p.move.z = -.36 + .010 * b
    p.turn("pelvis", roll=14)
    p.turn("spine", yaw=26)
    p.turn("chest", yaw=30, pitch=1.4 * b)
    p.turn("neck", yaw=26, pitch=-42)
    p.turn("head", yaw=20, pitch=12, roll=18)
    p.tail(pitch=-34, yaw=-30, curl=-6)
    for i, s in enumerate("lr"):
        p.feet["f" + s] = Vector((.09, .09, 0))
        p.feet["h" + s] = Vector((.18, .02 * (1 - 2 * i), 0))
    p.ears(pitch=-18, out=8)


def meow(p, t):
    k = keys(t, (0, 0), (.2, 1), (.65, .9), (1, 0))
    p.turn("neck", pitch=12 * k)
    p.turn("head", pitch=18 * k)
    p.turn("jaw", pitch=-32 * k)
    p.ears(pitch=-10 * k, out=8 * k)
    p.tail(pitch=14 * k, yaw=5 * sin(t * TAU))


def dance(p, t):
    s, d = sin(t * TAU), sin(t * TAU * 2)
    p.move = Vector((0, .05 * s, .03 + .035 * abs(d)))
    p.turn("pelvis", pitch=50, yaw=16 * s, roll=8 * s)
    p.turn("chest", yaw=-14 * s)
    p.turn("neck", pitch=-20)
    p.turn("head", pitch=-26, roll=18 * s)
    p.feet["fl"] = Vector((.12, .05, .62 + .13 * s))
    p.feet["fr"] = Vector((.12, -.05, .62 - .13 * s))
    p.feet["hl"] = Vector((.04, 0, .07 * max(0, s)))
    p.feet["hr"] = Vector((.04, 0, .07 * max(0, -s)))
    p.tail(pitch=-20, yaw=16 * s)


def talk(p, t):
    p.turn("jaw", pitch=-11 - 11 * sin(t * TAU * 5) * sin(t * TAU * 2 + 1))
    p.turn("head", pitch=5 * sin(t * TAU * 2), yaw=7 * sin(t * TAU), roll=5 * sin(t * TAU * 3))
    p.turn("chest", yaw=3 * sin(t * TAU))
    p.tail(yaw=11 * sin(t * TAU * 2), curl=3 * sin(t * TAU))
    p.feet["fl"] = Vector((.05, 0, .14)) * max(0, sin(t * TAU)) ** 2


# name: (function, seconds, loops)
MOVES = {
    "Idle": (idle, 4.0, True), "Walk": (walk, .80, True), "Trot": (trot, .50, True), "Run": (run, .42, True),
    "Jump": (jump, .33, False), "Fall": (fall, .60, True), "Land": (land, .30, False), "Crouch": (crouch, 2.4, True),
    "Sneak": (sneak, .90, True), "Climb": (climb, .56, True), "SwipeR": (swipe("r"), .33, False), "SwipeL": (swipe("l"), .33, False),
    "Slam": (slam, .60, False), "Pounce": (pounce, .50, False), "Dodge": (dodge, .42, False), "Hurt": (hurt, .40, False),
    "Knockout": (knockout, 1.0, False), "Sit": (sit, 4.0, True), "Drive": (drive, 2.0, True), "Sleep": (sleep, 3.6, True),
    "Meow": (meow, .70, False), "Dance": (dance, .96, True), "Talk": (talk, 2.4, True),
}


def bake(rig, name):
    fn, secs, loop = MOVES[name]
    n = max(2, round(secs * FPS))
    act = bpy.data.actions.new(name)
    rig.animation_data_create()
    rig.animation_data.action = act
    _last.clear()
    for f in range(n + 1):
        p = Pose()
        fn(p, f / n)
        apply(rig, p, f)
    return n


def export(rig, meshes, out, moves=True):
    """One FBX per mesh, plus one per move, all on the same skeleton."""
    opts = dict(use_selection=True, object_types={"ARMATURE", "MESH"}, add_leaf_bones=False, apply_scale_options="FBX_SCALE_NONE",
                axis_forward="-Y", axis_up="Z", primary_bone_axis="X", secondary_bone_axis="Y", mesh_smooth_type="FACE", colors_type="LINEAR")
    for ob in meshes:
        bpy.ops.object.select_all(action="DESELECT")
        rig.select_set(True)
        ob.select_set(True)
        bpy.context.view_layer.objects.active = rig
        bpy.ops.export_scene.fbx(filepath=os.path.join(out, f"SK_{ob.name}.fbx"), bake_anim=False, **opts)
    if not moves:
        return
    sc = bpy.context.scene
    sc.render.fps = FPS
    for name in MOVES:
        n = bake(rig, name)
        sc.frame_start, sc.frame_end = 0, n
        bpy.ops.object.select_all(action="DESELECT")
        rig.select_set(True)
        bpy.ops.export_scene.fbx(filepath=os.path.join(out, f"A_{name}.fbx"), bake_anim=True, bake_anim_use_all_actions=False,
                                 bake_anim_use_nla_strips=False, bake_anim_simplify_factor=0, **{**opts, "object_types": {"ARMATURE"}})
    print("EXPORTED", len(meshes), "meshes,", len(MOVES), "moves")


def contact_sheet(rig, ob, path):
    """Freezes poses from every move into one picture."""
    shots = [(m, f) for m in MOVES for f in ((.15, .6) if m in ("Walk", "Trot", "Run", "Climb", "Slam", "Knockout", "Dodge", "Sneak") else (.42,))]
    dg = None
    cols = 8
    for i, (m, f) in enumerate(shots):
        _last.clear()
        rig.animation_data_clear()
        p = Pose()
        MOVES[m][0](p, f)
        apply(rig, p, 0)
        bpy.context.scene.frame_set(0)
        dg = bpy.context.evaluated_depsgraph_get()
        me = bpy.data.meshes.new_from_object(ob.evaluated_get(dg))
        c = bpy.data.objects.new(f"{m}{f}", me)
        bpy.context.collection.objects.link(c)
        c.location = ((i % cols) * 1.75, 0, -(i // cols) * 1.6)
        c.scale = (.01, .01, .01)
        c.rotation_euler = (0, 0, math.radians(-22))
        bpy.ops.mesh.primitive_plane_add(size=1, location=(c.location.x, 0, c.location.z - .004))
        bpy.context.object.scale = (1.5, .8, 1)
        t = bpy.data.objects.new("T", bpy.data.curves.new("T", "FONT"))
        t.data.body, t.data.size = f"{m} {f}", .15
        t.location, t.rotation_euler = (c.location.x - .6, -.8, c.location.z - .17), (math.radians(90), 0, 0)
        bpy.context.collection.objects.link(t)
    ob.hide_render = True
    sc = bpy.context.scene
    rows = (len(shots) - 1) // cols + 1
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    sc.collection.objects.link(cam)
    cam.data.type, cam.data.ortho_scale = "ORTHO", cols * 1.78
    cam.location, cam.rotation_euler = ((cols - 1) * .875, -12, 1.9 - (rows - 1) * .8), (math.radians(84), 0, 0)
    sc.camera = cam
    for e, r in ((3, (45, 0, 35)), (1.4, (60, 0, -60))):
        l = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
        l.data.energy, l.rotation_euler = e, [math.radians(a) for a in r]
        sc.collection.objects.link(l)
    sc.world = bpy.data.worlds.new("W")
    sc.world.use_nodes = True
    sc.world.node_tree.nodes["Background"].inputs[0].default_value = (.4, .45, .55, 1)
    sc.view_settings.view_transform = "Standard"
    sc.render.engine = "BLENDER_EEVEE_NEXT"
    sc.render.resolution_x, sc.render.resolution_y = 1800, int(1800 * rows * 1.6 / (cols * 1.78)) + 60
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)
