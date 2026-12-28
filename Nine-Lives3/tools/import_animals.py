"""Imports the animals and their moves, and builds their materials. Runs inside the Unreal Editor."""
import glob
import os

import unreal

SRC = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()), "Intermediate", "Art")
DST = "/Game/Animals"
tools = unreal.AssetToolsHelpers.get_asset_tools()
lib = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def fur_material(name, rough, sheen):
    path = f"{DST}/Materials/{name}"
    if lib.does_asset_exist(path):
        return lib.load_asset(path)
    m = tools.create_asset(name, f"{DST}/Materials", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", True)
    vc = mel.create_material_expression(m, unreal.MaterialExpressionVertexColor, -700, 0)
    tint = mel.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -700, 220)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    mul = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -450, 60)
    mel.connect_material_expressions(vc, "", mul, "A")
    mel.connect_material_expressions(tint, "", mul, "B")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    r = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -450, 300)
    r.set_editor_property("r", rough)
    mel.connect_material_property(r, "", unreal.MaterialProperty.MP_ROUGHNESS)
    flash = mel.create_material_expression(m, unreal.MaterialExpressionScalarParameter, -700, 460)
    flash.set_editor_property("parameter_name", "Flash")
    glow = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -200, 420)
    if sheen:
        # Soft rim light, so dark coats still read at night
        fr = mel.create_material_expression(m, unreal.MaterialExpressionFresnel, -700, 560)
        fr.set_editor_property("exponent", 3.5)
        amt = mel.create_material_expression(m, unreal.MaterialExpressionConstant, -700, 680)
        amt.set_editor_property("r", .10)
        rim = mel.create_material_expression(m, unreal.MaterialExpressionMultiply, -500, 600)
        mel.connect_material_expressions(fr, "", rim, "A")
        mel.connect_material_expressions(amt, "", rim, "B")
        add = mel.create_material_expression(m, unreal.MaterialExpressionAdd, -350, 520)
        mel.connect_material_expressions(rim, "", add, "A")
        mel.connect_material_expressions(flash, "", add, "B")
        mel.connect_material_expressions(add, "", glow, "B")
    else:
        mel.connect_material_expressions(flash, "", glow, "B")
    mel.connect_material_expressions(vc, "", glow, "A")
    mel.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    lib.save_loaded_asset(m)
    return m


def strand_texture():
    t = unreal.AssetImportTask()
    t.filename, t.destination_path = os.path.join(SRC, "T_Strands.png"), f"{DST}/Materials"
    t.automated = t.replace_existing = t.save = True
    tools.import_asset_tasks([t])
    tex = lib.load_asset(f"{DST}/Materials/T_Strands")
    tex.set_editor_property("srgb", False)
    tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    lib.save_loaded_asset(tex)
    return tex


def pins(*names):
    out = []
    for n in names:
        p = unreal.CustomInput()
        p.set_editor_property("input_name", n)
        out.append(p)
    return out


def shell_material(skin):
    """Layers of hairs. Alpha is the height of the layer, and the strand picture says which hairs reach it."""
    name = "M_FurSkin" if skin else "M_Shell"
    path = f"{DST}/Materials/{name}"
    if lib.does_asset_exist(path):
        lib.delete_asset(path)
    m = tools.create_asset(name, f"{DST}/Materials", unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("used_with_skeletal_mesh", True)
    E = unreal

    def node(cls, **props):
        e = mel.create_material_expression(m, getattr(E, "MaterialExpression" + cls), -800, 0)
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    vc = node("VertexColor")
    tint = node("VectorParameter", parameter_name="Tint", default_value=E.LinearColor(1, 1, 1, 1))
    flash = node("ScalarParameter", parameter_name="Flash")
    tex = node("TextureSample", texture=strand_texture(), sampler_type=E.MaterialSamplerType.SAMPLERTYPE_MASKS)
    fr = node("Fresnel", exponent=3.0)
    code = node("Custom", output_type=E.CustomMaterialOutputType.CMOT_FLOAT3, code=(
        "float3 c = Col.rgb * Tint.rgb;" +
        ("return c * lerp(0.55, 1.0, Height);" if skin else "return c * lerp(0.56, 1.16, pow(Height, 0.8)) * lerp(0.84, 1.14, Hair.g);")))
    code.set_editor_property("inputs", pins("Col", "Tint", "Height", "Hair"))
    mel.connect_material_expressions(vc, "", code, "Col")
    mel.connect_material_expressions(tint, "", code, "Tint")
    mel.connect_material_expressions(vc, "A", code, "Height")
    mel.connect_material_expressions(tex, "RGB", code, "Hair")
    mel.connect_material_property(code, "", E.MaterialProperty.MP_BASE_COLOR)
    glow = node("Custom", output_type=E.CustomMaterialOutputType.CMOT_FLOAT3, code="return Col.rgb * (Rim * 0.10 + Flash);")
    glow.set_editor_property("inputs", pins("Col", "Rim", "Flash"))
    mel.connect_material_expressions(vc, "", glow, "Col")
    mel.connect_material_expressions(fr, "", glow, "Rim")
    mel.connect_material_expressions(flash, "", glow, "Flash")
    mel.connect_material_property(glow, "", E.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(node("Constant", r=.78), "", E.MaterialProperty.MP_ROUGHNESS)
    mel.connect_material_property(node("Constant", r=.22), "", E.MaterialProperty.MP_SPECULAR)
    if not skin:
        m.set_editor_property("blend_mode", E.BlendMode.BLEND_MASKED)
        m.set_editor_property("two_sided", True)
        m.set_editor_property("opacity_mask_clip_value", .5)
        cut = node("Custom", output_type=E.CustomMaterialOutputType.CMOT_FLOAT1, code="return saturate((Hair.r - Height) * 9 + 0.5);")
        cut.set_editor_property("inputs", pins("Hair", "Height"))
        mel.connect_material_expressions(tex, "RGB", cut, "Hair")
        mel.connect_material_expressions(vc, "A", cut, "Height")
        mel.connect_material_property(cut, "", E.MaterialProperty.MP_OPACITY_MASK)
    mel.recompile_material(m)
    lib.save_loaded_asset(m)
    return m


def fresh(path, folder):
    """True when the imported asset is newer than its source file."""
    name = os.path.splitext(os.path.basename(path))[0]
    f = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()), folder[6:], name + ".uasset")
    return "-force" not in unreal.SystemLibrary.get_command_line().lower() and os.path.exists(f) and os.path.getmtime(f) > os.path.getmtime(path)


def task(path, ui, folder):
    if fresh(path, folder):
        name = os.path.splitext(os.path.basename(path))[0]
        return [lib.load_asset(f"{folder}/{name}")]
    t = unreal.AssetImportTask()
    t.filename, t.destination_path = path, folder
    t.automated = t.replace_existing = t.save = True
    t.options = ui
    tools.import_asset_tasks([t])
    return [lib.load_asset(p) for p in t.get_editor_property("imported_object_paths")]


def options(anim, skeleton):
    ui = unreal.FbxImportUI()
    ui.automated_import_should_detect_type = False
    ui.import_materials = ui.import_textures = False
    ui.import_as_skeletal = not anim
    ui.import_mesh = not anim
    ui.import_animations = anim
    ui.create_physics_asset = False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_ANIMATION if anim else unreal.FBXImportType.FBXIT_SKELETAL_MESH
    ui.skeleton = skeleton
    if not anim:
        d = ui.skeletal_mesh_import_data
        d.set_editor_property("vertex_color_import_option", unreal.VertexColorImportOption.REPLACE)
        d.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    return ui


def main():
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX 0")
    mats = dict(Fur=shell_material(True), Shell=shell_material(False), Eye=fur_material("M_Eye", .06, False), Gloss=fur_material("M_Gloss", .32, False))
    skeleton = None
    files = sorted((f for f in glob.glob(os.path.join(SRC, "SK_*.fbx")) if "_LOD" not in f), key=lambda f: "Biscuit" not in f)
    only = os.environ.get("NL3_ONLY", "").split(",")
    for f in files:
        if only != [""] and not any(o in f for o in only):
            continue
        got = task(f, options(False, skeleton), DST)
        mesh = next((a for a in got if isinstance(a, unreal.SkeletalMesh)), None)
        if not mesh:
            unreal.log_error(f"NL3 import failed: {f}")
            continue
        skeleton = skeleton or mesh.skeleton
        parts = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
        for level in (1, 2):
            lod = f.replace(".fbx", f"_LOD{level}.fbx")
            if os.path.exists(lod) and parts.get_lod_count(mesh) <= level or "-force" in unreal.SystemLibrary.get_command_line().lower():
                unreal.log(f"NL3 lod {level} -> {parts.import_lod(mesh, level, lod)}")
        # Each version brings its own slots, so this comes last. Iterating gives copies, so the list has to be rebuilt.
        slots = []
        for s in mesh.materials:
            key = str(s.get_editor_property("material_slot_name")).split("_")[0]
            slots.append(unreal.SkeletalMaterial(material_interface=mats[key], material_slot_name=key))
        mesh.set_editor_property("materials", slots)
        used = [s.get_editor_property("material_interface") for s in mesh.materials]
        if None in used or len(used) < 3:
            unreal.log_error(f"NL3 materials not applied: {f}")
        lib.save_loaded_asset(mesh)
        unreal.log(f"NL3 mesh {mesh.get_name()} {[m.get_name() for m in used if m]} sameSkeleton {mesh.skeleton == skeleton}")
    for f in sorted(glob.glob(os.path.join(SRC, "A_*.fbx"))):
        got = task(f, options(True, skeleton), f"{DST}/Moves")
        a = next((x for x in got if isinstance(x, unreal.AnimSequence)), None)
        unreal.log(f"NL3 move {a.get_name()} {a.get_play_length():.2f}s" if a else f"NL3 move FAILED {f}")
    lib.save_directory(DST)
    unreal.log("NL3 import done")


main()
