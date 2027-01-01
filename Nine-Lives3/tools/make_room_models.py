"""Writes every model in room_*.py as an FBX file, or a picture of them.

blender -b --python tools/make_room_models.py -- <out folder> <data folder> [--only Name,Name] [--preview picture.png [--cell 3]]
"""
import importlib
import math
import os
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
ARGS = sys.argv[sys.argv.index("--") + 1:]


def arg(name, other=None):
    return ARGS[ARGS.index(name) + 1] if name in ARGS else other


def picture(obs, path, cell):
    """All of them side by side, seen from the front and a little to the right."""
    cols = math.ceil(math.sqrt(len(obs) * 1.6))
    rows = math.ceil(len(obs) / cols)
    for i, o in enumerate(obs):
        size = max(o.dimensions.y, o.dimensions.z, o.dimensions.x * .8) / 100
        k = min(1, cell * .82 / size) / 100
        o.scale = (k, k, k)
        lo = [min(v[a] for v in o.bound_box) * k for a in range(3)]
        hi = [max(v[a] for v in o.bound_box) * k for a in range(3)]
        o.location = (-(lo[0] + hi[0]) / 2, (i % cols) * cell - (lo[1] + hi[1]) / 2, (rows - 1 - i // cols) * cell - lo[2])
    sc = bpy.context.scene
    cam = bpy.data.objects.new("Cam", bpy.data.cameras.new("Cam"))
    sc.collection.objects.link(cam)
    cam.data.type, cam.data.clip_end = "ORTHO", 500
    w, h = cols * cell, rows * cell
    cam.data.ortho_scale = max(w, h) * 1.02
    aim = Vector((0, (cols - 1) * cell / 2, h / 2 - cell * .1))
    cam.location = aim + Vector((60, 18, 16))
    cam.rotation_euler = (aim - cam.location).to_track_quat("-Z", "Y").to_euler()
    sc.camera = cam
    for e, r in ((3.0, (52, 0, 60)), (1.2, (60, 0, 150))):
        l = bpy.data.objects.new("Sun", bpy.data.lights.new("Sun", "SUN"))
        l.data.energy, l.rotation_euler = e, [math.radians(q) for q in r]
        sc.collection.objects.link(l)
    sc.world = bpy.data.worlds.new("W")
    sc.world.use_nodes = True
    sc.world.node_tree.nodes["Background"].inputs[0].default_value = (.42, .40, .38, 1)
    sc.view_settings.view_transform = "Standard"
    sc.render.engine = "BLENDER_EEVEE_NEXT"
    sc.render.resolution_x, sc.render.resolution_y = (1700, int(1700 * h / w)) if w > h else (int(1700 * w / h), 1700)
    sc.render.filepath = path
    bpy.ops.render.render(write_still=True)


bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.scale_length = .01
from make_city import export  # noqa: E402  The factory reset must come first

MODELS = {}
for f in ("room_bank", "room_garage", "room_arcade", "room_home"):
    if os.path.exists(os.path.join(os.path.dirname(os.path.abspath(__file__)), f + ".py")):
        MODELS.update(importlib.import_module(f).MODELS)
only = arg("--only", "").split(",") if "--only" in ARGS else list(MODELS)
obs = [o for n in only for o in ([MODELS[n]().build()] if "--preview" in ARGS else MODELS[n]().parts())]
print("ROOMS", {o.name: len(o.data.polygons) for o in obs})
if "--preview" in ARGS:
    picture(obs, arg("--preview"), float(arg("--cell", 3)))
else:
    os.makedirs(ARGS[0], exist_ok=True)
    for o in obs:
        export([o], os.path.join(ARGS[0], f"SM_{o.name}.fbx"))
