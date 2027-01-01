"""Lists every model and material from the Fab packs that the files in Content/Data name, so that only those are packaged. Runs inside
the Unreal Editor. Run it again before packaging whenever dress.json, scatter.json or rooms.json changed."""
import json, os
import unreal

lib = unreal.EditorAssetLibrary
data = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()) + "Data/"
used, lost = set(), set()


def words(x):
    """All texts in a data file, also those that are keys."""
    if isinstance(x, str):
        yield x
    elif isinstance(x, dict):
        for k, v in x.items():
            yield k
            yield from words(v)
    elif isinstance(x, list):
        for v in x:
            yield from words(v)


for name in ("dress", "scatter", "rooms"):
    if not os.path.exists(f"{data}{name}.json"):
        continue
    d = json.load(open(f"{data}{name}.json", encoding="utf-8"))
    roots = d.pop("roots", {})
    for w in set(words(d)):
        root, colon, rest = w.partition(":")
        path = w if w.startswith("/Game/") else roots[root] + rest if colon and root in roots else roots.get("", "?") + w if "/" in w else ""
        if not path.startswith("/Game/") or path.startswith("/Game/City/"):
            continue
        (used if lib.does_asset_exist(path) else lost).add(path.split(".")[0])

path = "/Game/City/PackList"
if lib.does_asset_exist(path):
    a = lib.load_asset(path)
else:
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", unreal.PackList)
    a = unreal.AssetToolsHelpers.get_asset_tools().create_asset("PackList", "/Game/City", unreal.PackList, factory)
a.set_editor_property("used", [lib.load_asset(p) for p in sorted(used)])
lib.save_loaded_asset(a, False)
for p in sorted(lost):
    unreal.log_warning(f"NL3 not in the packs: {p}")
unreal.log(f"NL3 packs: {len(used)} models and materials listed, {len(lost)} missing")
