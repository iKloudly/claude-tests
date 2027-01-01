"""Builds the materials for effects on animals: copies that can dither away, and the ghosts a dodge leaves behind.
Runs inside the Unreal Editor, after import_animals.py. The animals' own materials are only read, never changed.
"""
import unreal

lib, mel, tools = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary, unreal.AssetToolsHelpers.get_asset_tools()
DST = "/Game/Animals/Materials"
P = unreal.MaterialProperty


def node(m, cls, **props):
    e = mel.create_material_expression(m, getattr(unreal, "MaterialExpression" + cls), -1200, 600)
    for k, v in props.items():
        e.set_editor_property(k, v)
    return e


def pins(*names):
    out = []
    for n in names:
        p = unreal.CustomInput()
        p.set_editor_property("input_name", n)
        out.append(p)
    return out


def new(name):
    path = f"{DST}/{name}"
    if lib.does_asset_exist(path):
        lib.delete_asset(path)
    return path


def done(m):
    mel.recompile_material(m)
    lib.save_loaded_asset(m)
    unreal.log(f"NL3 fx {m.get_name()}")


def fading(slot, source):
    """The same material with a dither on top. It stands in for the real one while an animal is in the camera's way."""
    m = lib.duplicate_asset(f"{DST}/{source}", new(f"M_Fade{slot}"))
    fade = node(m, "ScalarParameter", parameter_name="Fade", default_value=1.0)
    # Another pattern each frame, which the anti-aliasing blends into a smooth fade
    dither = node(m, "Custom", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, code=(
        "float2 p = Parameters.SvPosition.xy + 5.588238 * View.StateFrameIndexMod8;"
        "return frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715)))) < Fade ? Mask : 0;"))
    dither.set_editor_property("inputs", pins("Mask", "Fade"))
    mask = mel.get_material_property_input_node(m, P.MP_OPACITY_MASK) if m.get_editor_property("blend_mode") == unreal.BlendMode.BLEND_MASKED else None
    if not mask:
        m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        m.set_editor_property("opacity_mask_clip_value", .5)
        mask = node(m, "Constant", r=1.0)
    mel.connect_material_expressions(mask, "", dither, "Mask")
    mel.connect_material_expressions(fade, "", dither, "Fade")
    mel.connect_material_property(dither, "", P.MP_OPACITY_MASK)
    done(m)


def ghost():
    """A flat, glowing copy of the player with a brighter edge."""
    path = new("M_Ghost")
    m = tools.create_asset("M_Ghost", DST, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    colour = node(m, "VectorParameter", parameter_name="Color", default_value=unreal.LinearColor(.2, .8, 1, 1))
    fade = node(m, "ScalarParameter", parameter_name="Fade", default_value=1.0)
    rim = node(m, "Fresnel", exponent=1.6, base_reflect_fraction=.0)
    glow = node(m, "Custom", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3, code="return Colour.rgb * (0.7 + 1.6 * Rim);")
    glow.set_editor_property("inputs", pins("Colour", "Rim"))
    mel.connect_material_expressions(colour, "", glow, "Colour")
    mel.connect_material_expressions(rim, "", glow, "Rim")
    mel.connect_material_property(glow, "", P.MP_EMISSIVE_COLOR)
    see = node(m, "Custom", output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1, code="return saturate(Fade * (0.22 + 0.6 * Rim));")
    see.set_editor_property("inputs", pins("Fade", "Rim"))
    mel.connect_material_expressions(fade, "", see, "Fade")
    mel.connect_material_expressions(rim, "", see, "Rim")
    mel.connect_material_property(see, "", P.MP_OPACITY)
    done(m)


for slot, source in dict(Fur="M_FurSkin", Shell="M_Shell", Eye="M_Eye", Gloss="M_Gloss").items():
    fading(slot, source)
ghost()
unreal.log("NL3 fx done")
