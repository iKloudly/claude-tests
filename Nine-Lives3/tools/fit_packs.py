"""Prepares the models copied from the Fab packs: smaller textures, and Nanite for everything detailed. Runs inside the Unreal Editor."""
import unreal

lib = unreal.EditorAssetLibrary
count = [0, 0, 0]
edit = unreal.MaterialEditingLibrary
PACKS = ("Downtown_West", "VehicleVarietyPack", "ModularBuildingSet", "SKYLINE", "StylizedKitchen", "Deko_MatrixDemo", "PN_IvyPack", "PN_MeadowFlowers", "Diner")
for root in [f"/Game/{p}" for p in PACKS]:
    for path in lib.list_assets(root):
        if any(k in path.lower() for k in ("demo_scene", "/maps/", "/levels/", "builtdata", "overview", "showcase")):
            continue  # The packs' own sample scenes, with thousands of baked light textures
        a = lib.load_asset(path)
        if isinstance(a, unreal.Texture2D):
            n = path.lower()
            # Colours and bumps on walls are seen from up close. The rest can be softer
            size = 2048 if any(k in n for k in ("brick", "stucco", "sandstone", "leaf", "leaves")) and not any(k in n for k in ("_ao", "rough", "metal", "height")) else 1024
            if a.get_editor_property("max_texture_size") != size:
                a.set_editor_property("max_texture_size", size)
                lib.save_loaded_asset(a)
                count[0] += 1
        elif isinstance(a, unreal.StaticMesh) and a.get_num_triangles(0) > 300:
            s = a.get_editor_property("nanite_settings")
            glass = any(m.material_interface and "glass" in m.material_interface.get_name().lower() for m in a.static_materials)
            if not s.enabled and not glass:
                s.enabled = True
                a.modify()
                a.set_editor_property("nanite_settings", s)
                lib.save_loaded_asset(a, False)
                unreal.log(f"NL3 nanite {a.get_name()} {a.get_editor_property('nanite_settings').enabled}")
                count[1] += 1
        elif isinstance(a, unreal.MaterialInstanceConstant) and a.get_name() == "MI_Tree_Narrowleaf_Leaf_A":
            # The leaves have their own shape. Solid ones draw far faster than ones cut out by a texture
            o = a.get_editor_property("base_property_overrides")
            if o.get_editor_property("blend_mode") != unreal.BlendMode.BLEND_OPAQUE or not o.get_editor_property("override_blend_mode"):
                o.set_editor_property("override_blend_mode", True)
                o.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
                a.set_editor_property("base_property_overrides", o)
                edit.update_material_instance(a)
                lib.save_loaded_asset(a, False)
                count[2] += 1
        elif isinstance(a, unreal.Material):
            # Without these marks the game draws the material as plain grey
            need = [u for u in ("INSTANCED_STATIC_MESHES", "NANITE", "SKELETAL_MESH") if not edit.has_material_usage(a, getattr(unreal.MaterialUsage, "MATUSAGE_" + u))]
            if need:
                for u in need:
                    edit.set_material_usage(a, getattr(unreal.MaterialUsage, "MATUSAGE_" + u))
                edit.recompile_material(a)
                lib.save_loaded_asset(a, False)
                count[2] += 1
# Car bodies get a colour that the game can set. It only replaces the strong colours, not the bumpers and lamps
mp = unreal.MaterialProperty.MP_BASE_COLOR
for car in ("Hatchback", "Pickup", "SUV", "SportsCar"):
    m = lib.load_asset(f"/Game/VehicleVarietyPack/Materials/{car}/M_{car}_Body")
    if not m or "Tint" in [str(n) for n in edit.get_vector_parameter_names(m)]:
        continue
    was, out = edit.get_material_property_input_node(m, mp), edit.get_material_property_input_node_output_name(m, mp)
    tint = edit.create_material_expression(m, unreal.MaterialExpressionVectorParameter, -500, -400)
    tint.set_editor_property("parameter_name", "Tint")
    tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 0))
    mix = edit.create_material_expression(m, unreal.MaterialExpressionCustom, -250, -300)
    pins = []
    for n in ("C", "T", "A"):
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", n)
        pins.append(pin)
    mix.set_editor_property("inputs", pins)
    mix.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    mix.set_editor_property("code", "float m = max(C.r, max(C.g, C.b)), s = (m - min(C.r, min(C.g, C.b))) / max(m, .001); return lerp(C, T * m * 1.15, smoothstep(.45, .7, s) * A);")
    ok = [edit.connect_material_expressions(was, out, mix, "C"), edit.connect_material_expressions(tint, "", mix, "T"), edit.connect_material_expressions(tint, "A", mix, "A"), edit.connect_material_property(mix, "", mp)]
    edit.recompile_material(m)
    lib.save_loaded_asset(m, False)
    unreal.log(f"NL3 car paint {car} {ok}")
unreal.log(f"NL3 packs fitted: {count[0]} textures, {count[1]} models, {count[2]} materials")
