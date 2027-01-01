"""Photographs room_art.html, which paints the posters, wallpaper, carpets and game screens in the rooms.

Windows only, with any Python: python tools/make_room_art.py [folder]. Uses the Edge browser that comes with Windows.
"""
import os
import subprocess
import sys
import tempfile

SHEETS = dict(Art=(4096, 4096), Carpet=(1024, 1024), Crochet=(1024, 1024), Floor=(2048, 1664), Outside=(1024, 1024), Rug=(2048, 1366), Screens=(2048, 1024), Wallpaper=(1024, 1024))
here = os.path.dirname(os.path.abspath(__file__))
out = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(os.path.dirname(here), "Intermediate", "Rooms")
edge = next((p for p in (os.path.join(os.environ.get(v, ""), r"Microsoft\Edge\Application\msedge.exe") for v in ("ProgramFiles(x86)", "ProgramFiles")) if os.path.exists(p)), None)
if not edge:
    sys.exit("Microsoft Edge was not found")
os.makedirs(out, exist_ok=True)
page = "file:///" + os.path.join(here, "room_art.html").replace("\\", "/")
for name, (w, h) in SHEETS.items():
    path = os.path.join(out, f"T_R_{name}.png")
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as profile:
        subprocess.run([edge, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--no-first-run", f"--user-data-dir={profile}", "--allow-file-access-from-files",
                        "--force-device-scale-factor=1", "--virtual-time-budget=4000", f"--window-size={w},{h}", f"--screenshot={path}", f"{page}?s={name}"],
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=60)
    if not os.path.exists(path):
        sys.exit(f"{name} was not painted")
    print(name)
