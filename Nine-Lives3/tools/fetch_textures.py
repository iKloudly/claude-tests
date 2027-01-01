"""Downloads the CC0 surface textures and sky photos from ambientCG and Poly Haven. Usage: python fetch_textures.py [folder]

Only the three pictures each surface needs are written, under names chosen here. The wear, hedge and water
pictures are drawn by make_textures.py instead.
"""
import io
import json
import os
import sys
import urllib.request
import zipfile

AMBIENT = dict(Asphalt="Asphalt031", Brick="Bricks105", RedBrick="Bricks097", Plaster="PaintedPlaster017", Paving="PavingStones138", Concrete="Concrete034",
               Wood="Planks037A", Sand="Ground054", Grass="Grass001", Metal="CorrugatedSteel005", Cobble="PavingStones150", Tile="Tiles133A",
               Marble="Marble012", Bark="Bark012")
HAVEN = dict(RoofTile="clay_roof_tiles_02", Slate="grey_roof_tiles_02", Stone="large_sandstone_blocks_01", PlasterWorn="damaged_plaster",
             Soil="farm_soil", Road="aerial_asphalt_01")
ROOMS = ("Marble014", "Marble006", "WoodFloor043", "Metal038", "Leather037", "Fabric066", "Carpet016")  # ambientCG, for indoors
SKIES = dict(Day="kloofendal_48d_partly_cloudy_puresky", Dusk="belfast_sunset_puresky", Storm="overcast_soil_puresky")  # Poly Haven, all round and in high dynamic range
KINDS = dict(Color="Diffuse", NormalDX="nor_dx", Roughness="Rough")  # Ours and ambientCG's names, then Poly Haven's

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "Intermediate", "Textures")
os.makedirs(out, exist_ok=True)


def get(url):
    with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "Mozilla/5.0"}), timeout=60) as reply:
        return reply.read()


def ambient(asset):
    pack = zipfile.ZipFile(io.BytesIO(get(f"https://ambientcg.com/get?file={asset}_2K-JPG.zip")))
    return {k: pack.read(f"{asset}_2K-JPG_{k}.jpg") for k in KINDS}


def haven(asset):
    files = json.loads(get(f"https://api.polyhaven.com/files/{asset}"))
    return {k: get(files[theirs]["2k"]["jpg"]["url"]) for k, theirs in KINDS.items()}


for sets, fetch in ((AMBIENT, ambient), (HAVEN, haven)):
    for name, asset in sets.items():
        paths = {k: os.path.join(out, f"T_{name}_{k}.jpg") for k in KINDS}
        if all(os.path.exists(p) for p in paths.values()):
            continue
        data = fetch(asset)
        for k, p in paths.items():
            if data[k][:3] != b"\xff\xd8\xff":
                sys.exit(f"{asset} {k} is not a JPEG")
            with open(p, "wb") as f:
                f.write(data[k])
        print(name, asset)
for asset in ROOMS:
    folder = os.path.join(root, "Intermediate", "Rooms", "tex", asset)
    paths = {k: os.path.join(folder, f"{asset}_2K-JPG_{k}.jpg") for k in KINDS}
    if all(os.path.exists(p) for p in paths.values()):
        continue
    os.makedirs(folder, exist_ok=True)
    for k, data in ambient(asset).items():
        if data[:3] != b"\xff\xd8\xff":
            sys.exit(f"{asset} {k} is not a JPEG")
        with open(paths[k], "wb") as f:
            f.write(data)
    print("room", asset)
skies = os.path.join(root, "Intermediate", "Skies")
os.makedirs(skies, exist_ok=True)
for name, asset in SKIES.items():
    path = os.path.join(skies, f"T_Sky{name}.hdr")
    if not os.path.exists(path):
        data = get(json.loads(get(f"https://api.polyhaven.com/files/{asset}"))["hdri"]["4k"]["hdr"]["url"])
        if data[:2] != b"#?":
            sys.exit(f"{asset} is not a Radiance picture")
        with open(path, "wb") as f:
            f.write(data)
        print(name, asset)
print("textures ready in", out)
