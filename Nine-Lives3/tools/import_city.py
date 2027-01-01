"""Imports the district's textures and models and builds its materials. Runs inside the Unreal Editor.

Materials follow three world values the game changes over time: Night, Wet and Rain (each 0 to 1).
"""
import json
import glob
import os

import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
ART = os.path.join(ROOT, "Intermediate")
DST = "/Game/City"
FORCE = "-force" in unreal.SystemLibrary.get_command_line().lower()
SLOTS = ("Plaster Brick Concrete Trim Asphalt Paving Wood Sand Grass Roof Glass Metal Neon Lamp Leaf Paint Pane Rubber Cloth "
         "RoofTile Slate Cobble Stone PlasterWorn Hedge Bark Soil Corrugated Tile Marble").split()
# The average colour of each photo (0 to 255), which it is divided by so that the paint keeps its own brightness
MEAN = dict(Asphalt=(120, 120, 120), Bark=(139, 121, 77), Brick=(186, 147, 109), Cobble=(122, 115, 91), Concrete=(191, 179, 192), Grass=(66, 94, 36),
            Hedge=(151, 170, 114), Marble=(174, 174, 174), Metal=(155, 155, 155), Paving=(153, 144, 113), PlasterWorn=(160, 146, 134), Plaster=(196, 188, 182),
            RedBrick=(133, 106, 85), Road=(100, 100, 100), RoofTile=(145, 79, 44), Sand=(158, 136, 118), Slate=(122, 122, 120), Soil=(90, 62, 40),
            Stone=(151, 130, 108), Tile=(211, 222, 218), Wood=(82, 61, 44))
ASPECT = dict(Brick=.5, Cobble=.5, Concrete=.5, Plaster=.5, RedBrick=.5, Paving=2)  # Height over width, where a photo is not square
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
    old = lib.does_asset_exist(path)
    c = lib.load_asset(path) if old else tools.create_asset("MPC_World", f"{DST}/Materials", unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    values = list(c.get_editor_property("scalar_parameters"))
    have = {str(v.get_editor_property("parameter_name")) for v in values}
    if have >= {"Night", "Wet", "Rain"}:
        return c
    for n in ("Night", "Wet", "Rain"):
        if n in have:
            continue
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

    def node(self, cls, links=(), /, **props):
        self.y += 90
        e = mel.create_material_expression(self.m, getattr(unreal, "MaterialExpression" + cls), -900 + (self.y % 700), self.y)
        for k, v in props.items():
            e.set_editor_property(k, v)
        for pin, src in links:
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

    def uv(self, name, scale):
        return self.node("TextureCoordinate", u_tiling=scale, v_tiling=scale / ASPECT.get(name, 1))

    def tex(self, name, scale=1.0, kind="Color", uv=None):
        t = lib.load_asset(f"{DST}/Textures/T_{name}_{kind}")
        st = dict(Color=unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, NormalDX=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, Roughness=unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)[kind]
        # Shared sampling, because a material may use only sixteen samplers of its own
        return self.node("TextureSample", (("UVs", uv or self.uv(name, scale)),), texture=t, sampler_type=st, sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)

    def even(self, name, uv):
        """A photo divided by its average, so it only adds variation."""
        return self.mul((self.tex(name, uv=uv), "RGB"), self.rgb(*(1 / (c / 255) ** 2.2 for c in MEAN[name])))

    def grey(self, c, amount=1.0):
        return self.node("Desaturation", (("", c), ("Fraction", self._in(amount))))

    def step(self, a, start, width):
        """0 below start, 1 above start + width."""
        return self.sat(self.mul(self.add(a, -start), 1 / width))

    def part(self, v, axes):
        return self.node("ComponentMask", (("", v),), r="x" in axes, g="y" in axes, b="z" in axes, a=False)

    def paint(self):
        """The colour from Blender, times the colour a house was repainted with."""
        return self.mul(self.node("VertexColor"), self.node("VectorParameter", parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1)))

    def hlsl(self, code, result, **inputs):
        pins = []
        for k in inputs:
            c = unreal.CustomInput()
            c.set_editor_property("input_name", k)
            pins.append(c)
        return self.node("Custom", tuple((k, self._in(v)) for k, v in inputs.items()), code=code, inputs=pins,
                         output_type=getattr(unreal.CustomMaterialOutputType, f"CMOT_FLOAT{result}"))

    def out(self, prop, src):
        src, pin = src if isinstance(src, tuple) else (src, "")
        mel.connect_material_property(src, pin, prop)

    def done(self):
        mel.recompile_material(self.m)
        lib.save_loaded_asset(self.m)
        return self.m


def surface(slot, tex, scale, hue=.3, contrast=1.0, ground=False, road=False, metal=0.0, rough=None, normal=1.0,
            wear=.6, fade=0.0, moss=0.0, rust=0.0, chips=False, peel=False):
    """Vertex colour carries the paint. A photo adds grain, bumps and some of its own colour, and the wear picture
    adds stains, dirt near the street, chips and moss. Every copy of a model wears differently."""
    g = Graph(f"M_{slot}")
    paint = g.paint()
    wp = g.node("WorldPosition")
    flat, z = g.part(wp, "xy"), g.part(wp, "z")
    uv = g.uv(tex, scale) if tex else None
    even = g.even(tex, uv) if tex else g.rgb(1, 1, 1)
    base = g.mul(paint, g.lerp(1.0, g.lerp(g.grey(even), even, hue), contrast))
    bump = (g.tex(tex, kind="NormalDX", uv=uv), "RGB") if tex else g.rgb(0, 0, 1)
    r = g.num(rough) if rough is not None else (g.tex(tex, kind="Roughness", uv=uv), "R")
    m = g.num(metal)
    wet = g.world("Wet")
    if ground:
        near, far = g.tex("Wear", kind="Roughness", uv=g.mul(flat, .0011)), g.tex("Wear", kind="Roughness", uv=g.mul(flat, .00023))
        cloud = g.add(g.mul((far, "R"), .75), g.mul((near, "R"), .25))
        if road:  # Cracks, tyre marks and repairs at a larger scale than the grain
            base = g.mul(base, g.lerp(1.0, g.grey(g.even("Road", g.mul(flat, .00085))), 1.0))
            base = g.mul(base, g.lerp(1.0, .74, g.step((g.tex("Wear", kind="Roughness", uv=g.mul(flat, .00041)), "B"), .80, .02)))
        base = g.mul(base, g.lerp(g.rgb(.80, .82, .88), g.rgb(1.14, 1.08, 1.0), cloud))
        base = g.lerp(base, g.mul(g.grey(base, .5), g.rgb(.62, .56, .48)), g.mul(g.step((near, "B"), .72, .2), .55))
        puddle = g.step(g.add(cloud, g.mul(g.add((near, "B"), -.5), .10)), .60, .10)
        # Water darkens and smooths what it soaks, then stands level on top of it
        base = g.mul(base, g.lerp(1.0, g.lerp(.62, .42, puddle), wet))
        r = g.lerp(r, g.lerp(g.mul(r, .42), .03, puddle), wet)
        t = g.node("Time")
        ripple = g.tex("Water", kind="NormalDX", uv=g.add(g.mul(flat, .0052), g.mul(t, .23)))
        level = g.lerp(g.rgb(0, 0, 1), (ripple, "RGB"), g.mul(g.world("Rain"), .30))
        bump = g.lerp(g.mul(bump, g.rgb(normal, normal, 1)), level, g.mul(puddle, wet))
    else:
        own = g.mul(g.node("PerInstanceRandom"), g.node("Constant2Vector", r=7.31, g=3.17))
        near = g.tex("Wear", kind="Roughness", uv=g.add(g.uv("Wear", .42), own))
        far = g.tex("Wear", kind="Roughness", uv=g.add(g.uv("Wear", .11), own))
        cloud = (far, "R")
        if fade:  # Sun-bleached patches
            base = g.lerp(base, g.mul(g.grey(base, .35), 1.10), g.mul(cloud, fade * 3))
        if chips:
            photo = g.mul((g.tex(tex, uv=uv), "RGB"), 1.25)
            red = g.step(g.add(g.part(photo, "x"), g.mul(g.part(photo, "z"), -2.3)), .02, .10)
            gone = g.mul(red, g.step(cloud, .52, .10))
            base = g.lerp(base, photo, gone)
            normal = g.lerp(.45, 1.0, gone)
        if peel:  # Bare wood where the paint has come off
            base = g.lerp(base, g.mul((g.tex(tex, uv=uv), "RGB"), 2.2), g.mul(g.step((near, "B"), .86, .04), .75))
        streaks = g.mul(g.step((near, "G"), .52, .45), g.step(cloud, .30, .5))
        base = g.mul(base, g.lerp(1.0, g.rgb(.66, .62, .57), g.mul(streaks, .75 * wear)))
        low = g.sat(g.mul(g.add(170.0, g.mul(z, -1.0)), 1 / 170))  # Splashes and dust from the street
        low = g.mul(g.mul(low, low), g.add((near, "R"), .25))
        base = g.lerp(base, g.mul(g.grey(base, .45), g.rgb(.50, .45, .38)), g.mul(g.sat(low), .85 * wear))
        base = g.mul(base, g.lerp(1 - .16 * wear, 1 + .10 * wear, (near, "R")))
        if moss:
            base = g.lerp(base, g.mul(g.rgb(.10, .115, .045), g.add((near, "R"), .5)), g.mul(g.step(g.add(cloud, g.mul((near, "B"), .35)), .85, .25), moss))
        if rust:
            bare = g.mul(g.step((near, "B"), 1 - rust, .05), g.step(cloud, .25, .3))
            base = g.lerp(base, g.mul(g.rgb(.26, .095, .035), g.add((near, "R"), .5)), bare)
            r = g.lerp(r, .85, bare)
            m = g.lerp(m, 0.0, bare)
        base = g.mul(base, g.lerp(1.0, .74, wet))
        r = g.lerp(r, g.mul(r, .55), wet)
        k = normal if not isinstance(normal, (int, float)) else g.num(normal)
        bump = g.mul(bump, g.node("AppendVector", (("A", g.node("AppendVector", (("A", k), ("B", k)))), ("B", g.num(1.0)))))
    if tex:  # Finer grain where the camera is close, so that walls and roads hold up next to a cat
        close = g.sat(g.mul(g.add(420.0, g.mul(g.node("PixelDepth"), -1.0)), 1 / 300))
        fine = g.uv(tex, scale * 4.3)
        bump = g.add(bump, g.mul(g.add((g.tex(tex, kind="NormalDX", uv=fine), "RGB"), g.rgb(0, 0, -1)), g.mul(close, .45)))
        base = g.mul(base, g.lerp(1.0, g.lerp(1.0, g.grey(g.even(tex, fine)), .45), close))
    g.out(P.MP_BASE_COLOR, base)
    g.out(P.MP_ROUGHNESS, r)
    g.out(P.MP_NORMAL, bump)
    g.out(P.MP_METALLIC, m)
    return g.done()


def plain(slot, rough, metal=0.0, coat=False):
    g = Graph(f"M_{slot}")
    if coat:
        g.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT)
        g.out(P.MP_CUSTOM_DATA0, g.num(1.0))
        g.out(P.MP_CUSTOM_DATA1, g.num(.06))
    g.out(P.MP_BASE_COLOR, g.paint())
    g.out(P.MP_ROUGHNESS, g.lerp(rough, rough * .5, g.world("Wet")))
    g.out(P.MP_METALLIC, g.num(metal))
    return g.done()


def cloth():
    """Soft fabric. The sun shines through it, so awnings glow from below."""
    g = Graph("M_Cloth")
    g.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    own = g.mul(g.node("PerInstanceRandom"), g.node("Constant2Vector", r=7.31, g=3.17))
    wear = g.tex("Wear", kind="Roughness", uv=g.add(g.uv("Wear", .5), own))
    weave = g.grey(g.even("Plaster", g.uv("Plaster", 3.0)))
    c = g.mul(g.mul(g.paint(), g.lerp(1.0, weave, .35)), g.lerp(.80, 1.10, (wear, "R")))
    g.out(P.MP_BASE_COLOR, g.mul(c, g.lerp(1.0, .7, g.world("Wet"))))
    g.out(P.MP_SUBSURFACE_COLOR, g.mul(c, .40))
    g.out(P.MP_ROUGHNESS, g.num(.85))
    g.out(P.MP_SPECULAR, g.num(.25))
    g.out(P.MP_NORMAL, g.add(g.lerp(g.rgb(0, 0, 1), (g.tex("Plaster", 3.0, "NormalDX"), "RGB"), .35), breeze(g, .16, 215)))  # Awnings, bunting and washing, not cushions
    return g.done()


# What is behind a window: a room with a floor, coloured walls, a picture, something to sit on and a lamp
ROOM = """
bool side = abs(N.x) > abs(N.y);
float3 d = normalize(V);
float across = side ? P.y : P.x, da = side ? d.y : d.x;
float in_ = max(-(side ? d.x * sign(N.x) : d.y * sign(N.y)), .04);
float z0 = P.z < 380 ? 0 : 380 + floor((P.z - 380) / 310) * 310, h = P.z < 380 ? 380 : 310;
const float W = 330, D = 330;
float cell = floor(across / W), x = across - cell * W, z = P.z - z0;
float tb = D / in_, tx = (da > 0 ? W - x : x) / max(abs(da), .001), tz = (d.z > 0 ? h - z : z) / max(abs(d.z), .001);
float t = min(tb, min(tx, tz));
float3 hit = float3(x + da * t, in_ * t, z + d.z * t);
float r = frac(sin(dot(float3(cell + 3 * side, z0 * .013, Seed * 17), float3(12.9898, 78.233, 37.719))) * 43758.5453);
float q = frac(r * 7.13), s = frac(r * 31.7);
float3 wall = q < .33 ? float3(.72, .50, .32) : q < .66 ? float3(.36, .50, .50) : float3(.62, .40, .38);
float3 c = wall;
if (t == tz) c = d.z > 0 ? float3(.80, .76, .70) : float3(.26, .14, .07);
else if (t == tb)
{
	float2 pic = abs(float2(hit.x - W * (.25 + .5 * s), hit.z - 175));
	if (pic.x < 42 && pic.y < 30) c = pic.x > 36 || pic.y > 24 ? float3(.10, .06, .04) : float3(s, .45, 1 - s) * .6;
	if (hit.z < 95 && abs(hit.x - W * (.75 - .5 * s)) < 85) c = float3(.30, .12, .09) + .15 * float3(s, 0, 1 - s);
}
else if (hit.z < 120 && abs(hit.y - 200) < 70) c = float3(.16, .09, .05);
float3 L = hit - float3(W * .5, D * .5, h - 70);
return c * (.18 + 1.25 / (1 + dot(L, L) / 26000.0));
"""


def glass():
    """Windows reflect the street. Behind them is the idea of a room, dim by day and lit by night, one after another."""
    g = Graph("M_Glass")
    vc, night = g.node("VertexColor"), g.world("Night")
    seed = g.node("PerInstanceRandom")
    look = g.node("Transform", (("", g.mul(g.node("CameraVectorWS"), -1.0)),), transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                  transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_INSTANCE)
    n = g.node("Transform", (("", g.node("VertexNormalWS")),), transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
               transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_INSTANCE)
    room = g.hlsl(ROOM, 3, P=g.node("LocalPosition"), V=look, N=n, Seed=seed)
    upright = g.sat(g.add(1.0, g.mul(g.node("Abs", (("", g.part(n, "z")),)), -2.0)))  # Not on water or table tops
    turn = g.node("Frac", (("", g.add(g.mul((vc, "A"), 7.7), g.mul(seed, 5.3))),))  # They do not all come home at once
    lit = g.mul(g.step((vc, "A"), .02, .1), g.sat(g.mul(g.add(night, g.mul(turn, -.75)), 6.0)))
    day = g.mul(g.mul(room, .075), g.add(1.0, g.mul(night, -.88)))
    glow = g.mul(g.mul(room, vc), g.mul(g.mul(lit, (vc, "A")), 3.1))
    g.out(P.MP_BASE_COLOR, g.lerp(g.mul(vc, .35), g.rgb(.012, .018, .022), upright))
    g.out(P.MP_ROUGHNESS, g.num(.05))
    g.out(P.MP_SPECULAR, g.num(.8))
    g.out(P.MP_EMISSIVE_COLOR, g.mul(g.add(day, glow), upright))
    return g.done()


def glowing(slot, day, dark):
    g = Graph(f"M_{slot}")
    vc = g.node("VertexColor")
    boost = g.node("ScalarParameter", parameter_name="Boost", default_value=1.0)
    power = g.mul(g.mul(g.lerp(day, dark, g.world("Night")), (vc, "A")), boost)
    c = g.paint()
    g.out(P.MP_BASE_COLOR, g.mul(c, .5))
    g.out(P.MP_ROUGHNESS, g.num(.4))
    g.out(P.MP_EMISSIVE_COLOR, g.mul(c, power))
    return g.done()


def breeze(g, much, above=0):
    """The one wind of the town, seen as light that runs over leaves, awnings and washing. It bends only the shading, so no shadow has to be drawn again."""
    return g.hlsl("""
float w = dot(P.xy, float2(.0062, .0041)) + P.z * .004, gust = .55 + .45 * sin(T * .37 + P.x * .0006);
float2 n = float2(sin(w * 3.1 - T * 2.3), cos(w * 2.3 - T * 1.7 + P.z * .02));
return float3(n * Much * gust * (1 + Rain) * step(Above, P.z), 0);
""", 3, P=g.node("WorldPosition"), T=g.node("Time"), Rain=g.world("Rain"), Much=g.num(much), Above=g.num(float(above)))


def leaf():
    g = Graph("M_Leaf")
    g.m.set_editor_property("two_sided", True)
    g.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    wp = g.node("WorldPosition")
    grain = g.grey(g.even("Grass", g.uv("Grass", 1.6)))
    near = g.tex("Wear", kind="Roughness", uv=g.mul(g.add(g.part(wp, "xy"), g.part(wp, "z")), .0031))
    c = g.mul(g.mul(g.paint(), g.lerp(1.0, grain, .55)), g.lerp(g.rgb(.70, .84, .74), g.rgb(1.32, 1.14, .86), (near, "R")))
    g.out(P.MP_BASE_COLOR, c)
    g.out(P.MP_SUBSURFACE_COLOR, g.mul(c, g.rgb(1.15, 1.05, .45)))
    g.out(P.MP_ROUGHNESS, g.lerp(.62, .35, g.world("Wet")))
    g.out(P.MP_SPECULAR, g.num(.35))
    g.out(P.MP_NORMAL, g.add((g.tex("Grass", 1.6, "NormalDX"), "RGB"), breeze(g, .30)))
    phase = g.add(g.mul(g.node("Time"), .28), g.mul(g.add(g.part(wp, "x"), g.part(wp, "y")), .0011))
    sway = g.mul(g.node("Sine", (("", phase),)), 4.5)
    g.out(P.MP_WORLD_POSITION_OFFSET, g.mul(sway, g.rgb(1, .6, .15)))
    return g.done()


def hedge():
    """A clipped hedge or the thick of a tree: leaves drawn on a solid shape."""
    g = Graph("M_Hedge")
    g.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    uv = g.uv("Hedge", 1.9)
    near = g.tex("Wear", kind="Roughness", uv=g.mul(g.part(g.node("WorldPosition"), "xy"), .0021))
    c = g.mul(g.mul(g.paint(), g.even("Hedge", uv)), g.lerp(g.rgb(.74, .84, .78), g.rgb(1.24, 1.12, .90), (near, "R")))
    g.out(P.MP_BASE_COLOR, c)
    g.out(P.MP_SUBSURFACE_COLOR, g.mul(c, g.rgb(.45, .42, .16)))
    g.out(P.MP_ROUGHNESS, (g.tex("Hedge", kind="Roughness", uv=uv), "R"))
    g.out(P.MP_SPECULAR, g.num(.3))
    g.out(P.MP_NORMAL, (g.tex("Hedge", kind="NormalDX", uv=uv), "RGB"))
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
    """Real water: it lets the sand show through in the shallows, takes on colour with depth and breaks into foam at the edge."""
    g = Graph("M_Sea")
    g.m.set_editor_property("used_with_nanite", False)
    wp = g.node("WorldPosition")
    flat, t = g.part(wp, "xy"), g.node("Time")

    def drift(scale, vx, vy):
        return g.node("Panner", (("Coordinate", g.mul(flat, scale)),), speed_x=vx, speed_y=vy)
    waves = [(g.tex("Water", kind="NormalDX", uv=drift(*w)), "RGB") for w in ((.00011, .0035, -.0045), (.00047, -.009, -.012), (.0023, .021, -.030))]
    # Far away the ripples would only flicker, so they calm down with distance
    far = g.sat(g.mul(g.node("PixelDepth"), 1 / 26000))
    n = g.add(g.add(g.mul(waves[0], g.rgb(1.0, 1.0, .4)), g.mul(waves[1], g.rgb(.8, .8, .3))), g.mul(waves[2], g.rgb(.6, .6, .3)))
    g.out(P.MP_NORMAL, g.mul(n, g.lerp(g.rgb(.42, .42, 1), g.rgb(.16, .16, 1), far)))
    # Depth of the water under this point, along the line of sight
    bed = g.node("SceneDepthWithoutWater", fallback_depth=100000.0)
    depth = g.sat(g.mul(g.add(bed, g.mul(g.node("PixelDepth"), -1.0)), 1 / 260))
    y = g.part(wp, "y")
    shelf = g.step(y, 13400, 2200)  # The sand ends out there, so the water has to hide it
    lace = g.tex("Foam", kind="Roughness", uv=drift(.0016, .004, -.013))
    fine = g.tex("Foam", kind="Roughness", uv=drift(.0052, -.006, -.020))
    # Lines of foam roll in, and every stretch of the beach has its own timing
    roll = g.add(g.add(g.mul(t, .085), g.mul(depth, 1.15)), g.mul((g.tex("Foam", kind="Roughness", uv=g.mul(flat, .00022)), "B"), .8))
    line = g.node("Frac", (("", roll),))
    line = g.mul(g.mul(line, line), g.sat(g.add(1.0, g.mul(depth, -1.25))))
    edge = g.sat(g.add(1.0, g.mul(depth, -7.0)))
    pattern = g.sat(g.add(g.mul((lace, "R"), .75), g.mul((fine, "G"), .55)))
    foam = g.sat(g.add(g.mul(edge, g.add(pattern, .35)), g.mul(line, g.mul(pattern, 1.3))))
    crest = g.mul(g.step((g.tex("Foam", kind="Roughness", uv=drift(.00034, -.004, -.006)), "B"), .86, .14), g.mul(pattern, .42))
    foam = g.sat(g.add(foam, g.mul(crest, g.sat(g.add(1.0, g.mul(far, -1.0))))))
    g.out(P.MP_BASE_COLOR, g.mul(foam, .82))
    g.out(P.MP_ROUGHNESS, g.lerp(g.lerp(.045, .16, far), .7, foam))
    g.out(P.MP_SPECULAR, g.num(.255))
    g.out(P.MP_OPACITY, foam)
    out = g.node("SingleLayerWaterMaterialOutput")
    thick = g.lerp(1.0, 9.0, shelf)
    for pin, src in (("ScatteringCoefficients", g.mul(g.mul(g.rgb(.00055, .0030, .0031), thick), g.lerp(1.0, .55, shelf))),
                     ("AbsorptionCoefficients", g.mul(g.rgb(.0085, .0019, .0014), thick)), ("PhaseG", g.num(.2)), ("ColorScaleBehindWater", g.num(1.0))):
        if not mel.connect_material_expressions(src, "", out, pin):
            raise RuntimeError(f"M_Sea: cannot connect {pin}")
    g.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)  # Last, because it cannot be compiled without the node above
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


def stars():
    """A dome of stars that twinkle and thin out towards the horizon."""
    g = Graph("M_Stars")
    g.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    g.m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    g.m.set_editor_property("two_sided", True)
    g.m.set_editor_property("used_with_nanite", False)
    g.m.set_editor_property("use_translucency_vertex_fog", False)
    c = g.hlsl("""
float3 d = normalize(V) * 70, id = floor(d);
float3 h = frac(sin(float3(dot(id, float3(127.1, 311.7, 74.7)), dot(id, float3(269.5, 183.3, 246.1)), dot(id, float3(113.5, 271.9, 124.6)))) * 43758.5453);
float far = length(d - id - .25 - .5 * h), size = lerp(.035, .10, pow(h.x, 14));
float star = step(.80, h.y) * smoothstep(size, 0, far) * lerp(.35, 1, h.z) * (.75 + .25 * sin(T * (1.5 + 3 * h.z) + h.x * 40));
return star * smoothstep(.04, .40, normalize(V).z) * lerp(float3(.75, .85, 1), float3(1, .90, .72), h.z);
""", 3, V=g.mul(g.node("CameraVectorWS"), -1.0), T=g.node("Time"))
    g.out(P.MP_EMISSIVE_COLOR, g.mul(c, g.mul(g.step(g.world("Night"), .4, .6), .55)))
    return g.done()


def splash():
    """The ring where a raindrop lands. Its age, 0 to 1, comes with each copy."""
    g = Graph("M_Splash")
    g.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    g.m.set_editor_property("used_with_nanite", False)
    age = g.node("PerInstanceCustomData", data_index=0)
    ring = g.hlsl("float r = length(UV - .5) * 2; return smoothstep(.55, .85, r) * smoothstep(1, .9, r) * (1 - Age);", 1, UV=g.node("TextureCoordinate"), Age=age)
    g.out(P.MP_BASE_COLOR, g.rgb(.75, .80, .86))
    g.out(P.MP_ROUGHNESS, g.num(.2))
    g.out(P.MP_OPACITY, g.mul(ring, .55))
    return g.done()


def checker():
    """The band of squares along a taxi, laid on the bodywork as a decal. V runs along the car."""
    g = Graph("M_Checker")
    g.m.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    g.m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    odd = g.hlsl("float2 c = floor(UV * float2(2, 44)); return fmod(c.x + c.y, 2);", 1, UV=g.node("TextureCoordinate"))
    g.out(P.MP_BASE_COLOR, g.lerp(g.rgb(.012, .012, .014), g.rgb(.86, .84, .78), odd))
    g.out(P.MP_ROUGHNESS, g.num(.35))
    g.out(P.MP_OPACITY, g.num(1.0))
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
    if not fresh(script, f"{DST}/Materials/M_Checker"):
        checker()
    if fresh(script, f"{DST}/Materials/M_Puff"):
        return {k: lib.load_asset(f"{DST}/Materials/M_{k}") for k in SLOTS}
    m = dict(
        Plaster=surface("Plaster", "Plaster", .55, contrast=.75, normal=.6, wear=.8, fade=.12), Trim=surface("Trim", "Plaster", .8, contrast=.5, rough=.62, normal=.45, wear=.45),
        PlasterWorn=surface("PlasterWorn", "PlasterWorn", .72, contrast=.8, wear=1.0, fade=.12, chips=True),
        Brick=surface("Brick", "RedBrick", .80, hue=.75, contrast=.9, wear=.8), Concrete=surface("Concrete", "Concrete", .7, contrast=.9, wear=.9),
        Stone=surface("Stone", "Stone", .85, hue=.5, contrast=.85, wear=.7), Marble=surface("Marble", "Marble", .5, hue=.5, contrast=.8, rough=.16, normal=.3, wear=.1),
        Tile=surface("Tile", "Tile", 1.0, hue=.4, contrast=1.0, rough=.14, wear=.25),
        Asphalt=surface("Asphalt", "Asphalt", .8, contrast=.9, ground=True, road=True), Paving=surface("Paving", "Paving", .7, hue=.55, contrast=.9, ground=True),
        Cobble=surface("Cobble", "Cobble", .75, hue=.6, contrast=1.0, ground=True, normal=1.15), Roof=surface("Roof", "Asphalt", .5, contrast=.8, ground=True, road=True),
        Sand=surface("Sand", "Sand", .5, hue=.4, contrast=.9, wear=.3), Soil=surface("Soil", "Soil", .7, hue=.6, contrast=1.0, wear=.3), Grass=surface("Grass", "Grass", .8, hue=.45, contrast=.9, wear=.4),
        RoofTile=surface("RoofTile", "RoofTile", .60, hue=.7, contrast=1.0, wear=.9, moss=.6), Slate=surface("Slate", "Slate", .60, hue=.7, contrast=1.0, wear=.7, moss=.4),
        Wood=surface("Wood", "Wood", .8, hue=.35, contrast=.95, wear=.6, peel=True), Bark=surface("Bark", "Bark", .8, hue=.5, contrast=1.1, wear=.4),
        Corrugated=surface("Corrugated", "Metal", .7, contrast=.8, rough=.42, metal=.35, wear=.8, rust=.22), Metal=surface("Metal", None, 1, rough=.38, metal=.8, wear=.35, rust=.05),
        Paint=plain("Paint", .30, coat=True), Rubber=plain("Rubber", .85), Hedge=hedge(), Cloth=cloth(), Leaf=leaf(), Glass=glass(), Pane=pane(),
        Neon=glowing("Neon", .9, 5.0), Lamp=glowing("Lamp", .6, 14.0))
    sea()
    beacon()
    stars()
    splash()
    puff()  # Last: its date says whether all of these are up to date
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
        new = []
        for x, k in zip(s.static_materials, names):
            x.set_editor_property("material_interface", lib.load_asset(f"{DST}/Materials/M_Marker") if n == "SM_Marker" else mats[k])
            new.append(x)
        s.set_editor_property("static_materials", new)  # All at once: each change builds the model again
        ns = s.get_editor_property("nanite_settings")
        ns.enabled = "Pane" not in names and n not in ("SM_Marker", "SM_Bulb")
        if "Leaf" in names:  # Without this, trees and grass turn bald in the distance
            ns.shape_preservation = unreal.NaniteShapePreservation.PRESERVE_AREA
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
        for x, y, z, sx, sy, sz, yaw, *tilt in boxes:
            roll, pitch = tilt or (0, 0)  # The slopes of a roof
            e = unreal.KBoxElem()
            for k, v in dict(center=unreal.Vector(x, y, z), rotation=unreal.Rotator(roll, -pitch, yaw), x=sx, y=sy, z=sz).items():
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


if __name__ != "import_city":  # import_rooms.py borrows Graph and the helpers
    textures()
    MPC = collection()
    meshes(materials())
    collision()
    unreal.log("NL3 city done")
