"""Builds the sky from photos, cloud shadows, the mirror on the sea, and petals and fireflies. Runs inside the Unreal Editor,
after import_city.py and import_rooms.py. fetch_textures.py downloads the photos.
"""
import glob
import os
import sys

import unreal

sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "tools"))
import import_city as city  # noqa: E402

P, lib, mel, DST = city.P, city.lib, city.mel, city.DST
city.MPC = city.collection()
B, S = unreal.BlendMode, unreal.MaterialShadingModel

# Value noise in four sizes, for anything that should look like it happened by itself
NOISE = """
struct FNoise
{
	float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
	float At(float2 p)
	{
		float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
		return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + 1), f.x), f.y);
	}
	float Sum(float2 p) { return .5 * At(p) + .27 * At(p * 2.03 + 17) + .15 * At(p * 4.1 + 5) + .08 * At(p * 8.3 + 31); }
};
FNoise N;
"""


class Look(city.Graph):
    def __init__(self, name, **props):
        super().__init__(name)
        self.m.set_editor_property("used_with_nanite", False)
        for k, v in props.items():
            self.m.set_editor_property(k, v)

    def knob(self, name, v=0.0):
        return self.node("ScalarParameter", parameter_name=name, default_value=v)

    def tint(self, name, r=1, g=1, b=1):
        return self.node("VectorParameter", parameter_name=name, default_value=unreal.LinearColor(r, g, b, 1))


def photos():
    for f in glob.glob(os.path.join(city.ROOT, "Intermediate", "Skies", "T_Sky*.hdr")):
        n = os.path.splitext(os.path.basename(f))[0]
        path = f"{DST}/Textures/{n}"
        if city.fresh(f, path):
            continue
        city.run(f, f"{DST}/Textures")
        t = lib.load_asset(path)
        t.set_editor_property("max_texture_size", 2048 if n.endswith("Day") else 1024)
        lib.save_loaded_asset(t)
        unreal.log(f"NL3 sky photo {n} {type(t).__name__}")


def sky():
    """The air is simulated, so its colour follows the clock. The clouds are cut out of the photos and lit like the town."""
    g = Look("M_Sky", shading_model=S.MSM_UNLIT, two_sided=True, is_sky=True)
    view = g.mul(g.node("CameraVectorWS"), -1.0)
    turned = g.hlsl("float s, c; sincos(Turn, s, c); float3 d = normalize(V); d.z = max(d.z, .004); return float3(d.x * c - d.y * s, d.x * s + d.y * c, d.z);", 3, V=view, Turn=g.knob("Turn"))

    def photo(n):
        return (g.node("TextureSample", (("UVs", turned),), texture=lib.load_asset(f"{DST}/Textures/T_Sky{n}"), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR), "RGB")
    c = g.hlsl("""
float3 d = normalize(V);
float up = smoothstep(.0, .13, d.z);
float cut = smoothstep(.46, .80, Day.r / max(Day.b, .001)) * up;
float3 c = lerp(Air + Disk * (1 - cut), min(Day / .85, 2.2) * CloudLight, cut * (1 - .75 * Dusk));
// Evening: gold round the sun, rose on the other side, violet overhead. The photo gives the shapes. Its sun stands at 34 degrees
float facing = .5 + .5 * dot(normalize(Seen.xy), float2(.829, .559)), lum = min(dot(DuskPhoto, float3(.3, .6, .1)) / .95, 2.6);
float3 low = lerp(float3(1.02, .50, .46), float3(1.75, .74, .24), facing * facing), high = lerp(float3(.34, .40, .82), float3(.70, .50, .78), facing);
float3 evening = lerp(low, high, smoothstep(.02, .60, d.z)) * (.42 + .62 * lum) + low * .5 * pow(facing, 10) * exp(-6 * max(d.z, 0));
c = lerp(c, evening * DuskLight, Dusk * .80 * smoothstep(-.02, .06, d.z));
float3 s = d * 70, id = floor(s);
float3 h = frac(sin(float3(dot(id, float3(127.1, 311.7, 74.7)), dot(id, float3(269.5, 183.3, 246.1)), dot(id, float3(113.5, 271.9, 124.6)))) * 43758.5453);
float size = lerp(.035, .10, pow(h.x, 14)), star = step(.80, h.y) * smoothstep(size, 0, length(s - id - .25 - .5 * h)) * lerp(.35, 1, h.z) * (.75 + .25 * sin(T * (1.5 + 3 * h.z) + h.x * 40));
c += star * smoothstep(.04, .40, d.z) * lerp(float3(.75, .85, 1), float3(1, .90, .72), h.z) * saturate((Night - .4) / .6) * .55 * (1 - cut);
return max(lerp(c, Storm / 1.5 * StormLight, Gloom), 0);
""", 3, V=view, Seen=turned, Air=g.node("SkyAtmosphereViewLuminance"), Disk=g.node("SkyAtmosphereLightDiskLuminance"), Day=photo("Day"), DuskPhoto=photo("Dusk"), Storm=photo("Storm"),
               CloudLight=g.tint("CloudLight"), DuskLight=g.tint("DuskLight"), StormLight=g.tint("StormLight"), Dusk=g.knob("Dusk"), Gloom=g.world("Rain"), Night=g.world("Night"), T=g.node("Time"))
    g.out(P.MP_EMISSIVE_COLOR, c)
    return g.done()


def shade():
    """Shadows of clouds that drift over the town."""
    g = Look("M_CloudShade", material_domain=unreal.MaterialDomain.MD_LIGHT_FUNCTION)
    c = g.hlsl(NOISE + "float n = N.Sum(P.xy / 7800 + T * float2(.011, .006)); return lerp(1, .42, smoothstep(.50, .66, n) * Cover);", 1, P=g.node("WorldPosition"), T=g.node("Time"), Cover=g.knob("Cover", 1.0))
    g.out(P.MP_EMISSIVE_COLOR, c)
    return g.done()


def mirror():
    """A thin sheet over the sea that shows the planar reflection. Only see-through surfaces can, while Lumen lights the rest."""
    g = Look("M_Mirror", blend_mode=B.BLEND_TRANSLUCENT, translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    wp = g.node("WorldPosition")
    flat = g.part(wp, "xy")
    waves = [(g.tex("Water", kind="NormalDX", uv=g.node("Panner", (("Coordinate", g.mul(flat, s)),), speed_x=x, speed_y=y)), "RGB") for s, x, y in ((.00047, -.009, -.012), (.0023, .021, -.030))]
    g.out(P.MP_NORMAL, g.mul(g.add(waves[0], waves[1]), g.rgb(.10, .10, .5)))
    g.out(P.MP_BASE_COLOR, g.rgb(.95, .95, .95))
    g.out(P.MP_METALLIC, g.num(1.0))
    g.out(P.MP_ROUGHNESS, g.num(.05))
    a = g.hlsl("float2 e = min(UV, 1 - UV); return (.03 + .97 * pow(1 - saturate(V.z), 5)) * .8 * smoothstep(0, .06, e.x) * smoothstep(0, .12, e.y);", 1, UV=g.node("TextureCoordinate"), V=g.node("CameraVectorWS"))
    g.out(P.MP_OPACITY, a)
    return g.done()


def motes():
    """Petals by day and fireflies by night. The shader moves them, so a few hundred cost next to nothing."""
    g = Look("M_Motes", blend_mode=B.BLEND_TRANSLUCENT, shading_model=S.MSM_UNLIT, two_sided=True, max_world_position_offset_displacement=2600.0)  # Or they are skipped as being too close to the camera
    own = g.node("AppendVector", (("A", g.node("AppendVector", (("A", g.node("PerInstanceCustomData", data_index=0)), ("B", g.node("PerInstanceCustomData", data_index=1))))), ("B", g.node("PerInstanceCustomData", data_index=2))))
    night, t, centre = g.world("Night"), g.node("Time"), g.node("VectorParameter", parameter_name="Centre")
    move = g.hlsl("""
float3 box = float3(2000, 2000, lerp(800, 380, Night));
float3 drift = lerp(float3(46, 26, -34), float3(5, -4, 0), Night) * (.6 + .8 * Own.z);
float3 p = Own * 7919.0 + drift * T;
p += lerp(38, 70, Night) * float3(sin(T * (.7 + Own.x) + Own.y * 40), sin(T * (.5 + Own.z) + Own.x * 40), .5 * sin(T * (.9 + Own.y) + Own.z * 40));
float3 mid = C - float3(0, 0, Night * 60);
return (frac((p - mid) / box) - .5) * box + mid - C;
""", 3, Own=own, T=t, C=centre, Night=night)
    g.out(P.MP_WORLD_POSITION_OFFSET, move)
    uv = g.node("TextureCoordinate")
    colour = g.hlsl("""
float3 petal = Own.x < .5 ? float3(.95, .50, .56) : Own.x < .8 ? float3(.95, .86, .72) : float3(.50, .62, .22);
float blink = pow(saturate(.5 + .5 * sin(T * (1.1 + Own.y) + Own.z * 50)), 3);
return lerp(petal * Light, float3(1.0, .82, .22) * 4.5 * blink, Night);
""", 3, Own=own, T=t, Night=night, Light=g.tint("Light"))
    g.out(P.MP_EMISSIVE_COLOR, colour)
    seen = g.hlsl("""
float2 c = UV * 2 - 1;
float petal = step(length(c * float2(1, 1.7) + float2(0, .5 * c.x * c.x)), .92) * step(Own.y, .75);
float fly = pow(saturate(1 - length(c)), 2.2) * step(Own.y, .65);
return lerp(petal * .92, fly, step(.5, Night)) * smoothstep(220, 520, Depth) * (1 - Rain) * saturate(abs(Night - .5) * 6 - .5);
""", 1, UV=uv, Own=own, Night=night, Depth=g.node("PixelDepth"), Rain=g.world("Rain"))
    g.out(P.MP_OPACITY, seen)
    return g.done()


def marble():
    """Light sinks a little way into polished stone before it comes back out."""
    path = f"{DST}/Materials/SP_Stone"
    p = lib.load_asset(path) if lib.does_asset_exist(path) else city.tools.create_asset("SP_Stone", f"{DST}/Materials", unreal.SubsurfaceProfile, unreal.SubsurfaceProfileFactory())
    s = p.get_editor_property("settings")
    for k, v in dict(surface_albedo=(.86, .80, .74), mean_free_path_color=(1.0, .78, .60)).items():
        s.set_editor_property(k, unreal.LinearColor(*v, 1))
    s.set_editor_property("mean_free_path_distance", 1.6)
    p.set_editor_property("settings", s)
    lib.save_loaded_asset(p)
    for n in ("M_R_Marble", "M_Marble"):
        m = lib.load_asset(f"{DST}/Materials/{n}")
        if not m or m.get_editor_property("shading_model") == S.MSM_SUBSURFACE_PROFILE:
            continue
        amount = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -300, 900)
        amount.set_editor_property("r", .8)
        m.set_editor_property("shading_model", S.MSM_SUBSURFACE_PROFILE)
        m.set_editor_property("subsurface_profile", p)
        mel.connect_material_property(amount, "", P.MP_OPACITY)
        mel.recompile_material(m)
        lib.save_loaded_asset(m)


def soft_fur():
    """A trial: the sun shines through ears and the tips of the fur. Only used with -SoftFur, until the owner has chosen."""
    fur = "/Game/Animals/Materials"
    for n in ("M_Shell", "M_FurSkin"):
        new = f"{fur}/{n}Soft"
        if lib.does_asset_exist(new):
            continue
        m = lib.duplicate_asset(f"{fur}/{n}", new)
        glow = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -300, 900)
        warm = mel.create_material_expression(m, unreal.MaterialExpressionConstant3Vector, -500, 960)
        warm.set_editor_property("constant", unreal.LinearColor(.62, .40, .30, 1))
        src = mel.get_material_property_input_node(m, P.MP_BASE_COLOR)
        mel.connect_material_expressions(src, "", glow, "A")
        mel.connect_material_expressions(warm, "", glow, "B")
        m.set_editor_property("shading_model", S.MSM_TWO_SIDED_FOLIAGE)
        mel.connect_material_property(glow, "", P.MP_SUBSURFACE_COLOR)
        mel.recompile_material(m)
        lib.save_loaded_asset(m)


for step in (photos, sky, shade, mirror, motes, marble, soft_fur):
    step()
    unreal.log(f"NL3 sky: {step.__name__} done")
unreal.log("NL3 sky all done")
