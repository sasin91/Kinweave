"""Import the synthesised instruments as SoundWaves. Existing assets are left alone.

Generate the WAVs with tools/make-instruments.py, then from the repository root:

    /opt/unreal-engine/Engine/Binaries/Linux/UnrealEditor-Cmd "$PWD/game/Kinweave.uproject" \
        -run=pythonscript -script="$PWD/tools/import-instruments.py" -EnablePlugins=PythonScriptPlugin \
        -nullrhi -nosound -unattended -nosplash -NoP4 -stdout -FullStdOutLogOutput

To replace one of these sounds, delete its .uasset first. The editor may append Android file server
settings to game/Config/DefaultEngine.ini. Leave those out of the commit.
"""
from pathlib import Path

import unreal

NAMES = ("SW_DrumLow", "SW_DrumRim", "SW_FluteA3", "SW_FluteE4", "SW_FluteA4", "SW_FluteE5",
         "SW_MossWhistleD5", "SW_MossWhistleD6")
source = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / "ArtSource/Audio"
library = unreal.EditorAssetLibrary

for name in NAMES:
    path = f"/Game/Audio/{name}"
    if library.does_asset_exist(path):
        unreal.log(f"ReedImport: kept {path}")
        continue
    task = unreal.AssetImportTask()
    task.filename = str(source / f"{name}.wav")
    task.destination_path = "/Game/Audio"
    task.destination_name = name
    task.automated = True
    task.replace_existing = False
    task.save = False
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    sound = unreal.load_asset(path)
    if not isinstance(sound, unreal.SoundWave):
        raise RuntimeError(f"ReedImport: could not import {task.filename}")
    sound.set_editor_property("looping", False)
    # Keep the opening decoded so the player's own note starts with the button.
    sound.set_editor_property("loading_behavior", unreal.SoundWaveLoadingBehavior.RETAIN_ON_LOAD)
    if not library.save_asset(path, only_if_is_dirty=False):
        raise RuntimeError(f"ReedImport: could not save {path}")
    unreal.log(f"ReedImport: imported {path} ({sound.get_editor_property('duration'):.2f} s)")
