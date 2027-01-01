"""Imports the rooms' textures and models and builds their materials. Runs inside the Unreal Editor, after import_city.py.

make_room_art.py and make_room_models.py write the files. The slot of a face in room_kit.py is the name of its material here: M_R_<slot>.
The camera's exposure opens at night, so everything that glows is turned down then, like the lamps in Rooms.cpp.
"""
import glob
import os
import sys

import unreal

sys.path.insert(0, os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "tools"))
import import_city as city  # noqa: E402

P, lib, DST, ART = city.P, city.lib, city.DST, os.path.join(city.ART, "Rooms")
FORCE = "-force" in unreal.SystemLibrary.get_command_line().lower()
PHOTOS = dict(RMarble="Marble014", RDark="Marble006", RBoards="WoodFloor043", RSteel="Metal038", RLeather="Leather037", RWeave="Fabric066", RKnit="Carpet016")
city.MEAN.update(RMarble=(215, 193, 175), RDark=(48, 48, 48), RBoards=(104, 69, 37), RSteel=(97, 97, 97), RLeather=(99, 56, 43), RWeave=(135, 127, 121), RKnit=(184, 177, 152))
CLEAR = ("Glass", "Shaft", "Fire")


def bring(src, name, kind=None):
    path = f"{DST}/Textures/{name}"
    if not FORCE and lib.does_asset_exist(path) and os.path.getmtime(os.path.join(city.ROOT, "Content", path[6:] + ".uasset")) > os.path.getmtime(src):
        return
    t = unreal.AssetImportTask()
    t.filename, t.destination_path, t.destination_name = src, f"{DST}/Textures", name
    t.automated = t.replace_existing = t.save = True
    city.tools.import_asset_tasks([t])
    a = lib.load_asset(path)
    if kind in ("NormalDX", "Roughness"):
        a.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP if kind == "NormalDX" else unreal.TextureCompressionSettings.TC_MASKS)
        a.set_editor_property("srgb", False)
    lib.save_loaded_asset(a)
    unreal.log(f"NL3 rooms texture {name}")


def textures():
    for n, theirs in PHOTOS.items():
        for kind in ("Color", "NormalDX", "Roughness"):
            bring(glob.glob(os.path.join(ART, "tex", theirs, f"*_{kind}.jpg"))[0], f"T_{n}_{kind}", kind)
    for f in glob.glob(os.path.join(ART, "T_R_*.png")):
        bring(f, os.path.splitext(os.path.basename(f))[0])


class Look(city.Graph):
    def __init__(self, slot, **props):
        super().__init__(f"M_R_{slot}")
        for k, v in dict(two_sided=False, blend_mode=unreal.BlendMode.BLEND_OPAQUE, shading_model=unreal.MaterialShadingModel.MSM_DEFAULT_LIT, used_with_nanite=slot not in CLEAR).items():
            self.m.set_editor_property(k, props.pop(k, v))
        for k, v in props.items():
            self.m.set_editor_property(k, v)

    def picture(self, name, uv=None):
        return self.node("TextureSample", (("UVs", uv),) if uv else (), texture=lib.load_asset(f"{DST}/Textures/T_R_{name}"), sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)

    def night(self, day, dark):
        return self.lerp(day, dark, self.world("Night"))

    def soft(self, amount):
        """The pale edge that light makes in the hairs of a fabric."""
        return self.add(1.0, self.mul(self.node("Fresnel", exponent=2.2, base_reflect_fraction=0.0), amount))

    def bump(self, n, k):
        return self.mul(n, self.rgb(k, k, 1))


def stuff(slot, tex=None, scale=1.0, hue=0.0, contrast=1.0, rough=.5, gloss=0.0, metal=0.0, normal=1.0, fuzz=0.0, worn=.12, spec=.5, plank=None):
    """Vertex colour times a photo's grain. gloss is how much the wear picture changes the shine."""
    g = Look(slot)
    uv = g.node("TextureCoordinate", u_tiling=scale, v_tiling=scale)
    if plank is not None:  # One board out of a photo of a floor, folded so that its edges never show
        uv = g.hlsl(f"float t = abs(frac(UV.x * 3) * 2 - 1); return float2(UV.y, ({plank} + .16 + .68 * t) / 8);", 2, UV=uv)
    # From the corner of the model, not of the world, so that nothing swims when it moves
    wear = g.tex("Wear", kind="Roughness", uv=g.add(g.mul(g.node("TextureCoordinate"), .55), g.mul(g.node("PerInstanceRandom"), g.node("Constant2Vector", r=7.31, g=3.17))))
    c = g.paint()
    if tex:
        even = g.even(tex, uv)
        c = g.mul(c, g.lerp(1.0, g.lerp(g.grey(even), even, hue), contrast))
        g.out(P.MP_NORMAL, g.bump((g.tex(tex, kind="NormalDX", uv=uv), "RGB"), normal))
    c = g.mul(c, g.lerp(1 - worn, 1 + worn * .6, (wear, "R")))
    if fuzz:
        c = g.mul(c, g.soft(fuzz))
    g.out(P.MP_BASE_COLOR, g.sat(c))
    g.out(P.MP_ROUGHNESS, g.sat(g.add(rough, g.mul(g.add((wear, "B"), -.5), gloss))))
    g.out(P.MP_METALLIC, g.num(metal))
    g.out(P.MP_SPECULAR, g.num(spec))
    return g.done()


def printed(slot, picture, rough=.8, normal=None, k=.5, fuzz=0.0, rim=0.0):
    g = Look(slot)
    c = g.mul(g.paint(), (g.picture(picture), "RGB"))
    if normal:
        g.out(P.MP_NORMAL, g.bump((g.tex(normal, 7.0, "NormalDX"), "RGB"), k))
    if fuzz:
        c = g.mul(c, g.soft(fuzz))
    g.out(P.MP_BASE_COLOR, g.sat(c))
    g.out(P.MP_ROUGHNESS, g.num(rough))
    return g.done()


def lit(slot, day, dark, picture=None, rough=.3, tint=None):
    """Lamps, neon and screens. Vertex alpha says how bright."""
    g = Look(slot)
    c = g.mul(g.paint(), (g.picture(picture), "RGB")) if picture else g.paint()
    if tint:
        c = g.mul(c, g.lerp(1.0, g.rgb(*tint), g.world("Night")))
    g.out(P.MP_BASE_COLOR, g.mul(c, .35))
    g.out(P.MP_ROUGHNESS, g.num(rough))
    g.out(P.MP_EMISSIVE_COLOR, g.mul(c, g.mul(g.night(day, dark), (g.node("VertexColor"), "A"))))
    return g.done()


def leaf():
    g = Look("Leaf", two_sided=True, shading_model=unreal.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE)
    c = g.mul(g.paint(), g.lerp(.75, 1.25, (g.tex("Wear", kind="Roughness", uv=g.uv("Wear", 1.3)), "R")))
    g.out(P.MP_BASE_COLOR, c)
    g.out(P.MP_SUBSURFACE_COLOR, g.mul(c, g.rgb(1.1, 1.1, .4)))
    g.out(P.MP_ROUGHNESS, g.num(.38))
    return g.done()


def glass():
    g = Look("Glass", blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, two_sided=True, translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE)
    g.out(P.MP_BASE_COLOR, g.mul(g.node("VertexColor"), .6))
    g.out(P.MP_ROUGHNESS, g.num(.04))
    g.out(P.MP_SPECULAR, g.num(1.0))
    g.out(P.MP_OPACITY, g.lerp(.07, .45, g.node("Fresnel", exponent=4.0, base_reflect_fraction=.02)))
    return g.done()


def shaft():
    """Daylight made visible by dust. It fades towards its edges and when one stands in it."""
    g = Look("Shaft", blend_mode=unreal.BlendMode.BLEND_ADDITIVE, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
    c = g.hlsl("""
float edge = smoothstep(0, .35, UV.y) * smoothstep(1, .65, UV.y) * pow(1 - UV.x, 1.3) * smoothstep(0, .05, UV.x);
float dust = 0;
for (int i = 0; i < 3; i++)
{
	float2 p = UV * float2(34, 17) * (1 + i * .7) + float2(T * .05 + i * 3.1, T * .11 * (i % 2 ? 1 : -1)), id = floor(p);
	float2 h = frac(sin(float2(dot(id, float2(127.1, 311.7)), dot(id, float2(269.5, 183.3)))) * 43758.5453);
	dust += smoothstep(.10, 0, length(p - id - .2 - .6 * h)) * step(.80, h.x) * (.5 + .5 * sin(T * .9 + h.y * 40));
}
return edge * (.055 + .55 * dust);
""", 1, UV=g.node("TextureCoordinate"), T=g.node("Time"))
    c = g.mul(g.mul(g.node("VertexColor"), c), g.night(3.2, 0.0))
    g.out(P.MP_EMISSIVE_COLOR, g.mul(c, g.sat(g.mul(g.add(g.node("PixelDepth"), -60.0), 1 / 220))))
    return g.done()


def fire():
    g = Look("Fire", blend_mode=unreal.BlendMode.BLEND_ADDITIVE, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
    c = g.hlsl("""
#define H(p) frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453)
#define N(q) lerp(lerp(H(floor(q)), H(floor(q) + float2(1, 0)), smoothstep(0, 1, frac(q.x))), lerp(H(floor(q) + float2(0, 1)), H(floor(q) + 1), smoothstep(0, 1, frac(q.x))), smoothstep(0, 1, frac(q.y)))
float2 p = float2(UV.x, UV.y), a = float2(p.x * 4 + S.r * 17, p.y * 3 + T * 1.7), b = float2(p.x * 9 + S.r * 5, p.y * 6 + T * 3.1);
float n = N(a) * .65 + N(b) * .35, up = 1 - p.y;
float x = abs(p.x - .5 + (n - .5) * .35 * up) * 2, body = 1 - x / max(.05, .85 * sqrt(max(0, 1 - up)) + .02);
float f = smoothstep(.02, .55, body - up * .55 + (n - .5) * 1.1 * (up + .15));
return f * lerp(float3(1, .16, .02), float3(1, .72, .28), saturate(f * 1.2 - up * .8));
""", 3, UV=g.node("TextureCoordinate"), T=g.node("Time"), S=g.node("VertexColor"))
    g.out(P.MP_EMISSIVE_COLOR, g.mul(c, g.night(9.0, 3.0)))
    return g.done()


def materials():
    script = os.path.join(city.ROOT, "tools", "import_rooms.py")
    if city.fresh(script, f"{DST}/Materials/M_R_Fire"):
        return
    stuff("Marble", "RMarble", hue=.8, contrast=.95, rough=.13, gloss=.10, normal=.25, worn=.05)
    stuff("MarbleDark", "RDark", hue=.2, contrast=.34, rough=.10, gloss=.10, normal=.2, worn=.05)
    stuff("Brass", None, rough=.24, gloss=.26, metal=1.0, worn=.22)
    stuff("Chrome", None, rough=.10, gloss=.12, metal=1.0, worn=.06)
    stuff("Steel", "RSteel", contrast=.6, rough=.34, gloss=.24, metal=.95, normal=.8, worn=.18)
    stuff("Enamel", None, rough=.20, gloss=.14, worn=.08, spec=.6)
    stuff("Satin", "Plaster", scale=2.0, contrast=.18, rough=.55, gloss=.16, normal=.14, worn=.08)
    stuff("Walnut", "RBoards", hue=.35, contrast=.85, rough=.36, gloss=.22, normal=.5, worn=.18, plank=4)
    stuff("Boards", "RBoards", hue=.5, contrast=.62, rough=.42, gloss=.28, normal=.5, worn=.16, plank=2)
    stuff("Leather", "RLeather", scale=1.0, contrast=0.0, rough=.42, gloss=.20, normal=1.1, worn=.14)
    stuff("Weave", "RWeave", contrast=.9, rough=.86, normal=1.0, fuzz=.5, worn=.12, spec=.25)
    stuff("Velvet", "RWeave", scale=1.0, contrast=.30, rough=.72, normal=.3, fuzz=2.2, worn=.24, spec=.25)
    stuff("Knit", "RKnit", scale=.5, contrast=1.0, rough=.92, normal=1.6, fuzz=1.1, worn=.12, spec=.2)
    stuff("Tile", "Tile", contrast=.8, rough=.12, gloss=.14, normal=.8, worn=.08)
    stuff("Plaster", "Plaster", contrast=.55, rough=.88, normal=.6, worn=.10, spec=.3)
    stuff("Brick", "RedBrick", hue=.35, contrast=.9, rough=.86, normal=1.0, worn=.18, spec=.3)
    stuff("Concrete", "Concrete", contrast=.8, rough=.80, normal=.8, worn=.2, spec=.35)
    stuff("Rubber", None, rough=.78, gloss=.12, worn=.16, spec=.35)
    printed("Art", "Art", rough=.38)
    printed("Wallpaper", "Wallpaper", rough=.80, normal="Plaster", k=.25)
    printed("Carpet", "Carpet", rough=.95, normal="RKnit", k=1.2, fuzz=.6)
    printed("Crochet", "Crochet", rough=.92, normal="RKnit", k=1.2, fuzz=.7)
    printed("Rug", "Rug", rough=.95, normal="RKnit", k=1.0, fuzz=.4)
    printed("Floor", "Floor", rough=.36, normal="Concrete", k=.5)
    lit("Glow", 7.0, 2.1)
    lit("Screen", 4.5, 1.5, "Screens", .12)
    lit("ArtGlow", 4.5, 1.4, "Art")
    lit("Outside", 3.6, .055, "Outside", .2, (.35, .5, 1.0))
    leaf()
    glass()
    shaft()
    fire()  # Last: its date says whether all of these are up to date


def meshes():
    ui = unreal.FbxImportUI()
    ui.automated_import_should_detect_type = False
    ui.import_materials = ui.import_textures = ui.import_as_skeletal = ui.import_animations = False
    ui.import_mesh = True
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    for k, v in dict(combine_meshes=True, auto_generate_collision=False, generate_lightmap_u_vs=False, vertex_color_import_option=unreal.VertexColorImportOption.REPLACE,
                     normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS).items():
        ui.static_mesh_import_data.set_editor_property(k, v)
    done = 0
    for f in sorted(glob.glob(os.path.join(ART, "out", "SM_*.fbx"))):
        n = os.path.splitext(os.path.basename(f))[0]
        path = f"{DST}/Rooms/{n}"
        if not FORCE and city.fresh(f, path) and all(x.get_editor_property("material_interface") and x.get_editor_property("material_interface").get_name().startswith("M_R_") for x in lib.load_asset(path).static_materials):
            continue
        city.run(f, f"{DST}/Rooms", ui)
        s = lib.load_asset(path)
        if not s:
            unreal.log_error(f"NL3 rooms import failed: {n}")
            continue
        names = [str(x.get_editor_property("material_slot_name")) for x in s.static_materials]
        new = []
        for x, k in zip(s.static_materials, names):
            m = lib.load_asset(f"{DST}/Materials/M_R_{k}")
            if not m:
                unreal.log_error(f"NL3 rooms: {n} needs a material {k}")
            x.set_editor_property("material_interface", m)
            new.append(x)
        s.set_editor_property("static_materials", new)  # All at once: each change builds the model again
        ns = s.get_editor_property("nanite_settings")
        ns.enabled = not any(k in CLEAR for k in names)
        s.set_editor_property("nanite_settings", ns)
        if n == "SM_VaultDoor":  # The heist needs it to be solid
            e, geom, body = unreal.KBoxElem(), unreal.KAggregateGeom(), s.get_editor_property("body_setup")
            for k, v in dict(center=unreal.Vector(15, 0, 175), x=40.0, y=310.0, z=350.0).items():
                e.set_editor_property(k, v)
            geom.set_editor_property("box_elems", [e])
            body.set_editor_property("agg_geom", geom)
        lib.save_loaded_asset(s, False)
        done += 1
        unreal.log(f"NL3 rooms {n} nanite {ns.enabled} {','.join(names)}")
    unreal.log(f"NL3 rooms imported {done}")


textures()
city.MPC = city.collection()
materials()
meshes()
unreal.log("NL3 rooms done")
