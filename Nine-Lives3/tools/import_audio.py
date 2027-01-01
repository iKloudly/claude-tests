"""Imports the sounds that make_audio.py wrote, if they are newer than what is there. Run inside the Unreal Editor's Python.

-force imports them all.
"""
import glob
import os

import unreal

ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
DST = "/Game/Audio"
LOOPS = {"Engine", "Siren", "Rain", "RainRoof", "Sea", "Day", "Night", "Screech", "Crickets", "Fountain", "Cafe", "Busk"}
FORCE = "-force" in unreal.SystemLibrary.get_command_line().lower()
lib = unreal.EditorAssetLibrary
tasks = []
for f in sorted(glob.glob(os.path.join(ROOT, "Intermediate", "Audio", "*.wav"))):
    n = os.path.splitext(os.path.basename(f))[0]
    there = os.path.join(ROOT, "Content", "Audio", f"S_{n}.uasset")
    if not FORCE and os.path.exists(there) and os.path.getmtime(there) > os.path.getmtime(f):
        continue
    task = unreal.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = f, DST, f"S_{n}"
    task.automated = task.replace_existing = task.save = True
    tasks.append(task)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
bad = 0
for task in tasks:
    n = task.destination_name[2:]
    s = lib.load_asset(f"{DST}/{task.destination_name}")
    if not s:
        bad += 1
        unreal.log_error(f"NL3 sound failed: {n}")
        continue
    s.set_editor_property("looping", n in LOOPS or n.startswith(("Music", "Beat")))
    if n.startswith("Beat"):  # It has to start on the same sample as its piece
        s.set_editor_property("loading_behavior", unreal.SoundWaveLoadingBehavior.FORCE_INLINE)
    lib.save_loaded_asset(s)
unreal.log(f"NL3 sounds {len(tasks) - bad} failed {bad}")
