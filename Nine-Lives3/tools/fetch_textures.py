"""Downloads the nine CC0 surface textures from ambientCG. Usage: python fetch_textures.py [folder]

Only the three pictures each surface needs are written, under names chosen here.
"""
import io
import os
import sys
import urllib.request
import zipfile

SETS = dict(Asphalt="Asphalt031", Brick="Bricks105", Plaster="PaintedPlaster017", Paving="PavingStones138", Concrete="Concrete034",
            Wood="Planks037A", Sand="Ground054", Grass="Grass001", Metal="CorrugatedSteel005")
KINDS = ("Color", "NormalDX", "Roughness")

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(root, "Intermediate", "Textures")
os.makedirs(out, exist_ok=True)
for name, asset in SETS.items():
    paths = {k: os.path.join(out, f"T_{name}_{k}.jpg") for k in KINDS}
    if all(os.path.exists(p) for p in paths.values()):
        continue
    ask = urllib.request.Request(f"https://ambientcg.com/get?file={asset}_1K-JPG.zip", headers={"User-Agent": "Mozilla/5.0"})
    with urllib.request.urlopen(ask, timeout=60) as reply:
        pack = zipfile.ZipFile(io.BytesIO(reply.read()))
    for k, p in paths.items():
        data = pack.read(f"{asset}_1K-JPG_{k}.jpg")
        if data[:3] != b"\xff\xd8\xff":
            sys.exit(f"{asset} {k} is not a JPEG")
        with open(p, "wb") as f:
            f.write(data)
    print(name, asset)
print("textures ready in", out)
