"""Imports the district's textures and models and builds its materials. Runs inside the Unreal Editor.

Materials follow two world values the game changes over time: Night (0 to 1) and Wet (0 to 1).
"""
import json
import glob
import os

import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
ART = os.path.join(ROOT, "Intermediate")
DST = "/Game/City"
FORCE = "-force" in unreal.SystemLibrary.get_command_line().lower()
SLOTS = "Plaster Brick Concrete Trim Asphalt Paving Wood Sand Grass Roof Glass Metal Neon Lamp Leaf Paint Pane Rubber Cloth".split()
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
P = unreal.MaterialProperty


def fresh(src, asset):
    f = os.path.join(ROOT, "Content", asset[6:] + ".uasset")
    return not FORCE and os.path.exists(f) and os.path.getmtime(f) > os.path.getmtime(src)


def run(src, folder, options=None):
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.options = src, folder, options
    t.automated = t.replace_existing = t.save = True
    tools.import_asset_tasks([t])


def textures():
    for f in glob.glob(os.path.join(ART, "Textures", "*.jpg")):
        n = os.path.splitext(os.path.basename(f))[0]
        path = f"{DST}/Textures/{n}"
        if fresh(f, path):
            continue
        run(f, f"{DST}/Textures")
        t = lib.load_asset(path)
        if n.endswith("NormalDX"):
            t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            t.set_editor_property("srgb", False)
        if n.endswith("Roughness"):
            t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            t.set_editor_property("srgb", False)
        lib.save_loaded_asset(t)


def collection():
    path = f"{DST}/Materials/MPC_World"
    if lib.does_asset_exist(path):
        return lib.load_asset(path)
    c = tools.create_asset("MPC_World", f"{DST}/Materials", unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    values = []
    for n in ("Night", "Wet"):
        v = unreal.CollectionScalarParameter()
        v.set_editor_property("parameter_name", n)
        v.set_editor_property("default_value", 0.0)
        values.append(v)
    c.set_editor_property("scalar_parameters", values)
    lib.save_loaded_asset(c)
    return c


class Graph:
    """Small helper so each material reads as a formula."""

    def __init__(self, name):
        path = f"{DST}/Materials/{name}"
        self.m = lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name, f"{DST}/Materials", unreal.Material, unreal.MaterialFactoryNew())
        mel.delete_all_material_expressions(self.m)
        self.y = 0
        for use in ("used_with_instanced_static_meshes", "used_with_nanite"):
            self.m.set_editor_property(use, True)

    def node(self, cls, inputs=(), **props):
        self.y += 90
        e = mel.create_material_expression(self.m, getattr(unreal, "MaterialExpression" + cls), -900 + (self.y % 700), self.y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        for pin, src in inputs:
            src, out = src if isinstance(src, tuple) else (src, "")
            if not mel.connect_material_expressions(src, out, e, pin):
                raise RuntimeError(f"{self.m.get_name()}: cannot connect {pin} on {cls}")
        return e

    def num(self, v):
        return self.node("Constant", r=v)

    def _in(self, v):
        return self.num(v) if isinstance(v, (int, float)) else v

    def mul(self, a, b):
        return self.node("Multiply", (("A", self._in(a)), ("B", self._in(b))))

    def add(self, a, b):
        return self.node("Add", (("A", self._in(a)), ("B", self._in(b))))

    def lerp(self, a, b, t):
        return self.node("LinearInterpolate", (("A", self._in(a)), ("B", self._in(b)), ("Alpha", self._in(t))))

    def sat(self, a):
        return self.node("Saturate", (("", a),))

    def rgb(self, r, g, b):
        return self.node("Constant3Vector", constant=unreal.LinearColor(r, g, b, 1))

    def world(self, name):
        return self.node("CollectionParameter", collection=MPC, parameter_name=name)

    def tex(self, name, scale=1.0, kind="Color", uv=None):
        t = lib.load_asset(f"{DST}/Textures/T_{name}_{kind}")
        uv = uv or self.node("TextureCoordinate", u_tiling=scale, v_tiling=scale)
        st = dict(Color=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, NormalDX=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, Roughness=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)[kind]
        return self.node("TextureSample", (("UVs", uv),), texture=t, sampler_type=st)

    def out(self, prop, src):
        src, pin = src if isinstance(src, tuple) else (src, "")
        mel.connect_material_property(src, pin, prop)

    def done(self):
        mel.recompile_material(self.m)
        lib.save_loaded_asset(self.m)
        return self.m


def surface(slot, tex, scale, gain, contrast=1.0, ground=False, metal=0.0, rough=None, normal=1.0):
    """Vertex colour carries the paint. The photo texture adds grain, bumps and wear."""
    g = Graph(f"M_{slot}")
    vc = g.node("VertexColor")
    grey = g.node("Desaturation", (("", (g.tex(tex, scale), "RGB")), ("Fraction", g.num(1.0))))
    detail = g.lerp(1.0, g.mul(grey, gain), contrast)
    # Broad, soft patches stop big walls and roads looking flat
    wp = g.node("WorldPosition")
    sum_ = g.node("ComponentMask", (("", wp),), r=True, g=True, b=False, a=False)
    big = g.node("Desaturation", (("", (g.tex("Concrete", uv=g.mul(sum_, .00041)), "RGB")), ("Fraction", g.num(1.0))))
    patch = g.sat(g.add(g.mul(big, 1.3), .42))
    base = g.mul(g.mul((vc, ""), detail), patch)
    wet = g.world("Wet")
    r = g.mul((g.tex(tex, scale, "Roughness"), "R"), 1.0) if rough is None else g.num(rough)
    if ground:
        puddle = g.sat(g.mul(g.add(g.mul(big, -4.2), 2.25), 1.0))
        film = g.mul(wet, g.lerp(.62, 1.0, puddle))
        r = g.lerp(r, g.lerp(.34, .035, puddle), film)
        base = g.mul(base, g.lerp(1.0, .52, wet))
        nrm = g.lerp((g.tex(tex, scale, "NormalDX"), "RGB"), g.rgb(0, 0, 1), g.mul(puddle, wet))
    else:
        r = g.lerp(r, g.mul(r, .55), wet)
        base = g.mul(base, g.lerp(1.0, .80, wet))
        nrm = g.lerp(g.rgb(0, 0, 1), (g.tex(tex, scale, "NormalDX"), "RGB"), normal)
    g.out(P.MP_BASE_COLOR, base)
    g.out(P.MP_ROUGHNESS, r)
    g.out(P.MP_NORMAL, nrm)
    g.out(P.MP_METALLIC, g.num(metal))
    return g.done()


def plain(slot, rough, metal=0.0, tint=False, coat=False):
    g = Graph(f"M_{slot}")
    c = g.node("VertexColor")
    if tint:
        c = g.mul(c, g.node("VectorParameter", parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1)))
    if coat:
        g.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT)
        g.out(P.MP_CUSTOM_DATA0, g.num(1.0))
        g.out(P.MP_CUSTOM_DATA1, g.num(.06))
    g.out(P.MP_BASE_COLOR, c)
    g.out(P.MP_ROUGHNESS, g.lerp(rough, rough * .5, g.world("Wet")))
    g.out(P.MP_METALLIC, g.num(metal))
    return g.done()


def cloth():
    """Soft fabric: a fine weave with light catching its edges."""
    g = Graph("M_Cloth")
    vc = g.node("VertexColor")
    g.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLOTH)
    grain = g.node("Desaturation", (("", (g.tex("Plaster", 3.0), "RGB")), ("Fraction", g.num(1.0))))
    c = g.mul(vc, g.lerp(1.0, g.mul(grain, 1.45), .35))
    g.out(P.MP_BASE_COLOR, c)
    g.out(P.MP_SUBSURFACE_COLOR, g.mul(c, .45))
    g.out(P.MP_CUSTOM_DATA0, g.num(.6))
    g.out(P.MP_ROUGHNESS, g.num(.8))
    g.out(P.MP_NORMAL, g.lerp(g.rgb(0, 0, 1), (g.tex("Plaster", 3.0, "NormalDX"), "RGB"), .35))
    return g.done()


def glass():
    g = Graph("M_Glass")
    vc, night = g.node("VertexColor"), g.world("Night")
    lit = g.mul((vc, "A"), night)
    g.out(P.MP_BASE_COLOR, g.lerp(g.rgb(.016, .026, .036), g.mul(vc, .10), lit))
    g.out(P.MP_ROUGHNESS, g.num(.07))
    g.out(P.MP_SPECULAR, g.num(.85))
    g.out(P.MP_EMISSIVE_COLOR, g.mul(vc, g.mul(lit, 1.5)))
    return g.done()


def glowing(slot, day, dark):
    g = Graph(f"M_{slot}")
    vc = g.node("VertexColor")
    boost = g.node("ScalarParameter", parameter_name="Boost", default_value=1.0)
    power = g.mul(g.mul(g.lerp(day, dark, g.world("Night")), (vc, "A")), boost)
    tint = g.node("VectorParameter", parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1))
    c = g.mul(vc, tint)
    g.out(P.MP_BASE_COLOR, g.mul(c, .5))
    g.out(P.MP_ROUGHNESS, g.num(.4))
    g.out(P.MP_EMISSIVE_COLOR, g.mul(c, power))
    return g.done()


def leaf():
    g = Graph("M_Leaf")
    g.m.set_editor_property("two_sided", True)
    g.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    vc = g.node("VertexColor")
    grain = g.node("Desaturation", (("", (g.tex("Grass", 1.6), "RGB")), ("Fraction", g.num(1.0))))
    c = g.mul(vc, g.add(g.mul(grain, 2.6), .42))
    g.out(P.MP_BASE_COLOR, c)
    g.out(P.MP_SUBSURFACE_COLOR, g.mul(c, .45))
    g.out(P.MP_ROUGHNESS, g.num(.75))
    g.out(P.MP_NORMAL, (g.tex("Grass", 1.6, "NormalDX"), "RGB"))
    wp = g.node("WorldPosition")
    x = g.node("ComponentMask", (("", wp),), r=True, g=False, b=False, a=False)
    y = g.node("ComponentMask", (("", wp),), r=False, g=True, b=False, a=False)
    phase = g.add(g.mul(g.node("Time"), .28), g.mul(g.add(x, y), .0011))
    sway = g.mul(g.node("Sine", (("", phase),)), 4.5)
    g.out(P.MP_WORLD_POSITION_OFFSET, g.mul(sway, g.rgb(1, .6, .15)))
    return g.done()


def pane():
    g = Graph("M_Pane")
    g.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    g.m.set_editor_property("two_sided", True)
    g.m.set_editor_property("used_with_nanite", False)
    g.out(P.MP_BASE_COLOR, g.node("VertexColor"))
    g.out(P.MP_OPACITY, g.num(.16))
    g.out(P.MP_ROUGHNESS, g.num(.05))
    return g.done()


def sea():
    g = Graph("M_Sea")
    wp = g.node("ComponentMask", (("", g.node("WorldPosition")),), r=True, g=True, b=False, a=False)
    waves = []
    for scale, vx, vy in ((.00062, .010, .016), (.0017, -.018, .012)):
        uv = g.node("Panner", (("Coordinate", g.mul(wp, scale)),), speed_x=vx, speed_y=vy)
        waves.append((g.tex("Sand", kind="NormalDX", uv=uv), "RGB"))
    n = g.lerp(waves[0], waves[1], .5)
    g.out(P.MP_NORMAL, g.lerp(g.rgb(0, 0, 1), n, .55))
    y = g.node("ComponentMask", (("", g.node("WorldPosition")),), r=False, g=True, b=False, a=False)
    deep = g.sat(g.mul(g.add(y, -13500.0), .00012))
    g.out(P.MP_BASE_COLOR, g.lerp(g.rgb(.045, .28, .27), g.rgb(.006, .055, .095), deep))
    g.out(P.MP_ROUGHNESS, g.num(.06))
    g.out(P.MP_SPECULAR, g.num(.6))
    return g.done()


def beacon():
    """Soft column of light for objectives."""
    g = Graph("M_Marker")
    g.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    g.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    g.m.set_editor_property("two_sided", True)
    g.m.set_editor_property("used_with_nanite", False)
    tint = g.node("VectorParameter", parameter_name="Tint", default_value=unreal.LinearColor(1, .62, .12, 1))
    v = g.node("ComponentMask", (("", g.node("TextureCoordinate")),), r=False, g=True, b=False, a=False)
    fade = g.sat(g.add(1.0, g.mul(v, -2.5)))
    g.out(P.MP_EMISSIVE_COLOR, g.mul(tint, g.mul(g.mul(fade, fade), g.lerp(1.6, 1.0, g.world("Night")))))
    return g.done()


def puff():
    """Smoke and dust with soft edges, lit by the sky."""
    g = Graph("M_Puff")
    g.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    g.m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
    g.m.set_editor_property("used_with_nanite", False)
    colour = g.node("VectorParameter", parameter_name="Color", default_value=unreal.LinearColor(.7, .7, .7, 1))
    fade = g.node("ScalarParameter", parameter_name="Fade", default_value=1.0)
    rim = g.node("Fresnel", exponent=1.4, base_reflect_fraction=0.0)
    core = g.sat(g.add(1.0, g.mul(rim, -1.25)))
    g.out(P.MP_BASE_COLOR, colour)
    g.out(P.MP_ROUGHNESS, g.num(1.0))
    g.out(P.MP_OPACITY, g.node("DepthFade", (("Opacity", g.mul(g.mul(core, fade), .62)),), fade_distance_default=25.0))
    return g.done()


def materials():
    script = os.path.join(ROOT, "tools", "import_city.py")
    if fresh(script, f"{DST}/Materials/M_Puff"):
        return {k: lib.load_asset(f"{DST}/Materials/M_{k}") for k in SLOTS}
    m = dict(
        Plaster=surface("Plaster", "Plaster", .55, 1.45, .35, normal=.45), Brick=surface("Brick", "Brick", 1.0, 2.6, 1.0),
        Concrete=surface("Concrete", "Concrete", .7, 1.75, .7), Trim=surface("Trim", "Plaster", .8, 1.45, .3, rough=.62, normal=.35),
        Asphalt=surface("Asphalt", "Asphalt", .8, 3.0, .8, ground=True), Paving=surface("Paving", "Paving", .7, 2.0, .9, ground=True),
        Wood=surface("Wood", "Wood", .8, 2.4, .9), Sand=surface("Sand", "Sand", .5, 1.7, .7), Grass=surface("Grass", "Grass", .8, 2.6, .9),
        Roof=surface("Roof", "Asphalt", .5, 3.0, .7, ground=True), Glass=glass(), Metal=plain("Metal", .36, .85), Neon=glowing("Neon", .9, 5.0),
        Lamp=glowing("Lamp", .6, 14.0), Leaf=leaf(), Paint=plain("Paint", .30, tint=True, coat=True), Pane=pane(), Rubber=plain("Rubber", .85),
        Cloth=cloth())
    sea()
    beacon()
    puff()
    return m


def meshes(mats):
    ui = unreal.FbxImportUI()
    ui.automated_import_should_detect_type = False
    ui.import_materials = ui.import_textures = ui.import_as_skeletal = ui.import_animations = False
    ui.import_mesh = True
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    d = ui.static_mesh_import_data
    d.set_editor_property("combine_meshes", True)
    d.set_editor_property("auto_generate_collision", False)
    d.set_editor_property("one_convex_hull_per_ucx", True)
    d.set_editor_property("generate_lightmap_u_vs", False)
    d.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
    d.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    done = 0
    for f in sorted(glob.glob(os.path.join(ART, "City", "SM_*.fbx"))):
        n = os.path.splitext(os.path.basename(f))[0]
        path = f"{DST}/Kit/{n}"
        if fresh(f, path):
            # A run that was cut short can leave a model without its materials
            slots = [x.get_editor_property("material_interface") for x in lib.load_asset(path).static_materials]
            if all(x and x.get_name().startswith("M_") for x in slots):
                continue
        run(f, f"{DST}/Kit", ui)
        s = lib.load_asset(path)
        if not s:
            unreal.log_error(f"NL3 city import failed: {n}")
            continue
        names = [str(x.get_editor_property("material_slot_name")) for x in s.static_materials]
        for i, k in enumerate(names):
            s.set_material(i, lib.load_asset(f"{DST}/Materials/M_Marker") if n == "SM_Marker" else mats[k])
        ns = s.get_editor_property("nanite_settings")
        ns.enabled = "Pane" not in names and n not in ("SM_Marker", "SM_Bulb")
        s.set_editor_property("nanite_settings", ns)
        lib.save_loaded_asset(s)
        done += 1
        unreal.log(f"NL3 city {n} nanite {ns.enabled} slots {','.join(names)}")
    unreal.log(f"NL3 city imported {done}")


def collision():
    """Sets the collision boxes that make_city.py wrote."""
    count = 0
    for n, boxes in json.load(open(os.path.join(ART, "City", "hulls.json"))).items():
        s = lib.load_asset(f"{DST}/Kit/SM_{n}")
        if not s:
            unreal.log_error(f"NL3 no model for collision: {n}")
            continue
        body = s.get_editor_property("body_setup")
        elems = []
        for x, y, z, sx, sy, sz, yaw in boxes:
            e = unreal.KBoxElem()
            for k, v in dict(center=unreal.Vector(x, y, z), rotation=unreal.Rotator(0, 0, yaw), x=sx, y=sy, z=sz).items():
                e.set_editor_property(k, v)
            elems.append(e)
        g = unreal.KAggregateGeom()
        g.set_editor_property("box_elems", elems)
        body.set_editor_property("agg_geom", g)
        lib.save_loaded_asset(s, False)
        got = len(s.get_editor_property("body_setup").get_editor_property("agg_geom").get_editor_property("box_elems"))
        if got != len(boxes):
            unreal.log_error(f"NL3 collision not kept: {n} {got} of {len(boxes)}")
        count += got
    unreal.log(f"NL3 city collision boxes {count}")


textures()
MPC = collection()
meshes(materials())
collision()
unreal.log("NL3 city done")
